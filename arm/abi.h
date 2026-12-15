#pragma once
#include "defs.h"
enum {
    SYS_EVENT = 32,
    SYS_FRAME,
    SYS_OUTPUT,
    SYS_COMMAND,
    SYS_DOCS,
    SYS_SAVE,
    SYS_SHOW,
    SYS_TASKS,
    SYS_CLOCK
};
#define CW 550
#define CH 380
typedef struct {
    int key, x, y;
} Action;
typedef struct {
    int count, focused;
    uint64_t now;
    Action queue[64];
} Messages;
typedef struct {
    uint64_t head, tail;
    char data[4096];
} Output;
typedef struct {
    char text[128];
} Command;
static inline long invoke(long n, long a, long b, long c) {
    register long x0 __asm__("x0") = a, x1 __asm__("x1") = b, x2 __asm__("x2") = c,
                     x8 __asm__("x8") = n;
    __asm__ volatile("svc #0" : "+r"(x0) : "r"(x1), "r"(x2), "r"(x8) : "memory");
    return x0;
}
typedef struct {
    char name[32];
    unsigned size, version;
    char data[2000];
} Doc;
typedef struct {
    Doc entries[8];
    char error[64];
} DocList;
typedef struct {
    int pid, state;
    unsigned cpu_ticks, burst_count;
    char name[16];
} Task;
typedef struct {
    Task tasks[64];
    int policy, quantum;
    uint64_t switches;
} Snapshot;
// AArch64 SVC #0. x8 selects the operation, x0..x2 supply arguments.
// x0 returns a result or a negative error. The other registers survive.
enum {
    SYS_EXIT = 1,
    SYS_WRITE,
    SYS_GETPID,
    SYS_YIELD,
    SYS_SLEEP,
    SYS_FORK,
    SYS_EXEC,
    SYS_WAIT,
    SYS_KILL,
    SYS_TIME,
    SYS_OPEN,
    SYS_CLOSE,
    SYS_READ,
    SYS_SEEK,
    SYS_STAT,
    SYS_MKDIR,
    SYS_UNLINK,
    SYS_READDIR,
    SYS_RENAME,
    SYS_PIPE,
    SYS_DUP2,
    SYS_MMAP,
    SYS_MUNMAP,
    SYS_BRK,
    SYS_CHMOD,
    SYS_CHDIR,
    SYS_GETCWD,
    SYS_GETARGS,
    SYS_NET
};
#define O_RDONLY 0
#define O_WRONLY 1
#define O_RDWR 2
#define O_CREAT 4
#define O_TRUNC 8
#define O_APPEND 16
#define O_DIRECTORY 32
#define PATH_LIMIT 128
#define MODE_DIR 0040000
#define MODE_FILE 0100000
typedef struct {
    char name[PATH_LIMIT];
    uint64_t size, mtime;
    unsigned mode, ino;
} FileInfo;
