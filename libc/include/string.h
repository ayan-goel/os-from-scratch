#pragma once
#include "runtime.h"
typedef unsigned long size_t;
int strcmp(const char *, const char *);
char *strcpy(char *, const char *);
char *strchr(const char *, int);
void *memcpy(void *, const void *, size_t);
void *memset(void *, int, size_t);
int memcmp(const void *, const void *, size_t);
