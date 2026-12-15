#pragma once
#include "defs.h"
#include "dev/uart.h"

#define REG(addr) (*(volatile uint32_t *)(uintptr_t)(addr))
#define READ(reg)                                                                              \
    ({                                                                                         \
        uint64_t r;                                                                            \
        __asm__ volatile("mrs %0, " #reg : "=r"(r));                                           \
        r;                                                                                     \
    })
#define WRITE(reg, v) __asm__ volatile("msr " #reg ", %0" ::"r"((uint64_t)(v)) : "memory")
extern volatile uint64_t ticks, timer_interval;
void *memset(void *, int, uint64_t);
void *memcpy(void *, const void *, uint64_t);
uint64_t millis(void);
void board_init(void);
int timer_irq(void);
void map_user(void *base, const uint8_t *perm);
void console_key(int c);
int run_program(const char *name,const char *args);
