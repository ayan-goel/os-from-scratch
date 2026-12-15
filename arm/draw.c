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
void present(void) {
    uint64_t *a = (void *)scanout, *b = (void *)canvas;
    for (unsigned i = 0; i < sizeof(canvas) / 8; i++)
        a[i] = b[i];
}
void box(int x, int y, int w, int h, Color c) {
    int right = x + w, bottom = y + h;
    if (x < 0)
        x = 0;
    if (y < 0)
        y = 0;
    if (right > W)
        right = W;
    if (bottom > H)
        bottom = H;
    for (int j = y; j < bottom; j++)
        for (int i = x; i < right; i++)
            canvas[j][i] = c;
}
Color blend(Color a, Color b, unsigned t) {
    unsigned inv = 256 - t;
    return ((((a & 0xff00ff) * inv + (b & 0xff00ff) * t) >> 8) & 0xff00ff) |
           ((((a & 0xff00) * inv + (b & 0xff00) * t) >> 8) & 0xff00);
}
extern const uint8_t atlas[3][95][289];
static const uint8_t *glyph(int c, int font) {
    return atlas[font][(c < 32 || c > 126 ? '?' : c) - 32];
}
int width(const char *s, int font) {
    int n = 0;
    while (*s)
        n += glyph(*s++, font)[0];
    return n;
}
void text(int x, int y, const char *s, Color c, int font) {
    while (*s && x < W) {
        const uint8_t *g = glyph(*s++, font);
        for (int j = 0; j < 18; j++)
            for (int i = 0; i < 16; i++) {
                unsigned t = g[1 + j * 16 + i];
                if (t && (unsigned)(x + i) < W && (unsigned)(y + j) < H)
                    canvas[y + j][x + i] = blend(canvas[y + j][x + i], c, t);
            }
        x += g[0];
    }
}
