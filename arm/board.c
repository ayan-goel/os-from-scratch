#include "board.h"
#include "smp.h"
#include "space.h"

#define PL011 0x09000000
void uart_putc(char c) {
    while (REG(PL011 + 24) & 32) {
    }
    REG(PL011) = c;
}
int uart_getc(void) {
    return REG(PL011 + 24) & 16 ? -1 : REG(PL011) & 255;
}
void uart_puts(const char *s) {
    while (*s)
        uart_putc(*s++);
}
void uart_putdec(uint64_t v) {
    if (v >= 10)
        uart_putdec(v / 10);
    uart_putc('0' + v % 10);
}
void uart_puthex64(uint64_t v) {
    uart_puts("0x");
    for (int i = 60; i >= 0; i -= 4)
        uart_putc("0123456789abcdef"[(v >> i) & 15]);
}
void panic(const char *s) {
    uart_puts("PANIC ");
    uart_puts(s);
    uart_putc('\n');
    for (;;)
        __asm__ volatile("wfi");
}
void fatal(void) {
    uart_puthex64(READ(esr_el1));
    uart_puthex64(READ(elr_el1));
    uart_puthex64(READ(far_el1));
    panic("EL1 exception");
}

// A 39-bit VA with 4 KiB granules starts at level 1. Only the private
// third GiB has EL0 permissions. Device memory must never be speculated.
static uint64_t root[512] __attribute__((aligned(4096)));
#define NORMAL 0x704UL
#define PXN (1UL << 53)
#define UXN (1UL << 54)
static void mmu(void) {
    if (!cpu_id()) {
        root[0] = 0x401 | PXN | UXN;
        root[1] = 0x40000001 | NORMAL | UXN;
        spaces_boot(root);
    }
    WRITE(mair_el1, 0xff00);
    WRITE(tcr_el1, 25 | (3 << 12) | (1 << 10) | (1 << 8) | (1 << 23));
    WRITE(ttbr0_el1, root);
    __asm__ volatile("dsb sy; isb; tlbi vmalle1; dsb sy; isb" ::: "memory");
    WRITE(sctlr_el1, READ(sctlr_el1) | 0x1005);
    __asm__ volatile("isb" ::: "memory");
}
volatile uint64_t ticks, timer_interval = 100000;
uint64_t millis(void) {
    return READ(cntvct_el0) / (READ(cntfrq_el0) / 1000);
}
static void arm_timer(void) {
    // The shell stores the interval in legacy 10 MHz units.
    WRITE(cntv_tval_el0, READ(cntfrq_el0) * timer_interval / 10000000);
    WRITE(cntv_ctl_el0, 1);
    __asm__ volatile("isb");
}
void board_init(void) {
    WRITE(cpacr_el1, 3UL << 20);
    __asm__ volatile("isb");
    mmu();
    // virt places a redistributor and SGI frame at a 128 KiB stride per core.
    unsigned offset = cpu_id() * 0x20000;
    REG(0x080a0014 + offset) &= ~2u;
    while (REG(0x080a0014 + offset) & 4) {
    }
    if (!cpu_id())
        REG(0x08000000) = 0x12;
    REG(0x080b0080 + offset) = 0xffffffff;
    REG(0x080b0418 + offset) = 0x80808080;
    REG(0x080b0100 + offset) = 1 << 27;
    WRITE(icc_sre_el1, 1);
    __asm__ volatile("isb");
    WRITE(icc_pmr_el1, 255);
    WRITE(icc_igrpen1_el1, 1);
    arm_timer();
}
int timer_irq(void) {
    uint64_t id = READ(icc_iar1_el1);
    if (id >= 1020)
        return 0;
    if (id == 27) {
        arm_timer();
        cpu_ticks[cpu_id()]++;
        if (!cpu_id())
            ticks++;
    }
    WRITE(icc_eoir1_el1, id);
    return id == 27;
}
