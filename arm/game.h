#pragma once
#include "defs.h"
#define WAD_BASE 0x90000000UL
#define GAME_HEAP 0x94000000UL
#define REGION_SIZE (32UL << 20)
typedef struct {
    char magic[8];
    unsigned length;
    char filename[16];
} GameInfo;
