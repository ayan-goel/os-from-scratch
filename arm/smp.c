#include "smp.h"
extern void secondary_entry(void);
unsigned cpu_count = 1;
uint64_t cpu_ticks[CORES];
static unsigned awake[CORES];
void secondary(void) {
    board_init();
    unsigned id = cpu_id();
    for (;;) {
        __asm__ volatile("wfi");
        if (timer_irq())
            __atomic_store_n(&awake[id], 1, __ATOMIC_RELEASE);
    }
}
void start_cores(void) {
    for (unsigned i = 1; i < CORES; i++) {
        register unsigned long fn __asm__("x0") = 0xc4000003;
        register unsigned long target __asm__("x1") = i;
        register unsigned long entry __asm__("x2") = (uintptr_t)secondary_entry;
        register unsigned long arg __asm__("x3") = i;
        __asm__ volatile("hvc #0" : "+r"(fn) : "r"(target), "r"(entry), "r"(arg) : "memory");
        // PSCI returns INVALID_PARAMETERS for the first absent affinity.
        if ((int)fn == -2)
            break;
        KASSERT(!fn, "PSCI CPU_ON");
        uint64_t deadline = millis() + 2000;
        while (!__atomic_load_n(&awake[i], __ATOMIC_ACQUIRE)) {
            KASSERT(millis() < deadline, "secondary timer startup");
            __asm__ volatile("yield");
        }
        cpu_count++;
    }
    uart_puts("Online CPUs: ");
    uart_putdec(cpu_count);
    uart_putc('\n');
}
void smp_report(void) {
    for (unsigned i = 0; i < cpu_count; i++) {
        uart_puts("CPU ");
        uart_putdec(i);
        uart_puts(" ticks=");
        uart_putdec(cpu_ticks[i]);
        uart_putc('\n');
    }
}
