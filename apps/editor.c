#include "client.h"
#include "store.h"
#include <string.h>
#include <unistd.h>
enum { COLS = 57, ROWS = 12 };
static char name[PATH_LIMIT] = "notes.txt", body[MAX_TEXT + 1];
static unsigned pos, top;
static int naming, modified;
static unsigned source;
static char original[PATH_LIMIT];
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
static void open_note(const char *path, int create) {
    if (modified) {
        message = "Save first or Ctrl+D to discard";
        return;
    }
    FileInfo st;
    if (!create && !stat(path, &st)) {
        if (st.size > MAX_TEXT) {
            message = "File exceeds editor limit";
            return;
        }
        int f = open(path, O_RDONLY);
        if (f < 0) {
            message = "Cannot open file";
            return;
        }
        char tmp[MAX_TEXT + 1] = {0};
        long n = read(f, tmp, st.size);
        close(f);
        if (n != (long)st.size || strlen(tmp) != st.size) {
            message = "Not a text file";
            return;
        }
        memcpy(body, tmp, n + 1);
        source = st.ino;
        revision = st.version;
    } else {
        body[0] = 0;
        source = revision = 0;
    }
    strcpy(name, path);
    strcpy(original, path);
    pos = strlen(body);
    top = 0;
    naming = create;
    message = "Tab switches fields     Ctrl+S saves";
}
static void save_note(void) {
    Doc d = {.size = strlen(body), .version = revision, .ino = source};
    strcpy(d.name, name);
    memcpy(d.data, body, d.size);
    if (invoke(SYS_SAVE, (long)&d, 0, 0)) {
        message = "Save failed. Check name or disk space.";
        return;
    }
    FileInfo st;
    if (!stat(name, &st)) {
        source = st.ino;
        revision = st.version;
    }
    strcpy(original, name);
    modified = 0;
    message = "Saved to disk";
}
void draw_editor(int x, int y) {
    rounded(x + 14, y + 12, 290, 30, 3, naming ? ACCENT : LINE);
    rounded(x + 15, y + 13, 288, 28, 2, WHITE);
    const char *tail = name;
    while (strlen(tail) > 32)
        tail++;
    text(x + 24, y + 18, tail, INK, MONO);
    if (naming)
        box(x + 25 + width(tail, MONO), y + 19, 2, 16, ACCENT);
    button(x + 314, y + 13, 78, "New", 0);
    button(x + 401, y + 13, 93, "Save", 1);
    rounded(x + 14, y + 54, 480, 255, 3, naming ? LINE : ACCENT);
    rounded(x + 15, y + 55, 478, 253, 2, WHITE);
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
        if (!naming && (int)row == r)
            box(x + 16, cy - 1, 476, 20, PAPER);
        text(x + 24, cy, line, INK, MONO);
        if (!naming && (int)row == r)
            box(x + 24 + (pos - starts[r]) * 8, cy + 2, 2, 16, ACCENT);
    }
    box(x, y + 316, 510, 35, FIELD);
    text(x + 16, y + 322, message, MUTED, UI);
    char buf[21];
    const char *n = decimal(buf, strlen(body));
    text(x + 445 - width(n, MONO), y + 322, n, INK, MONO);
    text(x + 450, y + 322, "bytes", MUTED, UI);
    if (modified) {
        box(x + 292, y + 25, 5, 5, ACCENT);
        text(x + 332, y + 322, "Edited", ACCENT, BOLD);
    }
}
static void doc_click(int x, int y) {
    if (y >= 12 && y <= 42) {
        if (x >= 401)
            save_note();
        else if (x >= 314)
            open_note("", 1);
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
        open_note(original, 0);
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
        else if (c >= 33 && c <= 126 && n < PATH_LIMIT - 1) {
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

    if (!ready) {
        open_note("notes.txt", 0);
        ready = 1;
    }
    for (int i = 0; i < batch->count; i++) {
        Action a = batch->queue[i];
        if (a.key == -2) {
            if (!modified)
                invoke(SYS_EXIT, 0, 0, 0);
            continue;
        }
        if (a.key == -1)
            open_note(batch->path, a.x);
        else if (a.key)
            edit_key(a.key);
        else
            doc_click(a.x, a.y);
    }
    box(0, 0, W, H, PAPER);
    draw_editor(0, 0);
}
