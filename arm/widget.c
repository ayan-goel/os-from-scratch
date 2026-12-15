#include "ui.h"
void rounded(int x, int y, int w, int h, int r, Color c) {
    box(x, y + r, w, h - 2 * r, c);
    for (int j = 0; j < r; j++) {
        int i = 0;
        while ((r - i) * (r - i) + (r - j - 1) * (r - j - 1) > r * r)
            i++;
        box(x + i, y + j, w - 2 * i, 1, c);
        box(x + i, y + h - j - 1, w - 2 * i, 1, c);
    }
}
void outline(int x, int y, int w, int h, Color color) {
    box(x, y, w, 1, color);
    box(x, y + h - 1, w, 1, color);
    box(x, y, 1, h, color);
    box(x + w - 1, y, 1, h, color);
}
void button(int x, int y, int w, const char *label, int selected) {
    rounded(x, y, w, 28, 3, selected ? ACCENT : LINE);
    if (!selected)
        rounded(x + 1, y + 1, w - 2, 26, 2, WHITE);
    text(x + (w - width(label, UI)) / 2, y + 5, label, selected ? WHITE : INK, UI);
}
