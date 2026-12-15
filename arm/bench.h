#pragma once
#include "board.h"

void bench_start(const char *policy, const char *workload);
void bench_check(void);
extern int measuring;
#include "smp.h"
typedef struct {
    uint64_t calls, cycles, hits, hit_cycles;
} Sample;
Sample *bench_cpu(void);
static inline uint64_t sample_cycles(void) {
    uint64_t n;
    __asm__ volatile("isb; mrs %0, pmccntr_el0; isb" : "=r"(n)::"memory");
    return n;
}
