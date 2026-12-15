#include "ulib.h"
static volatile int words[4096];
__attribute__((section(".text.boot"))) void _start(void) {
    long free = invoke(SYS_MEMSTAT, 0, 0, 0), copies = invoke(SYS_MEMSTAT, 1, 0, 0);
    words[0] = 42;
    words[2048] = 43;
    for (int i = 0; i < 20; i++) {
        int pid = fork();
        if (!pid) {
            if (words[0] != 42 || words[2048] != 43)
                exit(1);
            words[0] = 9;
            if (invoke(SYS_GETARGS, (long)&words[2048], 0, 0))
                exit(2);
            exit(0);
        }
        int status;
        if (pid <= 0 || wait(&status) != pid || status || words[0] != 42 || words[2048] != 43)
            exit(3);
    }
    if (invoke(SYS_MEMSTAT, 0, 0, 0) != free || invoke(SYS_MEMSTAT, 1, 0, 0) < copies + 40)
        exit(4);
    puts("PASS COW user write, copyout and reclaim\n");
    exit(0);
}
