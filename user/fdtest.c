#include "ulib.h"
__attribute__((section(".text.boot"))) void _start(void) {
    const char *path = "offset";
    long f = invoke(SYS_OPEN, (long)path, O_CREAT | O_RDWR, 0);
    if (f != 3 || write(f, "abc", 3) != 3 || invoke(SYS_SEEK, f, -2, 1) != 1)
        exit(1);
    int pid = fork();
    char c;
    int status;
    if (!pid)
        exit(invoke(SYS_READ, f, (long)&c, 1) != 1 || c != 'b');
    if (wait(&status) != pid || status || invoke(SYS_READ, f, (long)&c, 1) != 1 || c != 'c')
        exit(2);
    long g = invoke(SYS_OPEN, (long)path, 0, 0);
    if (invoke(SYS_READ, g, (long)&c, 1) != 1 || c != 'a' || invoke(SYS_READ, f, (long)&c, 1))
        exit(3);
    FileInfo st;
    if (invoke(SYS_STAT, (long)path, (long)&st, 0) || st.size != 3 ||
        invoke(SYS_CLOSE, f, 0, 0) || write(f, "x", 1) != -1)
        exit(4);
    long root = invoke(SYS_OPEN, (long)"/", O_DIRECTORY, 0);
    if (invoke(SYS_READDIR, root, (long)&st, 0) != 1)
        exit(5);
    puts("PASS file descriptions\n");
    exit(0);
}
