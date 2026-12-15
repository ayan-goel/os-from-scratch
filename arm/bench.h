#pragma once
#include "board.h"

void bench_start(const char *policy, const char *workload);
void bench_check(void);
extern int measuring;
extern uint64_t pick_cycles, hit_cycles, pick_count, hit_count;
static inline uint64_t sample_cycles(void) {
    uint64_t n;
    __asm__ volatile("isb; mrs %0, pmccntr_el0; isb" : "=r"(n)::"memory");
    return n;
}
