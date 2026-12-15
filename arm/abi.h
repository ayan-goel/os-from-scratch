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
