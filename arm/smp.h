#pragma once
#include "board.h"
#define CORES 4
static inline unsigned cpu_id(void) {
    return READ(mpidr_el1) & 255;
}
extern unsigned cpu_count;
extern uint64_t cpu_ticks[CORES];
void start_cores(void);
void smp_report(void);
