#include "store.h"
#include "abi.h"
#include "virtio.h"

// Each slot owns two 32-sector records. Write the older one and flush
// before publishing its inode. A torn update leaves the previous copy intact.
typedef struct {
    uint32_t magic, seq, size, parent, mode, mtime;
    char name[32];
    uint32_t reserved;
    uint8_t text[16320];
    uint32_t check;
} Record;
_Static_assert(sizeof(Record) == 16384, "disk layout changed");
#define MAGIC 0x32544d53
#define FLUSH (1 << 9)
static Queue disk;
static Record live[INODES], staging;
inode_t documents[INODES];
static const char *failure = "No writable disk";
const char *disk_error(void) {
    return failure;
}

static int request(unsigned type, uint64_t sector, Record *record) {
    // Static buffers remain valid for the device even after a timeout. The
    // caller disables further requests on failure to avoid reusing live DMA.
    static struct {
        uint32_t op, reserved;
        uint64_t sector;
    } header;
    static volatile uint8_t status;
    header.op = type;
    header.sector = sector;
    status = 255;
    disk.desc[0] = (Desc){(uintptr_t)&header, sizeof header, 1, record ? 1 : 2};
    disk.desc[1] = (Desc){(uintptr_t)record, sizeof(Record), type ? 1 : 3, 2};
    disk.desc[2] = (Desc){(uintptr_t)&status, 1, 2, 0};
    submit(&disk, 0);
    uint64_t until = millis() + 2000;
    while (completed(&disk) < 0)
        if (millis() >= until)
            return 0;
    return status == 0;
}
static int valid_name(const char *s) {
    if (!*s || same(s, ".") || same(s, ".."))
        return 0;
    for (unsigned i = 0; i < 32; i++) {
        char c = s[i];
        if (!c)
            return 1;
        if (!(c >= 'a' && c <= 'z') && !(c >= 'A' && c <= 'Z') && !(c >= '0' && c <= '9') &&
            c != '_' && c != '-' && c != '.')
            return 0;
    }
    return 0;
}
static uint32_t checksum(const Record *r) {
    // FNV-1a detects accidental corruption. It does not authenticate media.
    uint32_t hash = 2166136261u;
    const uint8_t *p = (const uint8_t *)r;
    for (unsigned i = 0; i < sizeof(*r) - 4; i++)
        hash = (hash ^ p[i]) * 16777619u;
    return hash;
}
static int blank(const Record *r) {
    const uint8_t *p = (const uint8_t *)r;
    for (unsigned i = 0; i < sizeof *r; i++)
        if (p[i])
            return 0;
    return 1;
}
static int valid(const Record *r) {
    return r->magic == MAGIC && r->seq && r->size <= CAPACITY && r->parent <= INODES &&
           (!r->mode || ((r->mode >> 12 == 4 || r->mode >> 12 == 8) && valid_name(r->name))) &&
           checksum(r) == r->check;
}
static void publish(int i) {
    Record *r = &live[i];
    documents[i] = r->mode ? (inode_t){r->name, r->text, r->size, FT_TEXT} : (inode_t){0};
}
static int mount_at(uintptr_t port) {
    REG(port + 0x14) = 0;
    uint32_t offered = REG(port + 0x10);
    // Require a dedicated 2 MiB image and explicit flush support. Never
    // initialize an unrelated drive or acknowledge a volatile write as saved.
    if ((offered & (FLUSH | 32)) != FLUSH || REG(port + 0x100) != INODES * 64 ||
        REG(port + 0x104) || !queue_open(&disk, port, FLUSH))
        return 0;
    failure = "Disk read failed";
    for (int i = 0; i < INODES; i++) {
        Record *r = &live[i];
        if (!request(0, i * 64, r) || !request(0, i * 64 + 32, &staging))
            return 0;
        if (blank(r) && blank(&staging))
            continue;
        int a = valid(r) && !(r->seq & 1);
        int b = valid(&staging) && (staging.seq & 1);
        if (!a && !b) {
            failure = "Invalid disk record";
            return 0;
        }
        if (b && (!a || staging.seq > r->seq))
            *r = staging;
        publish(i);
    }
    // A valid checksum alone cannot rule out directory loops or duplicate entries.
    failure = "Invalid directory tree";
    for (int i = 0; i < INODES; i++)
        if (live[i].mode) {
            Record *r = &live[i];
            for (int j = 0; j < i; j++)
                if (live[j].mode && live[j].parent == r->parent && same(r->name, live[j].name))
                    return 0;
            int depth = 0;
            for (unsigned id = r->parent; id; id = live[id - 1].parent)
                if (++depth > INODES || !(live[id - 1].mode & MODE_DIR))
                    return 0;
        }
    failure = NULL;
    return 1;
}
void mount_disk(void) {
    for (uintptr_t p = 0xa000000; p < 0xa004000; p += 512)
        if (REG(p) == 0x74726976 && REG(p + 8) == 2 && REG(p + 0x100) == 4096) {
            if (mount_at(p))
                uart_puts("Disk mounted\n");
            else {
                uart_puts(failure);
                uart_putc('\n');
            }
            return;
        }
}

