#include "ulib.h"
static volatile char check[8193];
__attribute__((section(".text.boot"))) void _start(void) {
    for (unsigned i = 0; i < sizeof check; i++)
        if (check[i])
            exit(1);
    check[8192] = 1;
    puts("BSS clean\n");
    exit(0);
}
