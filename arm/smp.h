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
void schedule_cpu(void) __attribute__((noreturn));
void start_scheduling(void);
void acquire_kernel(void);
void release_kernel(void);
void queue_assign(unsigned slot);
void queue_select(void);
void note_dispatch(int pid);
