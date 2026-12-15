#include "board.h"

void *memset(void *dst, int v, uint64_t n) {
    for (uint64_t i = 0; i < n; i++)
        ((uint8_t *)dst)[i] = v;
    return dst;
}
void *memcpy(void *dst, const void *src, uint64_t n) {
    for (uint64_t i = 0; i < n; i++)
        ((uint8_t *)dst)[i] = ((const uint8_t *)src)[i];
    return dst;
}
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
static uint64_t middle[512] __attribute__((aligned(4096)));
static uint64_t leaf[512] __attribute__((aligned(4096)));
#define NORMAL 0x704UL
#define PXN (1UL << 53)
#define UXN (1UL << 54)
void map_user(void *text, void *stack) {
    // Break before make. ASID zero is reused on every switch.
    for (int i = 0; i < 4; i++)
        leaf[i] = 0;
    leaf[8] = 0;
    __asm__ volatile("dsb ishst; tlbi vmalle1; dsb ish; isb" ::: "memory");
    for (int i = 0; i < 4; i++)
        leaf[i] = ((uintptr_t)text + i * 4096) | NORMAL | PXN | 0xc3;
    leaf[8] = (uintptr_t)stack | NORMAL | PXN | UXN | 0x43;
    __asm__ volatile("dsb ishst; isb" ::: "memory");
}
static void mmu(void) {
    root[0] = 0x401 | PXN | UXN;
    root[1] = 0x40000001 | NORMAL | UXN;
    root[2] = (uintptr_t)middle | 3;
    middle[0] = (uintptr_t)leaf | 3;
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
    mmu();
    // GICv3 single redistributor on virt. PPI 27 is the virtual timer.
    REG(0x080a0014) &= ~2u;
    while (REG(0x080a0014) & 4) {
    }
    REG(0x08000000) = 0x12;
    REG(0x080b0080) = 0xffffffff;
    REG(0x080b0418) = 0x80808080;
    REG(0x080b0100) = 1 << 27;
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
        ticks++;
    }
    WRITE(icc_eoir1_el1, id);
    return id == 27;
}
