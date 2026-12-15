#include "program.h"
#include "proc.h"
#include "store.h"
#include "virtio.h"
typedef struct {
    uint8_t ident[16];
    uint16_t type, machine;
    uint32_t version;
    uint64_t entry, phoff, shoff;
    uint32_t flags;
    uint16_t ehsize, phsize, count, shsize, shcount, index;
} Header;
typedef struct {
    uint32_t type, flags;
    uint64_t off, va, pa, size, mem, align;
} Segment;
static const Segment *segments(const Header *h) {
    return (const Segment *)((const char *)h + h->phoff);
}
int plan_elf(const void *file, uint64_t size, Layout *l) {
    const Header *h = file;
    if (size < sizeof *h || h->ident[0] != 127 || h->ident[1] != 'E' || h->ident[2] != 'L' ||
        h->ident[3] != 'F' || h->ident[4] != 2 || h->ident[5] != 1 || h->type != 2 ||
        h->machine != 183 || h->version != 1 || h->phsize != sizeof(Segment) ||
        h->phoff > size || h->phoff % 8 || h->count > (size - h->phoff) / sizeof(Segment))
        return 0;
    *l = (Layout){.entry = h->entry};
    int executable = 0;
    for (int i = 0; i < h->count; i++) {
        const Segment *s = segments(h) + i;
        if (s->type != 1)
            continue;
        // Validate the entire replacement before discarding the old process.
        // A page may belong to only one segment and never be both writable and executable.
        uint64_t off = s->va - USER_TEXT_BASE;
        if (off >= USER_SIZE / 2 || s->mem > USER_SIZE / 2 - off || s->size > s->mem ||
            s->off > size || s->size > size - s->off || off % PAGE != s->off % PAGE ||
            (s->flags != R_X && s->flags != RW_))
            return 0;
        if (s->flags == R_X && h->entry - s->va < s->size && !(h->entry & 3))
            executable = 1;
        for (unsigned j = off / PAGE; j < (off + s->mem + PAGE - 1) / PAGE; j++) {
            if (l->perm[j])
                return 0;
            l->perm[j] = s->flags;
            if (l->end < (j + 1) * PAGE)
                l->end = (j + 1) * PAGE;
        }
    }
    for (int j = STACK_PAGE; j < 512; j++)
        l->perm[j] = RW_;
    return executable;
}
void copy_elf(const void *file, uint8_t *memory) {
    const Header *h = file;
    for (int i = 0; i < h->count; i++) {
        const Segment *s = segments(h) + i;
        if (s->type == 1)
            memcpy(memory + (s->va - USER_TEXT_BASE), (const char *)file + s->off, s->size);
    }
}

static Queue q;
static unsigned char disk[4 << 20] __attribute__((aligned(4096)));
typedef struct {
    char name[16];
    uint32_t offset, length;
} File;
typedef struct {
    char magic[8];
    uint32_t count, pad;
    File files[64];
} Directory;
inode_t ramfs[65];
uint64_t NRAMFS;
static int fetch(uint64_t offset) {
    static uint64_t header[2];
    static volatile uint8_t status;
    header[1] = offset / 512;
    status = 255;
    q.desc[0] = (Desc){(uintptr_t)header, 16, 1, 1};
    q.desc[1] = (Desc){(uintptr_t)(disk + offset), 65536, 3, 2};
    q.desc[2] = (Desc){(uintptr_t)&status, 1, 2, 0};
    submit(&q, 0);
    uint64_t until = millis() + 2000;
    while (completed(&q) < 0)
        if (millis() > until)
            return 0;
    return status == 0;
}
void fs_init(void) {
    static const uint8_t info[] = "Summit ARM64. Programs run at EL0. Try run hello.\n";
    ramfs[NRAMFS++] = (inode_t){"README", info, sizeof(info) - 1, FT_TEXT};
    for (uintptr_t p = 0xa000000; p < 0xa004000; p += 512) {
        if (REG(p) != 0x74726976 || REG(p + 8) != 2 || REG(p + 0x100) != sizeof disk / 512)
            continue;
        if (!queue_open(&q, p, 32))
            break;
        for (unsigned off = 0; off < sizeof disk; off += 65536)
            if (!fetch(off))
                return;
        Directory *d = (void *)disk;
        if (d->count > 64)
            return;
        for (int k = 0; k < 8; k++)
            if (d->magic[k] != "SUMELF01"[k])
                return;
        uint32_t end = 4096;
        for (unsigned i = 0; i < d->count; i++) {
            File *f = &d->files[i];
            if (!f->name[0] || f->name[15] || f->offset < end || f->offset % 512 ||
                f->offset >= sizeof disk || f->length > sizeof disk - f->offset ||
                fs_lookup(f->name))
                return;
            end = f->offset + f->length;
            Layout l;
            if (!plan_elf(disk + f->offset, f->length, &l)) {
                uart_puts("Rejected ELF ");
                uart_puts(f->name);
                uart_putc('\n');
                continue;
            }
            ramfs[NRAMFS++] = (inode_t){f->name, disk + f->offset, f->length, FT_BINARY};
        }
        uart_puts("System disk loaded\n");
        return;
    }
}
const inode_t *fs_lookup(const char *name) {
    for (unsigned i = 0; i < NRAMFS; i++)
        if (same(name, ramfs[i].name))
            return ramfs + i;
    for (int i = 0; i < SLOTS; i++)
        if (documents[i].name && same(name, documents[i].name))
            return documents + i;
    return NULL;
}
