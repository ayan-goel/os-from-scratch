#include "draw.h"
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
    // Bound the atlas without depending on the JIT's 32-bit CMN carry
    // handling when a translated text loop gets hot.
    volatile int index = c - 32;
    if (index < 0 || index > 94)
        return atlas[font]['?' - 32];
    return atlas[font][index];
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
