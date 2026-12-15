#include "ulib.h"
__attribute__((section(".text.boot"))) void _start(void) {
    int f[2], status;
    if (invoke(SYS_PIPE, (long)f, 0, 0))
        exit(1);
    int pid = fork();
    if (!pid) {
        invoke(SYS_CLOSE, f[0], 0, 0);
        if (invoke(SYS_DUP2, f[1], 1, 0) != 1)
            exit(2);
        invoke(SYS_CLOSE, f[1], 0, 0);
        for (int i = 0; i < 384; i++)
            if (write(1, &i, 4) != 4)
                exit(3);
        exit(0);
    }
    invoke(SYS_CLOSE, f[1], 0, 0);
    int n = 0, v;
    while (invoke(SYS_READ, f[0], (long)&v, 4) == 4)
        if (v != n++)
            exit(4);
    if (n != 384 || wait(&status) != pid || status)
        exit(5);
    puts("PASS pipe EOF and backpressure\n");
    exit(0);
}
