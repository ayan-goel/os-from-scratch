#include "client.h"
#include "store.h"
static DocList list;
inode_t documents[INODES];
static void refresh(void) {
    invoke(SYS_DOCS, (long)&list, 0, 0);
    for (int i = 0; i < SLOTS; i++) {
        Doc *d = &list.entries[i];
        documents[i] =
            (inode_t){d->name[0] ? d->name : NULL, (uint8_t *)d->data, d->size, FT_TEXT};
    }
}
uint32_t version_of(int slot) {
    return slot < 0 ? 0 : list.entries[slot].version;
}
static const inode_t *lookup(const char *s) {
    for (int i = 0; i < SLOTS; i++)
        if (documents[i].name && same(documents[i].name, s))
            return documents + i;
    return NULL;
}
static const char *persist(const char *s, const char *text, unsigned len) {
    Doc d = {.size = len};
    memcpy(d.name, s, strlen(s));
    memcpy(d.data, text, len);
    if (invoke(SYS_SAVE, (long)&d, 0, 0))
        return "Save failed. Check name or disk space";
    refresh();
    return NULL;
}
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
            if (!lookup(name))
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
    const char *error = persist(name, body, strlen(body));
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
static void doc_click(int x, int y) {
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

void render(Messages *batch) {
    static int ready;
    refresh();
    if (!ready) {
        editor_init();
        ready = 1;
    }
    for (int i = 0; i < batch->count; i++) {
        Action a = batch->queue[i];
        if (a.key == -1)
            open_note(a.x);
        else if (a.key)
            edit_key(a.key);
        else
            doc_click(a.x, a.y);
    }
    box(0, 0, W, H, PAPER);
    draw_editor(0, 0);
}
