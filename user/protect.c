#include "ulib.h"
__attribute__((section(".text.boot"))) void _start(void) {
    volatile int private = 42;
    for (int test = 0; test < 3; test++) {
        int pid = fork();
        if (!pid) {
            private = 5;
            if (!test)
                *(volatile int *)0x80000000 = 3;
            if (test == 1)
                *(volatile int *)0x40080000 = 7;
            if (test == 2)
                ((void (*)(void)) & private)();
            exit(3);
        }
        int status = 0;
        if (pid < 0 || wait(&status) != pid || private != 42 || status != -1)
            exit(2);
    }
    puts("PASS isolated faults\n");
    exit(0);
}
