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
const char *disk_error(void) {
    return list.error[0] ? list.error : NULL;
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

void render(Messages *batch) {
    refresh();
    for (int i = 0; i < batch->count; i++) {
        Action a = batch->queue[i];
        if (a.key)
            continue;
        if (a.x >= 230 && a.x < 340 && a.y >= 12 && a.y < 40)
            invoke(SYS_SHOW, -1, 0, 0);
        if (a.y >= 54 && a.y < 294 && documents[(a.y - 54) / 30].name)
            invoke(SYS_SHOW, (a.y - 54) / 30, 0, 0);
    }
    box(0, 0, W, H, PAPER);
    draw_files(0, 0);
}
