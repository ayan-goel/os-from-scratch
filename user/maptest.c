#include "ulib.h"
__attribute__((section(".text.boot"))) void _start(void) {
    long free = invoke(SYS_MEMSTAT, 0, 0, 0);
    long a = invoke(SYS_MMAP, 0, 8193, 0);
    if (a < 0 || invoke(SYS_MMAP, a, 4096, 0) != -1 || invoke(SYS_MMAP, 0, -1, 0) != -1)
        exit(1);
    volatile char *s = (char *)a;
    if (invoke(SYS_MEMSTAT, 0, 0, 0) != free || s[4095] != 0 ||
        invoke(SYS_MEMSTAT, 0, 0, 0) != free - 1)
        exit(6);
    s[4095] = 6;
    s[4096] = 7;
    s[8192] = 8;
    if (s[4095] + s[4096] + s[8192] != 21 || invoke(SYS_MUNMAP, a, 8193, 0) ||
        write(1, (void *)a, 1) != -1)
        exit(2);
    if (invoke(SYS_MEMSTAT, 0, 0, 0) != free)
        exit(7);
    if (invoke(SYS_MMAP, a, 8193, 0) != a || s[4096] != 0)
        exit(3);
    long b = invoke(SYS_BRK, 0, 0, 0);
    if (invoke(SYS_BRK, b + 8200, 0, 0))
        exit(4);
    ((volatile int *)b)[2048] = 3;
    if (invoke(SYS_BRK, b, 0, 0) || write(1, (void *)b, 1) != -1)
        exit(5);
    puts("PASS anonymous mappings and break\n");
    exit(0);
}
