#pragma once
#include "net.h"
#include <string.h>
#include <unistd.h>
static inline int transmit(Packet *p) {
    return invoke(SYS_NET, NET_SEND, (long)p, 0);
}
static inline int receive_packet(Packet *p, long until) {
    while (uptime_ms() < until) {
        if (invoke(SYS_NET, NET_READ, (long)p, 0) == 1)
            return 1;
        sleep_ticks(1);
    }
    return 0;
}
static inline unsigned numeric_ip(const char *name) {
    unsigned ip = 0;
    for (int i = 0; i < 4; i++) {
        if (*name < '0' || *name > '9')
            return 0;
        unsigned n = 0;
        while (*name >= '0' && *name <= '9') {
            n = n * 10 + *name++ - '0';
            if (n > 255)
                return 0;
        }
        ip = ip * 256 + n;
        if (i != 3 && *name++ != '.')
            return 0;
    }
    return *name ? 0 : ip;
}
static inline uint32_t pseudo(uint32_t peer, unsigned protocol, unsigned len) {
    return (LOCAL_IP >> 16) + (LOCAL_IP & 65535) + (peer >> 16) + (peer & 65535) + protocol +
           len;
}
unsigned lookup_ip(const char *name);
