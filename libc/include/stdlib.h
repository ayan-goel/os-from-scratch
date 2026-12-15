#pragma once
#include "defs.h"
typedef unsigned long size_t;
void *malloc(size_t);
void *calloc(size_t, size_t);
void free(void *);
void *realloc(void *, size_t);
void exit(int) __attribute__((noreturn));
int atoi(const char *);
