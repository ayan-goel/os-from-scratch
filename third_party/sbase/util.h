// Adapt sbase's support functions to Summit's synchronous output streams.
#pragma once
#include "arg.h"
#include <stdlib.h>
char *argv0;
static inline void weprintf(const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    vfprintf(stderr, fmt, args);
    va_end(args);
    fputs(" I/O error\n", stderr);
}
static inline void eprintf(const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    vfprintf(stderr, fmt, args);
    va_end(args);
    exit(1);
}
static inline int fshut(FILE *stream, const char *name) {
    if (stream->error)
        weprintf("write %s:", name);
    return stream->error;
}
