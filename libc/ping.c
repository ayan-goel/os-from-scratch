#include "inet.h"
#include <stdio.h>
int main(int argc, char **argv) {
    const char *host = argc > 1 ? argv[1] : "10.0.2.2";
    unsigned ip = invoke(SYS_NET, NET_ARP, 0, 0) < 0 ? 0 : lookup_ip(host);
    if (!ip) {
        puts("ping: address unavailable");
        return 1;
    }
    Packet msg = {.peer = ip, .protocol = 1, .len = 14, .data = {8}};
    unsigned id = getpid() & 65535;
    put16(msg.data + 4, id);
    put16(msg.data + 6, 1);
    memcpy(msg.data + 8, "Summit", 6);
    put16(msg.data + 2, checksum16(msg.data, msg.len, 0));
    long start = uptime_ms();
    if (transmit(&msg))
        return 1;
    while (receive_packet(&msg, start + 1200)) {
        if (msg.protocol == 1 && msg.peer == ip && msg.len == 14 && !get16(msg.data) &&
            get16(msg.data + 4) == id && get16(msg.data + 6) == 1 &&
            !checksum16(msg.data, 14, 0) && !memcmp(msg.data + 8, "Summit", 6)) {
            printf("reply from %s seq=1 time=%ld ms\n", host, uptime_ms() - start);
            return 0;
        }
    }
    puts("ping: timed out");
    return 1;
}
