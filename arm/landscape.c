#include "ui.h"

// The host tool bakes the terrain once. The guest expands palette indices
// at boot so dragging a window needs just a copy of the cached background.
extern const struct {
    Color palette[256];
    uint8_t rows[H][W];
} relief;

static Color scene[H][W];
void wallpaper(void) {
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++)
            scene[y][x] = relief.palette[relief.rows[y][x]];
}

void restore(void) {
    memcpy(canvas, scene, sizeof scene);
}
