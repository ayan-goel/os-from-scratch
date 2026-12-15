#pragma once
#include "board.h"
#define QLEN 64
typedef struct {
    uint64_t addr;
    uint32_t len;
    uint16_t flags, next;
} Desc;
typedef struct {
    uintptr_t port;
    Desc desc[QLEN] __attribute__((aligned(16)));
    struct {
        uint16_t flags, index, id[QLEN];
    } avail;
    volatile struct {
        uint16_t flags, index;
        struct {
            uint32_t id, len;
        } item[QLEN];
    } used;
    uint16_t seen;
    unsigned number, length;
} Queue;
int queue_open(Queue *q, uintptr_t port, uint32_t features);
void submit(Queue *q, unsigned id);
int completed(Queue *q);
void devices(void);
void input_poll(void);
void key(int c);
void pointer(int x, int y, int down);
enum { LEFT = 128, RIGHT, UP, DOWN, DEL, HOME, END };
int queue_pair(Queue *q, Queue *tx, uintptr_t port, uint32_t features);
int game_key(unsigned code,int value);
