#include "inet.h"
#include <stdio.h>
#include <stdlib.h>

// One active open with an in-order receive window. Cumulative ACKs leave
// recovery of missing or reordered inbound segments to the sender.
enum { FIN = 1, SYN = 2, RST = 4, PSH = 8, ACK = 16 };
static unsigned peer, sport, dport = 80, seq, ack;
static int send_tcp(int flags, const char *data, unsigned n) {
    Packet p = {.peer = peer, .protocol = 6, .len = n + 20};
    uint8_t *t = p.data;
    if (n > 1400)
        return -1;
    put16(t, sport);
    put16(t + 2, dport);
    put32(t + 4, seq);
    put32(t + 8, ack);
    t[12] = 80;
    t[13] = flags;
    put16(t + 14, 8192);
    if (n)
        memcpy(t + 20, data, n);
    put16(t + 16, checksum16(t, p.len, pseudo(peer, 6, p.len)));
    return transmit(&p);
}
static int segment(Packet *p, long until) {
    while (receive_packet(p, until)) {
        uint8_t *t = p->data;
        unsigned hdr = (t[12] >> 4) * 4u;
        if (p->protocol != 6 || p->peer != peer || p->len < 20 || hdr < 20 || hdr > p->len ||
            get16(t) != dport || get16(t + 2) != sport ||
            checksum16(t, p->len, pseudo(peer, 6, p->len)))
            continue;
        if (t[13] & RST)
            return -1;
        if (t[13] & ACK)
            return hdr;
    }
    return 0;
}
static int fetch(const char *request, char *out, unsigned limit) {
    Packet p = {0};
    uint8_t *t = p.data;
    seq = uptime_ms() * 1000u + getpid();
    sport = 40000 + (seq % 18000);
    int connected = 0;
    for (int retry = 0; retry < 3 && !connected; retry++) {
        if (send_tcp(SYN, NULL, 0))
            return -1;
        int h = segment(&p, uptime_ms() + 650);
        if (h < 0)
            return -1;
        if (h && (t[13] & SYN) && get32(t + 8) == seq + 1) {
            ack = get32(t + 4) + 1;
            seq++;
            connected = 1;
        }
    }
    if (!connected || send_tcp(ACK, NULL, 0))
        return -1;
    unsigned length = strlen(request), used = 0;
    int sent = 0, done = 0;
    for (int retry = 0; retry < 4 && !done; retry++) {
        if (!sent && send_tcp(PSH | ACK, request, length))
            return -1;
        long until = uptime_ms() + 1000;
        for (;;) {
            int h = segment(&p, until);
            if (h < 0)
                return -1;
            if (!h)
                break;
            if (!sent && get32(t + 8) == seq + length) {
                sent = 1;
                seq += length;
            }
            if (!sent || get32(t + 8) != seq)
                continue;
            unsigned n = p.len - h;
            if (get32(t + 4) == ack) {
                if (n > limit - used) {
                    send_tcp(RST | ACK, NULL, 0);
                    return -1;
                }
                memcpy(out + used, t + h, n);
                used += n;
                ack += n;
                if (t[13] & FIN) {
                    ack++;
                    done = 1;
                    break;
                }
            }
            if (n)
                send_tcp(ACK, NULL, 0);
        }
    }
    if (!done) {
        send_tcp(RST | ACK, NULL, 0);
        return -1;
    }
    for (int retry = 0; retry < 3; retry++) {
        send_tcp(ACK | FIN, NULL, 0);
        int h = segment(&p, uptime_ms() + 300);
        if (h > 0 && get32(t + 8) == seq + 1)
            return used;
    }
    return -1;
}
int main(int argc, char **argv) {
    if (argc < 2 || argc > 3 || strlen(argv[1]) < 8 || memcmp(argv[1], "http://", 7)) {
        puts("usage: wget http://host/path [file]");
        return 1;
    }
    char *host = argv[1] + 7, *path = strchr(host, '/');
    if (path)
        *path++ = 0;
    char request[400];
    snprintf(request, sizeof request,
             "GET /%s HTTP/1.0\r\nHost: %s\r\nConnection: close\r\n\r\n", path ? path : "",
             host);
    char *port = strchr(host, ':');
    if (port) {
        *port++ = 0;
        dport = atoi(port);
    }
    if (!dport || dport > 65535 || invoke(SYS_NET, NET_ARP, 0, 0) < 0 ||
        !(peer = lookup_ip(host))) {
        puts("wget: invalid address");
        return 1;
    }
    char *page = malloc(32769);
    if (!page)
        return 1;
    int n = fetch(request, page, 32768);
    if (n < 12 || memcmp(page, "HTTP/1.", 7) || memcmp(page + 9, "200", 3)) {
        puts("wget: connection failed or non-200 response");
        return 1;
    }
    int offset = 0;
    while (offset + 4 <= n && memcmp(page + offset, "\r\n\r\n", 4))
        offset++;
    offset += 4;
    if (offset > n)
        return 1;
    unsigned size = n - offset;
    if (argc == 3) {
        if (size > 16320) {
            puts("wget: file too large");
            return 1;
        }
        FILE *f = fopen(argv[2], "w");
        if (!f || fwrite(page + offset, 1, size, f) != size || fclose(f)) {
            puts("wget: save failed");
            return 1;
        }
    } else
        fwrite(page + offset, 1, size, stdout);
    printf("\nHTTP 200, %u bytes\n", size);
    free(page);
    return 0;
}
