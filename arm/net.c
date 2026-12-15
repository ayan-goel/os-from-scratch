#include "net.h"
#include "runtime.h"
#include "server.h"
#include "virtio.h"

// Modern virtio-net uses a 12 byte header even without offloads.
#define HDR 12
static Queue rx, tx;
static uint8_t incoming[QLEN][1600], outgoing[1600], mac[6], gateway[6];
static int online, known;
void net_init(void) {
    for (uintptr_t p = 0xa000000; p < 0xa004000; p += 512) {
        if (REG(p) != 0x74726976 || REG(p + 8) != 1)
            continue;
        if (!queue_pair(&rx, &tx, p, 1 << 5))
            return;
        for (int i = 0; i < 6; i++)
            mac[i] = *(volatile uint8_t *)(p + 0x100 + i);
        for (unsigned i = 0; i < QLEN; i++) {
            rx.desc[i] = (Desc){(uintptr_t)incoming[i], sizeof incoming[i], 2, 0};
            submit(&rx, i);
        }
        online = 1;
        uart_puts("virtio-net 10.0.2.15/24\n");
        return;
    }
}
static int send_frame(const uint8_t *dest, int kind, const void *data, unsigned length) {
    uint8_t *e = outgoing + HDR;
    if (!online || length > 1500)
        return -1;
    memset(outgoing, 0, sizeof outgoing);
    memcpy(e, dest, 6);
    memcpy(e + 6, mac, 6);
    put16(e + 12, kind);
    memcpy(e + 14, data, length);
    tx.desc[0] = (Desc){(uintptr_t)outgoing, HDR + 14 + (length < 46 ? 46 : length), 0, 0};
    submit(&tx, 0);
    uint64_t deadline = millis() + 250;
    while (completed(&tx) < 0)
        if (millis() > deadline) {
            online = 0;
            return -1;
        }
    return 0;
}
static void arp(unsigned op, uint32_t target, uint8_t *other) {
    uint8_t a[28] = {0, 1, 8, 0, 6, 4}, broadcast[6] = {255, 255, 255, 255, 255, 255};
    put16(a + 6, op);
    memcpy(a + 8, mac, 6);
    put32(a + 14, LOCAL_IP);
    if (other)
        memcpy(a + 18, other, 6);
    put32(a + 24, target);
    send_frame(other ? other : broadcast, 0x806, a, sizeof a);
}
static int receive(Packet *out) {
    int i = completed(&rx);
    if (i < 0)
        return -1;
    uint8_t *e = incoming[i] + HDR, *a = e + 14;
    int ready = 0;
    // The IP length excludes Ethernet padding. Drop fragments and invalid
    // headers before handing the payload to the user transport.
    if (out && rx.length >= HDR + 34 && rx.length <= sizeof incoming[i] &&
        get16(e + 12) == 0x800 && a[0] == 0x45 && get32(a + 16) == LOCAL_IP &&
        !(get16(a + 6) & 0x3fff) && !checksum16(a, 20, 0)) {
        unsigned n = get16(a + 2);
        if (n >= 20 && n <= 1500 && n + HDR + 14 <= rx.length) {
            out->protocol = a[9];
            out->peer = get32(a + 12);
            out->len = n - 20;
            memcpy(out->data, a + 20, n - 20);
            ready = 1;
        }
    }
    if (rx.length >= HDR + 42 && rx.length <= sizeof incoming[i] && get16(e + 12) == 0x806 &&
        get32(a) == 0x00010800 && get16(a + 4) == 0x0604 && get32(a + 24) == LOCAL_IP) {
        uint32_t peer = get32(a + 14);
        if (get16(a + 6) == 2 && peer == ROUTER) {
            memcpy(gateway, a + 8, 6);
            known = 1;
        }
        if (get16(a + 6) == 1)
            arp(2, peer, a + 8);
    }
    submit(&rx, i);
    return ready;
}
long net_call(uint64_t *x) {
    if (!online)
        return -1;
    if (x[0] == NET_SEND || x[0] == NET_READ) {
        Packet *p = user_range(current, x[1], sizeof *p, x[0] == NET_READ);
        if (!p || !known)
            return -1;
        if (x[0] == NET_READ)
            return receive(p) > 0;
        if (p->len > 1480 || (p->protocol != 1 && p->protocol != 17 && p->protocol != 6))
            return -1;
        static uint16_t seq;
        uint8_t ip[1500] = {0x45};
        put16(ip + 2, p->len + 20);
        put16(ip + 4, ++seq);
        ip[8] = 64;
        ip[9] = p->protocol;
        put32(ip + 12, LOCAL_IP);
        put32(ip + 16, p->peer);
        put16(ip + 10, checksum16(ip, 20, 0));
        memcpy(ip + 20, p->data, p->len);
        return send_frame(gateway, 0x800, ip, 20 + p->len);
    }
    if (x[0] != NET_ARP)
        return -1;
    if (!known) {
        arp(1, ROUTER, NULL);
        uint64_t until = millis() + 300;
        while (!known && millis() < until)
            receive(NULL);
    }
    if (!known)
        return -1;
    long result = 0;
    for (int i = 0; i < 6; i++)
        result = result * 256 + gateway[i];
    return result;
}
