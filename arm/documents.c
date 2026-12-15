#include "store.h"
#include "ui.h"
#include "virtio.h"

enum { COLS = 57, ROWS = 12 };
static char name[32] = "notes.txt", body[MAX_TEXT + 1];
static unsigned pos, top;
static int naming, modified, source = -1;
static uint32_t revision;
static const char *message = "Tab switches fields     Ctrl+S saves";
static int starts[MAX_TEXT + 2], rows;

static int locate(void) {
    int row = 0, caret = 0;
    for (int i = 0; body[i]; i++) {
        if (body[i] == '\n' || i + 1 - starts[row] == COLS) {
            row++;
            starts[row] = i + 1;
            if ((unsigned)i < pos)
                caret = row;
        }
    }
    starts[row + 1] = strlen(body);
    rows = row + 1;
    return caret;
}
static int end_of(int row) {
    int end = starts[row + 1];
    if (row + 1 < rows)
        end--;
    return end;
}
static void open_note(int slot) {
    // Closing hides the editor. Never replace its unsaved buffer on file open.
    show(EDITOR);
    if (modified) {
        message = "Save first or press Ctrl+D to discard edits";
        return;
    }
    if (slot < 0 && documents[SLOTS - 1].name) {
        message = "Disk full. Open a file to edit it";
        return;
    }
    source = slot;
    revision = version_of(slot);
    memset(body, 0, sizeof body);
    memset(name, 0, sizeof name);
    if (slot >= 0) {
        const inode_t *file = &documents[slot];
        memcpy(name, file->name, strlen(file->name));
        memcpy(body, file->data, file->size);
    } else {
        for (int i = 0; i < SLOTS; i++) {
            memcpy(name, "note1.txt", 9);
            name[4] += i;
            if (!fs_lookup(name))
                break;
        }
    }
    pos = strlen(body);
    top = 0;
    naming = slot < 0;
    message = "Tab switches fields     Ctrl+S saves";
}
void editor_init(void) {
    for (int i = 0; i < SLOTS; i++) {
        if (documents[i].name && same(documents[i].name, name)) {
            source = i;
            revision = version_of(i);
            memcpy(body, documents[i].data, documents[i].size);
            pos = strlen(body);
            return;
        }
    }
}
static void save_note(void) {
    // A shell write can change the backing file while this buffer is hidden.
    // Require reopening it or choosing a fresh name before replacing edits.
    for (int i = 0; i < SLOTS; i++) {
        if (!documents[i].name || !same(name, documents[i].name))
            continue;
        if (i != source || version_of(i) != revision) {
            message = "File changed or exists. Choose a new name";
            return;
        }
    }
    const char *error = save(name, body, strlen(body));
    if (error) {
        message = error;
        return;
    }
    modified = 0;
    for (int i = 0; i < SLOTS; i++)
        if (documents[i].name && same(name, documents[i].name)) {
            source = i;
            revision = version_of(i);
        }
    message = "Saved to disk";
    uart_puts("Saved document ");
    uart_puts(name);
    uart_putc('\n');
}
void draw_files(int x, int y) {
    text(x + 18, y + 18, "Documents", INK, BOLD);
    button(x + 230, y + 12, 110, "New note", 1);
    int n = 0;
    for (int i = 0; i < SLOTS; i++) {
        const inode_t *file = &documents[i];
        if (!file->name)
            continue;
        int cy = y + 54 + i * 30;
        rounded(x + 14, cy, 328, 28, 5, i % 2 ? PAPER : 0xedeff7);
        box(x + 23, cy + 7, 10, 14, ACCENT);
        text(x + 42, cy + 5, file->name, INK, MONO);
        char buf[21];
        const char *size = decimal(buf, file->size);
        text(x + 331 - width(size, MONO), cy + 5, size, MUTED, MONO);
        n++;
    }
    if (!n) {
        rounded(x + 149, y + 105, 56, 38, 5, 0xfbb558);
        rounded(x + 149, y + 100, 26, 14, 5, 0xfbb558);
        rounded(x + 149, y + 112, 56, 32, 4, 0xffcf81);
        text(x + 101, y + 163, "No documents yet", INK, BOLD);
        text(x + 60, y + 190, "Create a note to get started.", MUTED, UI);
    }
    text(x + 17, y + 306,
         disk_error() ? disk_error() : "Virtio disk    /    8 slots    /    Sizes in bytes",
         MUTED, UI);
}
void draw_editor(int x, int y) {
    rounded(x + 14, y + 12, 290, 30, 6, naming ? ACCENT : 0xd5dbe8);
    rounded(x + 15, y + 13, 288, 28, 5, WHITE);
    text(x + 24, y + 18, name, INK, MONO);
    if (naming)
        box(x + 25 + width(name, MONO), y + 19, 2, 16, ACCENT);
    button(x + 314, y + 13, 78, "New", 0);
    button(x + 401, y + 13, 93, "Save", 1);
    rounded(x + 14, y + 54, 480, 255, 6, 0xdbe1ee);
    rounded(x + 15, y + 55, 478, 253, 5, WHITE);
    unsigned row = locate();
    if (row < top)
        top = row;
    if (row >= top + ROWS)
        top = row - ROWS + 1;
    for (int r = top; r < rows && r < (int)top + ROWS; r++) {
        char line[COLS + 1] = {0};
        int n = starts[r + 1] - starts[r];
        if (n && body[starts[r + 1] - 1] == '\n')
            n--;
        memcpy(line, body + starts[r], n);
        int cy = y + 63 + (r - top) * 20;
        text(x + 24, cy, line, INK, MONO);
        if (!naming && (int)row == r)
            box(x + 24 + (pos - starts[r]) * 8, cy + 2, 2, 16, ACCENT);
    }
    text(x + 17, y + 321, message, MUTED, UI);
    if (modified)
        text(x + 419, y + 321, "Edited", ACCENT, BOLD);
}
void doc_click(int app, int x, int y) {
    if (app == FILES) {
        if (x >= 230 && x < 340 && y >= 12 && y < 40)
            open_note(-1);
        if (y >= 54 && y < 294 && documents[(y - 54) / 30].name)
            open_note((y - 54) / 30);
        return;
    }
    if (y >= 12 && y <= 42) {
        if (x >= 401)
            save_note();
        else if (x >= 314)
            open_note(-1);
        else
            naming = 1;
    }
    if (y >= 54 && y < 309) {
        naming = 0;
        locate();
        int r = top + (y < 63 ? 0 : (y - 63) / 20);
        if (r >= rows) {
            pos = strlen(body);
            return;
        }
        int target = starts[r] + (x < 24 ? 0 : (x - 20) / 8);
        pos = target > end_of(r) ? end_of(r) : target;
    }
}
void edit_key(int c) {
    if (c == 19) {
        save_note();
        return;
    }
    if (c == 4) {
        modified = 0;
        open_note(source < 0 && documents[SLOTS - 1].name ? 0 : source);
        return;
    }
    if (c == 9) {
        naming = !naming;
        return;
    }
    if (naming) {
        unsigned n = strlen(name);
        if (c == 10) {
            naming = 0;
            return;
        }
        if (c == 8 && n)
            name[n - 1] = 0;
        else if (c >= 33 && c <= 126 && n < 31) {
            name[n] = c;
            name[n + 1] = 0;
        } else
            return;
    } else {
        unsigned n = strlen(body);
        int row = locate();
        if (c == LEFT) {
            if (pos)
                pos--;
            return;
        }
        if (c == RIGHT) {
            if (pos < n)
                pos++;
            return;
        }
        if (c == HOME) {
            pos = starts[row];
            return;
        }
        if (c == END) {
            pos = end_of(row);
            return;
        }
        if (c == UP || c == DOWN) {
            int r = row + (c == UP ? -1 : 1);
            if (r >= 0 && r < rows) {
                int target = starts[r] + pos - starts[row];
                pos = target > end_of(r) ? end_of(r) : target;
            }
            return;
        }
        if (c == 8 && pos) {
            pos--;
            memmove(body + pos, body + pos + 1, n - pos);
        } else if (c == DEL && pos < n)
            memmove(body + pos, body + pos + 1, n - pos);
        else if (c == 10 || (c >= 32 && c <= 126)) {
            if (n == MAX_TEXT) {
                message = "Document full (2000 bytes)";
                return;
            }
            memmove(body + pos + 1, body + pos, n - pos + 1);
            body[pos++] = c;
        } else
            return;
    }
    modified = 1;
    message = "Tab switches fields     Ctrl+S saves";
}
