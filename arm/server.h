#pragma once
#include "proc.h"
void *user_range(proc_t *p, uint64_t va, uint64_t len, int write);
long window_service(proc_t *p, uint64_t *args);
void server_fence(void);
void server_poll(int focus);
void server_paint(int app, int x, int y);
void server_input(int app, int key, int x, int y);
int server_launch(int app);
void invalidate(void);
proc_t *server_ready(void);
void server_close(int app);
int launch_window(const char *name);
void server_exit(int pid);
