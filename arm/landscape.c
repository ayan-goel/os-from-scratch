#include "ui.h"

// Fixed-point layers keep the wallpaper identical with FP disabled at EL1.
static Color scene[H][W];
static unsigned seed = 42;
static unsigned noise(void) {
    seed = seed * 1664525 + 1013904223;
    return seed >> 16;
}
static void pine(int x, int y, int h, Color ink) {
    // Keep the loop limit explicit on QEMU-Wasm 8.2. Its JIT mishandles
    // the carry flag in Clang’s negative induction variable optimization.
    volatile int limit = h;
    for (int j = 0; j < limit; j++) {
        int r = (j * 3 + (int)(noise() % 13)) / 15;
        box(x - r, y - h + j, r * 2 + 1, 1, ink);
    }
}
void wallpaper(void) {
    for (int y = 0; y < H; y++) {
        Color sky = y < 240   ? blend(0x334599, 0xc88bc0, y * 256 / 240)
                    : y < 442 ? blend(0xc88bc0, 0xffba82, (y - 240) * 256 / 202)
                              : blend(0xe68c90, 0x342f70, (y - 442) * 256 / 326);
        for (int x = 0; x < W; x++) {
            int d = (x - 778) * (x - 778) + (y - 228) * (y - 228);
            Color c = d < 58 * 58 ? blend(0xfff6cc, 0xffd19d, (y - 170) * 2) : sky;
            if (d >= 58 * 58 && d < 60000 && y < 442)
                c = blend(c, 0xffb179, (60000 - d) / 512);
            canvas[y][x] = blend(c, noise() & 1 ? WHITE : 0, noise() % 9);
        }
    }
    for (int i = 0; i < 92; i++)
        box(noise() % W, noise() % 196, 1, 1, 0xffebdf);
    // Three ridgelines frame the sun. Interpolate the silhouette at 64 px intervals.
    static const int ridges[][17] = {
        {210, 260, 240, 321, 280, 315, 300, 329, 256, 318, 348, 332, 375, 342, 291, 322, 240},
        {254, 316, 371, 305, 372, 381, 360, 396, 345, 390, 373, 412, 392, 360, 384, 343, 312},
        {322, 344, 384, 352, 402, 372, 407, 421, 414, 425, 438, 417, 405, 412, 388, 400, 376}};
    Color layers[] = {0xa36097, 0x714887, 0x433974};
    for (int j = 0; j < 3; j++) {
        int offset = 0;
        for (int x = 0; x < W; x++) {
            int k = x / 64;
            offset = offset * 15 / 16 + (int)(noise() % 5) - 2;
            int top =
                (ridges[j][k] * (64 - x % 64) + ridges[j][k + 1] * (x % 64)) / 64 + offset;
            box(x, top, 1, 442 - top, layers[j]);
        }
    }
    for (int i = 0; i < 1750; i++) {
        int y = 442 + noise() % 326, x = noise() % W;
        int dist = x > 778 ? x - 778 : 778 - x;
        box(x, y, noise() % 40 + 1, 1,
            blend(canvas[y][x], dist < (y - 330) / 3 ? 0xffcf8f : 0x573174, noise() % 125));
    }
    for (int x = 0; x < W; x++) {
        int y = 610 + x / 4 - (x - 520) * (x - 520) / 2500;
        if (x > 650)
            y = 772 - (x - 650) * 2 / 5;
        box(x, y, 1, H - y, 0x1e234b);
        if (noise() % 7 == 0)
            pine(x, y, 14 + noise() % 65, 0x1e234b);
    }
    for (int x = 0; x < W; x++) {
        int y = 670 + x / 6;
        if (x > 670)
            y = 790 - (x - 670) / 3;
        box(x, y, 1, H - y, 0x131831);
        if (noise() % 17 == 0)
            pine(x, y, 30 + noise() % 140, 0x131831);
    }
    memcpy(scene, canvas, sizeof scene);
}
void restore(void) {
    memcpy(canvas, scene, sizeof scene);
}
