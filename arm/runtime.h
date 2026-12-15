#pragma once
#include "defs.h"
void *memmove(void *dst, const void *src, uint64_t n);
uint64_t strlen(const char *s);
char *decimal(char buf[21], uint64_t n);
int same(const char *a, const char *b);
