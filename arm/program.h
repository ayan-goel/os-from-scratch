#pragma once
#include "board.h"
#define PAGE 4096
#define USER_SIZE (2UL << 20)
#define STACK_PAGE 496
#define R_X 5
#define RW_ 6
typedef struct {
    uint64_t entry;
    uint8_t perm[512];
    uint64_t end;
} Layout;
int plan_elf(const void *file, uint64_t size, Layout *layout);
void copy_elf(const void *file, uint8_t *memory);
