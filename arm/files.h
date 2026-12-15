#pragma once
#include "proc.h"
long file_call(proc_t *p, uint64_t *args);
void files_init(proc_t *p);
void files_fork(proc_t *parent, proc_t *child);
void files_exit(proc_t *p);
int user_string(proc_t *p, uint64_t addr, char *dst, unsigned limit);
#define RETRY_IO (-4096L)
