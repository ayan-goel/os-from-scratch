#include "files.h"
#include "abi.h"
#include "board.h"
#include "io.h"
#include "server.h"
#include "store.h"
#define NFDS 16
enum { INPUT, OUTPUT, REGULAR, DIRECTORY, READER, WRITER };
typedef struct {
    unsigned start, used, readers, writers;
    char data[512];
} Pipe;
static Pipe pipes[32];
typedef struct {
    int refs, kind, flags, id;
    long pos;
    Pipe *pipe;
    const inode_t *node;
} Handle;
static Handle handles[NPROC * NFDS];
static Handle *tables[NPROC][NFDS];
static int cwd[NPROC];
int file_busy(int id) {
    for (unsigned i = 0; i < NPROC * NFDS; i++)
        if (handles[i].refs && handles[i].id == id)
            return 1;
    for (int j = 0; j < NPROC; j++)
        if (cwd[j] == id)
            return 1;
    return 0;
}
static Handle **table(proc_t *p) {
    return tables[p - proc_table];
}

int user_string(proc_t *p, uint64_t addr, char *dst, unsigned limit) {
    for (unsigned i = 0; i < limit; i++) {
        char *s = user_range(p, addr + i, 1, 0);
        if (!s)
            return 0;
        if (!(dst[i] = *s))
            return 1;
    }
    return 0;
}
static int attach(proc_t *p, Handle value) {
    for (int fd = 0; fd < NFDS; fd++)
        if (!table(p)[fd]) {
            for (unsigned i = 0; i < sizeof handles / sizeof(Handle); i++)
                if (!handles[i].refs) {
                    handles[i] = value;
                    handles[i].refs = 1;
                    table(p)[fd] = &handles[i];
                    return fd;
                }
        }
    return -1;
}
static void drop(Handle **entry) {
    if (*entry) {
        Handle *h = *entry;
        if (!--h->refs && h->pipe) {
            if (h->kind == WRITER)
                h->pipe->writers--;
            else
                h->pipe->readers--;
        }
        *entry = NULL;
    }
}
void files_init(proc_t *p) {
    attach(p, (Handle){.kind = INPUT});
    attach(p, (Handle){.kind = OUTPUT});
    attach(p, (Handle){.kind = OUTPUT});
}
void files_exit(proc_t *p) {
    cwd[p - proc_table] = 0;
    for (int i = 0; i < NFDS; i++)
        drop(table(p) + i);
}
void files_fork(proc_t *parent, proc_t *child) {
    cwd[child - proc_table] = cwd[parent - proc_table];
    // Inherited descriptors share offsets. An independent open gets a new handle.
    for (int i = 0; i < NFDS; i++) {
        Handle *h = table(parent)[i];
        if (h)
            h->refs++;
        table(child)[i] = h;
    }
}
static int path_call(proc_t *p, uint64_t *x) {
    char name[PATH_LIMIT], other[PATH_LIMIT];
    int *dir = cwd + (p - proc_table);
    if (x[8] == SYS_GETCWD) {
        char *out = user_range(p, x[0], PATH_LIMIT, 1);
        return out ? current_path(*dir, out) : -1;
    }
    if (!user_string(p, x[0], name, sizeof name))
        return -1;
    int id = resolve(*dir, name);
    switch (x[8]) {
    case SYS_MKDIR:
        return create_node(*dir, name, MODE_DIR | (x[1] & 0777)) < 0 ? -1 : 0;
    case SYS_UNLINK:
        return remove_node(id);
    case SYS_RENAME:
        return user_string(p, x[1], other, sizeof other) ? move_node(*dir, name, other) : -1;
    case SYS_CHMOD:
        return change_mode(id, x[1]);
    case SYS_CHDIR:
        if (!allowed(id, MODE_DIR | 0100))
            return -1;
        *dir = id;
        return 0;
    case SYS_STAT:
        return describe(id, user_range(p, x[1], sizeof(FileInfo), 1));
    }
    int flags = x[1];
    if (id < 0 && (flags & O_CREAT))
        id = create_node(*dir, name, MODE_FILE | 0644);
    if (id < 0)
        return -1;
    if (allowed(id, MODE_DIR)) {
        if (!allowed(id, 0400) || (flags & 3))
            return -1;
        return attach(p, (Handle){.kind = DIRECTORY, .id = id});
    }
    if ((flags & O_DIRECTORY) || ((flags & 3) != O_WRONLY && !allowed(id, 0400)) ||
        ((flags & 3) && !allowed(id, 0200)))
        return -1;
    if ((flags & O_TRUNC) && (!(flags & 3) || write_node(id, "", 0)))
        return -1;
    return attach(
        p, (Handle){.kind = REGULAR, .flags = flags, .node = documents + id - 1, .id = id});
}
static long new_pipe(proc_t *p, uint64_t addr) {
    int *pair = user_range(p, addr, 2 * sizeof(int), 1);
    if (!pair)
        return -1;
    for (unsigned i = 0; i < 32; i++) {
        Pipe *q = pipes + i;
        if (q->readers || q->writers)
            continue;
        *q = (Pipe){.readers = 1, .writers = 1};
        int r = attach(p, (Handle){.kind = READER, .pipe = q});
        if (r < 0) {
            *q = (Pipe){0};
            return -1;
        }
        int w = attach(p, (Handle){.kind = WRITER, .pipe = q});
        if (w < 0) {
            drop(table(p) + r);
            q->writers = 0;
            return -1;
        }
        memcpy(pair, &r, sizeof r);
        memcpy((char *)pair + sizeof r, &w, sizeof w);
        return 0;
    }
    return -1;
}
static long transfer(Handle *h, int op, char *buf, uint64_t len) {
    Pipe *q = h->pipe;
    unsigned cap = sizeof q->data;
    if (op == SYS_READ && h->kind == READER) {
        if (!q->used)
            return q->writers ? RETRY_IO : 0;
        if (len > q->used)
            len = q->used;
        for (unsigned i = 0; i < len; i++)
            buf[i] = q->data[q->start++ % cap];
        q->used -= len;
    } else if (op == SYS_WRITE && h->kind == WRITER) {
        if (!q->readers)
            return -1;
        if (q->used == cap)
            return RETRY_IO;
        if (len > cap - q->used)
            len = cap - q->used;
        for (unsigned i = 0; i < len; i++)
            q->data[(q->start + q->used++) % cap] = buf[i];
    } else
        return -1;
    return len;
}
long file_call(proc_t *p, uint64_t *x) {
    if (x[8] == SYS_PIPE)
        return new_pipe(p, x[0]);
    if (x[8] == SYS_OPEN || x[8] == SYS_STAT || x[8] == SYS_MKDIR || x[8] == SYS_UNLINK ||
        x[8] == SYS_RENAME || x[8] == SYS_CHMOD || x[8] == SYS_CHDIR || x[8] == SYS_GETCWD)
        return path_call(p, x);
    if (x[0] >= NFDS)
        return -1;
    Handle **entry = &table(p)[x[0]], *h = *entry;
    if (!h)
        return -1;
    if (x[8] == SYS_DUP2) {
        if (x[1] >= NFDS)
            return -1;
        Handle **dst = table(p) + x[1];
        if (dst != entry) {
            drop(dst);
            *dst = h;
            h->refs++;
        }
        return x[1];
    }
    if (x[8] == SYS_CLOSE) {
        drop(entry);
        return 0;
    }
    if (x[8] == SYS_READDIR && h->kind == DIRECTORY) {
        FileInfo *out = user_range(p, x[1], sizeof *out, 1);
        if (!out)
            return -1;
        int id = list_entry(h->id, h->pos, out);
        if (id > 0)
            h->pos = id;
        return id > 0 ? 1 : id;
    }
    const inode_t *f = h->node;
    if (x[8] == SYS_SEEK && h->kind == REGULAR) {
        long base = x[2] == 0 ? 0 : x[2] == 1 ? h->pos : (long)f->size;
        long pos;
        if (x[2] > 2 || __builtin_add_overflow(base, (long)x[1], &pos) || pos < 0 ||
            pos > 0x7fffffff)
            return -1;
        return h->pos = pos;
    }
    if (x[8] != SYS_READ && x[8] != SYS_WRITE)
        return -1;
    unsigned long len = x[2];
    if (!len)
        return 0;
    char *buf = user_range(p, x[1], len, x[8] == SYS_READ);
    if (!buf)
        return -1;
    if (h->pipe)
        return transfer(h, x[8], buf, len);
    if (x[8] == SYS_WRITE && h->kind == OUTPUT) {
        for (unsigned long i = 0; i < len; i++)
            out_putc(buf[i]);
        return len;
    }
    if (h->kind != REGULAR)
        return -1;
    if (x[8] == SYS_READ) {
        if ((h->flags & 3) == O_WRONLY)
            return -1;
        if ((uint64_t)h->pos >= f->size)
            return 0;
        if (len > f->size - h->pos)
            len = f->size - h->pos;
        memcpy(buf, f->data + h->pos, len);
        h->pos += len;
        return len;
    }
    if (!(h->flags & 3) || f->size > CAPACITY)
        return -1;
    long pos = h->flags & O_APPEND ? (long)f->size : h->pos;
    if (pos > CAPACITY || len > CAPACITY - (uint64_t)pos)
        return -1;
    char updated[CAPACITY] = {0};
    memcpy(updated, f->data, f->size);
    memcpy(updated + pos, buf, len);
    if (write_node(h->id, updated, f->size > pos + len ? f->size : pos + len))
        return -1;
    h->pos = pos + len;
    return len;
}
