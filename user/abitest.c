#include "ulib.h"
__attribute__((section(".text.boot"))) void _start(void) {
    if (invoke(900, 0, 0, 0) != -1 || write(1, (void *)0x40080000, 1) != -1 ||
        write(1, (void *)0x801fffff, 4) != -1 || exec("absent") != -1)
        exit(2);
    Messages m;
    if (invoke(SYS_EVENT, (long)&m, 0, 0) != -1 || invoke(SYS_SHOW, (long)"test", 0, 0) != -1 ||
        invoke(SYS_FRAME, (long)&m, 0, 0) != -1)
        exit(9);
    long start = invoke(SYS_TIME, 0, 0, 0);
    int pid = fork();
    if (!pid) {
        sleep(1000);
        exit(9);
    }
    sleep(3);
    int status;
    if (pid <= 0 || pid == getpid() || invoke(SYS_KILL, pid, 0, 0) || wait(&status) != pid ||
        status != -1 || invoke(SYS_TIME, 0, 0, 0) <= start || wait(NULL) != -1)
        exit(3);
    puts("PASS process ABI\n");
    exit(0);
}
