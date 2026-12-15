#pragma once
#include "defs.h"
#define LOCAL_IP 0x0a00020fu
#define ROUTER 0x0a000202u
#define RESOLVER 0x0a000203u
enum { NET_ARP, NET_SEND, NET_READ };
typedef struct {
    uint32_t peer;
    unsigned protocol, len;
    uint8_t data[1480];
} Packet;
static inline unsigned get16(const uint8_t *b) {
    return b[0] * 256u + b[1];
}
static inline uint32_t get32(const uint8_t *b) {
    return get16(b) * 65536u + get16(b + 2);
}
static inline void put16(uint8_t *b, unsigned n) {
    b[0] = n >> 8;
    b[1] = n;
}
static inline void put32(uint8_t *b, uint32_t n) {
    put16(b, n >> 16);
    put16(b + 2, n);
}
void net_init(void);
long net_call(uint64_t *x);
static inline unsigned checksum16(const uint8_t *p, unsigned n, uint32_t sum) {
    while (n > 1) {
        sum += get16(p);
        n -= 2;
        p += 2;
    }
    if (n)
        sum += *p << 8;
    while (sum >> 16)
        sum = (sum & 65535) + (sum >> 16);
    return (~sum) & 65535;
}
