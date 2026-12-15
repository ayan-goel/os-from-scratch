#include "bench.h"
#include "fs.h"
#include "proc.h"
#include "runtime.h"
#include "sched.h"
#include "shell.h"
#include "trace.h"

int measuring;
static Sample stats[CORES];
static uint64_t start_tick;
Sample *bench_cpu(void) {
    Sample *s = &stats[cpu_id()];
    // The PMU is local to a CPU, so each core must enable it before
    // taking its first pair of readings, even when the first pick misses.
    if (!s->calls) {
        WRITE(pmccfiltr_el0, 0);
        WRITE(pmcr_el0, (1 << 6) | 5);
        WRITE(pmcntenset_el0, 1UL << 31);
        __asm__ volatile("isb");
    }
    return s;
}
static int occupied(void) {
    for (int i = 0; i < NPROC; i++)
        if (proc_table[i].state != UNUSED)
            return 1;
    return 0;
}
static void spawn(const inode_t *file) {
    KASSERT(proc_exec_static(file->data, file->size, USER_TEXT_BASE, file->name),
            "bench spawn");
}
void bench_start(const char *policy, const char *workload) {
    sched_policy_t *p = sched_policy_by_name(policy);
    int pair = same(workload, "concurrent");
    const inode_t *file = fs_lookup(pair ? "cpu_bound" : workload);
    // One sample per boot keeps cursor, classifier and bandit state independent.
    if (!p || !file || file->type != FT_BINARY || same(workload, "spin") || occupied() ||
        sched_total_decisions || measuring || timer_interval != 100000) {
        uart_puts("BENCH ERROR need a fresh boot and finite workload\n");
        return;
    }
    // HVF need not expose a PMU. Never substitute CNTVCT for PMU cycles.
    unsigned pmu = (READ(id_aa64dfr0_el1) >> 8) & 15;
    if (!pmu || pmu == 15) {
        uart_puts("BENCH ERROR PMU unavailable\n");
        return;
    }
    active_sched = p;
    p->on_activate();
    trace_reset();
    start_tick = ticks;
    measuring = 1;
    // Both processes become runnable before the first scheduler invocation.
    spawn(file);
    if (pair)
        spawn(fs_lookup("io_bound"));
    uart_puts("BENCH policy=");
    uart_puts(policy);
    uart_puts(" workload=");
    uart_puts(workload);
    uart_puts(" quantum_ms=10\n");
}
static void field(const char *name, uint64_t value) {
    uart_puts(name);
    uart_putdec(value);
}
void bench_check(void) {
    if (!measuring || occupied())
        return;
    measuring = 0;
    // Stop at the final reap so serial output and subsequent idle ticks
    // cannot inflate the sample. The host rejects any truncated trace.
    uint64_t events = trace_total(NULL, NULL);
    char dump[] = "trace 1024";
    shell_exec_command(dump);
    uint64_t pick_count = 0, hit_count = 0, pick_cycles = 0, hit_cycles = 0;
    for (unsigned i = 0; i < cpu_count; i++) {
        Sample *s = stats + i;
        field("CORE id=", i);
        field(" calls=", s->calls);
        field(" cycles=", s->cycles);
        field(" hits=", s->hits);
        field(" hit_cycles=", s->hit_cycles);
        uart_putc('\n');
        pick_count += s->calls;
        hit_count += s->hits;
        pick_cycles += s->cycles;
        hit_cycles += s->hit_cycles;
    }
    uart_puts("PMU");
    field(" calls=", pick_count);
    field(" cycles=", pick_cycles);
    field(" hits=", hit_count);
    field(" hit_cycles=", hit_cycles);
    field(" events=", events);
    field(" ticks=", ticks - start_tick);
    uart_puts("\nBENCH END\n");
}
