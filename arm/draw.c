#include "draw.h"

Color canvas[H][W];
static Color scanout[H][W] __attribute__((aligned(4096)));
#define FW 0x09020000
static void select_item(uint16_t id) {
    *(volatile uint16_t *)(FW + 8) = __builtin_bswap16(id);
}
static uint8_t data(void) {
    return *(volatile uint8_t *)FW;
}
static uint32_t number(int bytes) {
    uint32_t n = 0;
    while (bytes--)
        n = n * 256 + data();
    return n;
}
int display_init(void) {
    // fw_cfg directory entries and DMA packets use network byte order even
    // on little-endian guests. The scanout format itself is XRGB8888.
    select_item(0x19);
    unsigned count = number(4);
    for (unsigned i = 0; i < count; i++) {
        number(4);
        unsigned id = number(2);
        number(2);
        int match = 1;
        for (int j = 0; j < 56; j++) {
            int c = data();
            if (j < 10 && c != "etc/ramfb"[j])
                match = 0;
        }
        if (!match)
            continue;
        static uint32_t config[7];
        config[1] = __builtin_bswap32((uintptr_t)scanout);
        config[2] = __builtin_bswap32(0x34325258);
        config[4] = __builtin_bswap32(W);
        config[5] = __builtin_bswap32(H);
        config[6] = __builtin_bswap32(W * 4);
        static volatile struct {
            uint32_t control, len;
            uint64_t addr;
        } packet;
        packet.control = __builtin_bswap32((id << 16) | 24);
        packet.len = __builtin_bswap32(sizeof config);
        packet.addr = __builtin_bswap64((uintptr_t)config);
        __asm__ volatile("dsb sy" ::: "memory");
        *(volatile uint64_t *)(FW + 16) = __builtin_bswap64((uintptr_t)&packet);
        uint64_t end = millis() + 100;
        while (packet.control && millis() < end) {
        }
        return !packet.control;
    }
    return 0;
}
// Give the browser a stable scanout identity independent of the palette.
// Odd sequence numbers mark a copy in progress, even numbers a complete frame.
volatile uint32_t display_state[2];
void present(void) {
    display_state[1]++;
    __asm__ volatile("dmb ishst" ::: "memory");
    uint64_t *a = (void *)scanout, *b = (void *)canvas;
    for (unsigned i = 0; i < sizeof(canvas) / 8; i++)
        a[i] = b[i];
    __asm__ volatile("dmb ishst" ::: "memory");
    display_state[0] = (uintptr_t)scanout;
    display_state[1]++;
}
