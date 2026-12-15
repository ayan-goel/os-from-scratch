#include "client.h"
#include <string.h>
#include <unistd.h>
static FileInfo entries[64];
static int count, first, selected = -1;
static char path[PATH_LIMIT] = "/", input[32];
static const char *status = "Click a name to open. Icons select.";
static enum { BROWSE, FOLDER, RENAME, REMOVE } mode;
static void refresh(void) {
    // A terminal command can remove a row while a confirmation is open.
    // Do not let the next inode in the list inherit that selection.
    unsigned prior = selected >= 0 ? entries[selected].ino : 0;
    unsigned version = selected >= 0 ? entries[selected].version : 0;
    count = 0;
    int fd = open(".", O_DIRECTORY);
    if (fd < 0) {
        selected = -1;
        mode = BROWSE;
        status = "Cannot read folder";
        return;
    }
    while (count < 64 && readdir(fd, entries + count) > 0)
        count++;
    close(fd);
    if (selected >= 0 && (selected >= count || entries[selected].ino != prior ||
                          entries[selected].version != version)) {
        selected = -1;
        mode = BROWSE;
        status = "Folder changed. Select an item again.";
    }
    if (first >= count)
        first = 0;
    getcwd(path);
}
static void open_entry(int n) {
    if (n >= 0 && (entries[n].mode & MODE_DIR)) {
        if (chdir(entries[n].name)) {
            status = "Access denied";
            return;
        }
        selected = -1;
        first = 0;
        refresh();
        return;
    }
    char full[PATH_LIMIT];
    const char *s = n < 0 ? "" : entries[n].name;
    if (strlen(path) + strlen(s) + 2 > sizeof full) {
        status = "Path too long";
        return;
    }
    strcpy(full, path);
    if (full[1])
        strcpy(full + strlen(full), "/");
    strcpy(full + strlen(full), s);
    invoke(SYS_SHOW, (long)full, n < 0, 0);
}
static void action(Action a) {
    int c = a.key;
    if (mode != BROWSE) {
        int n = strlen(input);
        if (c == 27) {
            mode = BROWSE;
            status = "Cancelled";
            return;
        }
        if (c == 10) {
            int rc = mode == FOLDER   ? mkdir(input, 0755)
                     : selected < 0   ? -1
                     : mode == RENAME ? rename(entries[selected].name, input)
                                      : unlink(entries[selected].name);
            status = rc ? "Failed. Check permissions or contents." : "Done";
            selected = -1;
            mode = BROWSE;
            refresh();
        } else if (c == 8 && n)
            input[n - 1] = 0;
        else if (c >= 33 && c < 127 && n < 31) {
            input[n] = c;
            input[n + 1] = 0;
        }
        return;
    }
    if (c == UP || c == DOWN) {
        if (count) {
            if (selected < 0)
                selected = c == UP ? count - 1 : 0;
            else
                selected = (selected + (c == UP ? count - 1 : 1)) % count;
            if (selected < first || selected >= first + 7)
                first = selected / 7 * 7;
        }
    } else if (c == 10 && selected >= 0)
        open_entry(selected);
    else if (c == 8 || (!c && a.y < 45 && a.x < 60)) {
        chdir("..");
        selected = -1;
        first = 0;
        refresh();
    } else if (!c && a.y < 45 && a.x >= 241)
        open_entry(-1);
    else if (!c && a.y >= 54 && a.y < 264) {
        int i = first + (a.y - 54) / 30;
        if (i < count) {
            selected = i;
            if (a.x >= 40)
                open_entry(i);
        }
    } else if (!c && a.y >= 270 && a.y < 300) {
        input[0] = 0;
        if (a.x < 120)
            mode = FOLDER;
        else if (selected < 0)
            status = "Select an icon or use the arrow keys";
        else
            mode = a.x < 230 ? RENAME : REMOVE;
    }
}
void render(Messages *m) {
    refresh();
    for (int i = 0; i < m->count; i++)
        action(m->queue[i]);
    box(0, 0, W, H, PAPER);
    button(12, 12, 49, "Up", 0);
    button(241, 12, 101, "New note", 1);
    const char *tail = path;
    while (strlen(tail) > 20)
        tail++;
    text(68, 17, tail, INK, MONO);
    box(12, 51, 332, 1, DIVIDER);
    box(12, 52, 332, 208, WHITE);
    box(12, 260, 332, 1, DIVIDER);
    for (int j = 0; j < 7 && j + first < count; j++) {
        FileInfo *e = entries + first + j;
        int y = 54 + j * 30;
        if (first + j == selected) {
            box(12, y, 332, 26, SELECTED);
            box(12, y, 3, 26, ACCENT);
        }
        if (e->mode & MODE_DIR) {
            box(21, y + 6, 7, 3, INK);
            box(21, y + 8, 16, 12, TITLE_ACTIVE);
            outline(21, y + 8, 16, 12, INK);
        } else {
            outline(23, y + 6, 12, 15, ACCENT);
            box(25, y + 10, 8, 1, ACCENT);
            box(25, y + 13, 8, 1, ACCENT);
            box(25, y + 16, 5, 1, ACCENT);
        }
        text(42, y + 5, e->name, INK, MONO);
        char buf[21];
        const char *size = e->mode & MODE_DIR ? "/" : decimal(buf, e->size);
        text(335 - width(size, MONO), y + 5, size, MUTED, MONO);
    }
    if (!count)
        text((356 - width("This folder is empty", BOLD)) / 2, 146, "This folder is empty",
             MUTED, BOLD);
    button(13, 270, 102, "New folder", 0);
    button(125, 270, 98, "Rename", 0);
    button(233, 270, 108, "Delete", 0);
    box(0, 300, 356, 33, FIELD);
    if (mode == BROWSE)
        text(12, 307, status, MUTED, UI);
    else if (mode == REMOVE)
        text(12, 307, "Enter to delete. Esc cancels.", INK, UI);
    else {
        text(12, 307, mode == FOLDER ? "Folder" : "Name", INK, BOLD);
        text(76, 307, input, ACCENT, MONO);
        box(77 + 8 * strlen(input), 309, 2, 15, ACCENT);
    }
}
