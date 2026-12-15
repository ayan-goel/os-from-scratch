#include "smp.h"
extern void secondary_entry(void);
unsigned cpu_count = 1;
uint64_t cpu_ticks[CORES];
static unsigned awake[CORES], ready;
void start_scheduling(void) {
    __atomic_store_n(&ready, 1, __ATOMIC_RELEASE);
}
void secondary(void) {
    board_init();
    unsigned id = cpu_id();
    while (!__atomic_load_n(&ready, __ATOMIC_ACQUIRE)) {
        __asm__ volatile("wfi");
        if (timer_irq())
            __atomic_store_n(&awake[id], 1, __ATOMIC_RELEASE);
    }
    schedule_cpu();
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
#include "proc.h"
static unsigned next_ticket, serving;
static uint64_t masks[CORES], dispatches[CORES];
static unsigned owner[NPROC], peak;
uint64_t eligible_mask;
proc_t *cpu_current[CORES];

// One ticket lock serializes EL1 mutations. Drop it for EL0 execution and
// WFI. No other CPU may recycle a RUNNING slot before its trap returns.
void acquire_kernel(void) {
    unsigned ticket = __atomic_fetch_add(&next_ticket, 1, __ATOMIC_RELAXED);
    while (__atomic_load_n(&serving, __ATOMIC_ACQUIRE) != ticket)
        __asm__ volatile("yield");
}
void release_kernel(void) {
    __atomic_fetch_add(&serving, 1, __ATOMIC_RELEASE);
}
void queue_assign(unsigned slot) {
    unsigned load[CORES] = {0};
    for (int i = 0; i < NPROC; i++)
        if (proc_table[i].state == RUNNING || proc_table[i].state == RUNNABLE)
            load[owner[i]]++;
    unsigned best = 0;
    for (unsigned i = 1; i < cpu_count; i++)
        if (load[i] < load[best])
            best = i;
    owner[slot] = best;
}
void queue_select(void) {
    unsigned cpu = cpu_id();
    // Reconcile queue membership at dispatch so wakeups from wait, IPC and
    // timers all pass through the same ownership check.
    memset(masks, 0, sizeof masks);
    for (int i = 0; i < NPROC; i++)
        if (proc_table[i].state == RUNNABLE)
            masks[owner[i]] |= 1UL << i;
    if (!masks[cpu])
        for (unsigned i = 0; i < cpu_count; i++) {
            uint64_t queue = masks[i];
            if (!queue || (!cpu_current[i] && !(queue & (queue - 1))))
                continue;
            unsigned slot = __builtin_ctzl(queue);
            masks[cpu] = 1UL << slot;
            masks[i] &= ~masks[cpu];
            owner[slot] = cpu;
            break;
        }
    eligible_mask = masks[cpu];
}
void note_dispatch(int pid) {
    unsigned cpu = cpu_id(), active = 0;
    owner[current - proc_table] = cpu;
    dispatches[cpu]++;
    for (unsigned i = 0; i < cpu_count; i++)
        if (cpu_current[i]) {
            KASSERT(i == cpu || cpu_current[i]->pid != pid, "duplicate dispatch");
            active++;
        }
    if (active > peak)
        peak = active;
}

void smp_report(void) {
    for (unsigned i = 0; i < cpu_count; i++) {
        uart_puts("CPU ");
        uart_putdec(i);
        uart_puts(" ticks=");
        uart_putdec(cpu_ticks[i]);
        uart_puts(" dispatches=");
        uart_putdec(dispatches[i]);
        uart_putc('\n');
    }
    uart_puts("Peak active=");
    uart_putdec(peak);
    uart_putc('\n');
}
