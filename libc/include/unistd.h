#pragma once
#include "abi.h"
typedef unsigned long size_t;
typedef long ssize_t;
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
static inline int open(const char *s, int flags, ...) {
    return invoke(SYS_OPEN, (long)s, flags, 0);
}
static inline int close(int f) {
    return invoke(SYS_CLOSE, f, 0, 0);
}
static inline ssize_t read(int f, void *s, size_t n) {
    return invoke(SYS_READ, f, (long)s, n);
}
static inline ssize_t write(int f, const void *s, size_t n) {
    return invoke(SYS_WRITE, f, (long)s, n);
}
static inline long lseek(int f, long off, int how) {
    return invoke(SYS_SEEK, f, off, how);
}
static inline int stat(const char *s, FileInfo *out) {
    return invoke(SYS_STAT, (long)s, (long)out, 0);
}
static inline int mkdir(const char *s, unsigned mode) {
    return invoke(SYS_MKDIR, (long)s, mode, 0);
}
static inline int unlink(const char *s) {
    return invoke(SYS_UNLINK, (long)s, 0, 0);
}
static inline int rename(const char *s, const char *t) {
    return invoke(SYS_RENAME, (long)s, (long)t, 0);
}
static inline int readdir(int f, FileInfo *out) {
    return invoke(SYS_READDIR, f, (long)out, 0);
}
static inline int getpid(void) {
    return invoke(SYS_GETPID, 0, 0, 0);
}
static inline int fork(void) {
    return invoke(SYS_FORK, 0, 0, 0);
}
static inline int wait(int *status) {
    return invoke(SYS_WAIT, (long)status, 0, 0);
}
static inline int exec(const char *name) {
    return invoke(SYS_EXEC, (long)name, 0, 0);
}
static inline int kill(int pid) {
    return invoke(SYS_KILL, pid, 0, 0);
}
static inline int pipe(int *f) {
    return invoke(SYS_PIPE, (long)f, 0, 0);
}
static inline int dup2(int a, int b) {
    return invoke(SYS_DUP2, a, b, 0);
}
static inline long uptime_ms(void) {
    return invoke(SYS_TIME, 0, 0, 0);
}
static inline void sleep_ticks(long n) {
    invoke(SYS_SLEEP, n, 0, 0);
}
static inline void *mmap(void *addr, size_t n) {
    return (void *)invoke(SYS_MMAP, (long)addr, n, 0);
}
static inline int munmap(void *addr, size_t n) {
    return invoke(SYS_MUNMAP, (long)addr, n, 0);
}
static inline long brk(void *end) {
    return invoke(SYS_BRK, (long)end, 0, 0);
}
static inline int chmod(const char *path, unsigned mode) {
    return invoke(SYS_CHMOD, (long)path, mode, 0);
}
static inline int chdir(const char *path) {
    return invoke(SYS_CHDIR, (long)path, 0, 0);
}
static inline int getcwd(char path[PATH_LIMIT]) {
    return invoke(SYS_GETCWD, (long)path, 0, 0);
}