// IDs are stable across renames. Zero denotes the implicit root.
static int exists(int id) {
    return id >= 0 && id <= INODES && (!id || live[id - 1].mode);
}
int allowed(int id, unsigned flags) {
    return exists(id) && (!id || (live[id - 1].mode & flags) == flags);
}
static int find(int parent, const char *name) {
    for (int i = 0; i < INODES; i++)
        if (live[i].mode && live[i].parent == (unsigned)parent && same(name, live[i].name))
            return i + 1;
    return -1;
}
static int walk(int cwd, const char *path, char *leaf) {
    if (!path[0] || strlen(path) >= PATH_LIMIT)
        return -1;
    int id = *path == '/' ? 0 : cwd;
    while (*path) {
        if (!allowed(id, MODE_DIR | 0100))
            return -1;
        if (*path == '/') {
            path++;
            continue;
        }
        char part[32] = {0};
        int n = 0;
        while (*path && *path != '/') {
            if (n >= 31)
                return -1;
            part[n++] = *path++;
        }
        if (leaf && !*path) {
            if (!valid_name(part) || !allowed(id, 0200))
                return -1;
            if (!id)
                for (unsigned i = 0; i < NRAMFS; i++)
                    if (same(part, ramfs[i].name))
                        return -1;
            memcpy(leaf, part, 32);
            return id;
        }
        if (same(part, "."))
            continue;
        if (same(part, ".."))
            id = id ? (int)live[id - 1].parent : 0;
        else
            id = find(id, part);
        if (id < 0)
            return -1;
    }
    return leaf ? -1 : id;
}
int resolve(int cwd, const char *path) {
    return walk(cwd, path, NULL);
}
int current_path(int id, char *out) {
    if (!exists(id))
        return -1;
    char buf[PATH_LIMIT];
    unsigned pos = PATH_LIMIT - 1;
    buf[pos] = 0;
    if (!id)
        buf[--pos] = '/';
    for (; id; id = live[id - 1].parent) {
        Record *r = live + id - 1;
        unsigned len = strlen(r->name);
        if (pos <= len)
            return -1;
        pos -= len;
        memcpy(buf + pos, r->name, len);
        buf[--pos] = '/';
    }
    memcpy(out, buf + pos, PATH_LIMIT - pos);
    return 0;
}
int describe(int id, FileInfo *out) {
    if (!out || !exists(id))
        return -1;
    *out = (FileInfo){.ino = id, .mode = MODE_DIR | 0755};
    if (!id) {
        out->name[0] = '/';
        return 0;
    }
    Record *r = &live[id - 1];
    out->version = r->seq;
    out->size = r->size;
    out->mode = r->mode;
    out->mtime = r->mtime;
    memcpy(out->name, r->name, 32);
    return 0;
}
int list_entry(int dir, int index, FileInfo *out) {
    if (!out || !allowed(dir, MODE_DIR | 0400))
        return -1;
    for (int i = index; i < INODES; i++)
        if (live[i].mode && live[i].parent == (unsigned)dir) {
            describe(i + 1, out);
            return i + 1;
        }
    return 0;
}
static int commit(int id) {
    if (failure || id < 1 || id > INODES)
        return -1;
    int slot = id - 1;
    staging.magic = MAGIC;
    staging.seq = live[slot].seq + 1;
    if (!staging.seq)
        return -1;
    staging.mtime = REG(0x09010000);
    staging.check = checksum(&staging);
    if (!request(1, slot * 64 + 32 * (staging.seq & 1), &staging) || !request(4, 0, NULL)) {
        failure = "Write failed. Restart to retry";
        return -1;
    }
    live[slot] = staging;
    publish(slot);
    return 0;
}
static int new_entry(int cwd, const char *path, unsigned mode) {
    char name[32];
    int parent = walk(cwd, path, name);
    if (parent < 0 || find(parent, name) >= 0)
        return -1;
    for (int i = 0; i < INODES; i++)
        if (!live[i].mode) {
            staging = (Record){.parent = parent, .mode = mode};
            memcpy(staging.name, name, 32);
            return i + 1;
        }
    return -1;
}
int create_node(int cwd, const char *path, unsigned mode) {
    int id = new_entry(cwd, path, mode);
    if (id < 0 || commit(id))
        return -1;
    return id;
}
int change_mode(int id, unsigned mode) {
    if (!exists(id) || !id)
        return -1;
    staging = live[id - 1];
    staging.mode = (staging.mode & ~0777u) | (mode & 0777);
    return commit(id);
}
int move_node(int cwd, const char *from, const char *to) {
    char name[32];
    int id = resolve(cwd, from), parent = walk(cwd, to, name);
    if (id <= 0 || parent < 0 || find(parent, name) >= 0 || !allowed(live[id - 1].parent, 0300))
        return -1;
    // Reject a move below the source directory before committing the new parent.
    for (int ancestor = parent; ancestor; ancestor = live[ancestor - 1].parent)
        if (ancestor == id)
            return -1;
    staging = live[id - 1];
    staging.parent = parent;
    memcpy(staging.name, name, 32);
    return commit(id);
}
int remove_node(int id) {
    if (id <= 0 || !exists(id) || !allowed(live[id - 1].parent, 0300) || file_busy(id))
        return -1;
    for (int i = 0; i < INODES; i++)
        if (live[i].mode && live[i].parent == (unsigned)id)
            return -1;
    // A checksummed tombstone wins over the previous bank on reboot.
    staging = (Record){0};
    return commit(id);
}
static int replace(int id, const void *text, unsigned length) {
    if (length > CAPACITY)
        return -1;
    staging.size = length;
    memset(staging.text, 0, sizeof staging.text);
    memcpy(staging.text, text, length);
    return commit(id);
}
int write_node(int id, const void *buf, unsigned size) {
    if (id <= 0 || !allowed(id, MODE_FILE | 0200))
        return -1;
    staging = live[id - 1];
    return replace(id, buf, size);
}
const char *save(const char *name, const char *text, unsigned length) {
    if (failure)
        return failure;
    if (length > CAPACITY)
        return "Document too large";
    for (unsigned i = 0; i < NRAMFS; i++)
        if (same(name, ramfs[i].name))
            return "Read-only system file";
    int id = resolve(0, name);
    if (id > 0)
        return write_node(id, text, length) ? "Write denied" : NULL;
    id = new_entry(0, name, MODE_FILE | 0644);
    if (id < 0)
        return "Use 1-31 valid characters per name and a writable directory with space";
    return replace(id, text, length) ? "Write failed" : NULL;
}
uint32_t version_of(int slot) {
    return slot < 0 ? 0 : live[slot].seq;
}
