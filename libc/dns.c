#include "inet.h"
#include <stdio.h>
int main(int argc, char **argv) {
    if (argc != 2 || invoke(SYS_NET, NET_ARP, 0, 0) < 0) {
        puts("usage: dns hostname");
        return 1;
    }
    unsigned ip = lookup_ip(argv[1]);
    if (!ip) {
        puts("DNS lookup failed");
        return 1;
    }
    printf("DNS %s = %u.%u.%u.%u\n", argv[1], ip >> 24, ip >> 16 & 255, ip >> 8 & 255,
           ip & 255);
    return 0;
}
