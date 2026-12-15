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
    if (!*s)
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
    return r->magic == MAGIC && r->seq && r->size <= MAX_TEXT && valid_name(r->name) &&
           checksum(r) == r->check;
}
static void publish(int i) {
    Record *r = &live[i];
    documents[i] = (inode_t){r->name, r->text, r->size, FT_TEXT};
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
        if (fs_lookup(r->name)) {
            failure = "Duplicate filename";
            return 0;
        }
        publish(i);
    }
    failure = NULL;
    return 1;
}
void mount_disk(void) {
    for (uintptr_t p = 0xa000000; p < 0xa004000; p += 512)
        if (REG(p) == 0x74726976 && REG(p + 8) == 2 && REG(p + 0x100) != 8192) {
            if (mount_at(p))
                uart_puts("Disk mounted\n");
            else {
                uart_puts(failure);
                uart_putc('\n');
            }
            return;
        }
}

const char *save(const char *name, const char *text, unsigned length) {
    if (failure)
        return failure;
    if (!valid_name(name))
        return "Use 1-31 letters, digits, dots, - or _";
    if (length > MAX_TEXT)
        return "Document too large";
    for (unsigned i = 0; i < NRAMFS; i++)
        if (same(name, ramfs[i].name))
            return "Read-only system file";
    int slot = -1;
    for (int i = 0; i < INODES; i++) {
        if (!documents[i].name) {
            if (slot < 0)
                slot = i;
        } else if (same(documents[i].name, name)) {
            slot = i;
            break;
        }
    }
    if (slot < 0)
        return "Disk full";
    uint32_t seq = live[slot].seq + 1;
    if (!seq)
        return "Revision limit reached";
    staging = (Record){.magic = MAGIC,
                       .seq = seq,
                       .size = length,
                       .mode = MODE_FILE | 0644,
                       .mtime = REG(0x09010000)};
    for (int i = 0; name[i]; i++)
        staging.name[i] = name[i];
    memcpy(staging.text, text, length);
    staging.check = checksum(&staging);
    if (!request(1, slot * 64 + 32 * (seq & 1), &staging) || !request(4, 0, NULL)) {
        failure = "Write failed. Restart to retry";
        return failure;
    }
    live[slot] = staging;
    publish(slot);
    return NULL;
}
uint32_t version_of(int slot) {
    return slot < 0 ? 0 : live[slot].seq;
}
