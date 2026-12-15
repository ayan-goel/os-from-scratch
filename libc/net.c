#include "net.h"
#include <stdio.h>
int main(int argc, char **argv) {
    (void)argc;
    (void)argv;
    long mac = invoke(SYS_NET, NET_ARP, 0, 0);
    if (mac < 0) {
        puts("ARP failed");
        return 1;
    }
    printf("ARP 10.0.2.2 = %lx\n", mac);
    return 0;
}
