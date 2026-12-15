#include "io.h"
#include "shell.h"
#include "ui.h"
#include "virtio.h"

static void terminal(int x, int y) {
    enum { ROWS = 13, COLS = 64 };
    static char lines[ROWS][COLS + 1];
    int row = 0, col = 0;
    memset(lines, 0, sizeof lines);
    for (uint64_t i = output_ring.tail; i < output_ring.head; i++) {
        char c = output_ring.buf[i % output_ring.cap];
        if (c == '\r')
            continue;
        if (c == '\n' || col == COLS) {
            row = (row + 1) % ROWS;
            col = 0;
            memset(lines[row], 0, COLS + 1);
            if (c == '\n')
                continue;
        }
        lines[row][col++] = c;
    }
    int start = 0;
    if (!col)
        row = (row + ROWS - 1) % ROWS;
    while (start < ROWS && !lines[(row + 1 + start) % ROWS][0])
        start++;
    for (int i = start; i < ROWS; i++) {
        const char *s = lines[(row + 1 + i) % ROWS];
        text(x + 17, y + 14 + (i - start) * 19, s, *s == '$' ? 0x69e8cb : 0xe3e7f9, MONO);
    }
    box(x + 16, y + 264, 514, 1, 0x30364c);
    text(x + 17, y + 275, "$", 0x69e8cb, BOLD);
    const char *s = shell_current_input();
    while (width(s, MONO) > 475)
        s++;
    text(x + 37, y + 275, s, WHITE, MONO);
    box(x + 39 + width(s, MONO), y + 277, 7, 15, 0x69e8cb);
}
void paint(int app, int x, int y) {
    if (app == TERMINAL)
        terminal(x, y);
    if (app == FILES)
        draw_files(x, y);
    if (app == EDITOR)
        draw_editor(x, y);
}
void click(int app, int x, int y) {
    if (app == FILES || app == EDITOR)
        doc_click(app, x, y);
}
void type(int app, int c) {
    if (app == TERMINAL)
        console_key(c);
    if (app == EDITOR)
        edit_key(c);
}
int update(int focus, uint64_t now) {
    (void)focus;
    (void)now;
    static uint64_t head;
    int changed = head != output_ring.head;
    head = output_ring.head;
    return changed;
}
