#include "client.h"
static Command line;
static Output output_ring;
static unsigned scroll;
static void terminal(int x, int y) {
    enum { ROWS = 13, COLS = 64 };
    static char lines[ROWS][COLS + 1];
    int row = 0, col = 0;
    memset(lines, 0, sizeof lines);
    uint64_t limit = output_ring.head;
    // Page through logical lines without consuming shared stdout.
    unsigned skipped = 0;
    while (limit > output_ring.tail && skipped < scroll) {
        if (output_ring.data[--limit % 4096] == '\n' && limit + 1 < output_ring.head)
            skipped++;
    }
    if (limit == output_ring.tail && scroll) {
        scroll = 0;
        limit = output_ring.head;
    }
    for (uint64_t i = output_ring.tail; i < limit; i++) {
        char c = output_ring.data[i % 4096];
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
        text(x + 17, y + 14 + (i - start) * 19, s, *s == '$' ? MINT : TERMINAL_TEXT, MONO);
    }
    box(x + 16, y + 264, 514, 1, TERMINAL_RULE);
    text(x + 17, y + 275, "$", MINT, BOLD);
    const char *s = line.text;
    while (width(s, MONO) > 475)
        s++;
    text(x + 37, y + 275, s, WHITE, MONO);
    box(x + 39 + width(s, MONO), y + 277, 8, 15, TITLE_ACTIVE);
}

void render(Messages *batch) {
    for (int i = 0; i < batch->count; i++) {
        int c = batch->queue[i].key;
        int n = strlen(line.text);
        if (c == UP) {
            scroll++;
            continue;
        }
        if (c == DOWN) {
            if (scroll)
                scroll--;
            continue;
        }
        scroll = 0;
        if (c == 10) {
            invoke(SYS_COMMAND, (long)&line, 0, 0);
            line.text[0] = 0;
        } else if (c == 8 && n)
            line.text[n - 1] = 0;
        else if (c >= 32 && c < 127 && n < 127) {
            line.text[n] = c;
            line.text[n + 1] = 0;
        }
    }
    invoke(SYS_OUTPUT, (long)&output_ring, 0, 0);
    box(0, 0, W, H, TERMINAL_BG);
    terminal(0, 0);
}
