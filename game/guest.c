#include "abi.h"
#include "doomgeneric.h"
#include "doomkeys.h"
#include "game.h"
#include "w_file.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static GameInfo info;
static Messages keys;
static int cursor;
static int streams[16];
static int console(char c, FILE *f) {
    (void)f;
    // Batch characters to avoid a privilege transition per byte when
    // printing startup diagnostics under the browser emulator.
    static char buf[128];
    static unsigned n;
    buf[n++] = c;
    if (c == '\n' || n == sizeof buf) {
        unsigned size = n;
        n = 0;
        if (invoke(SYS_WRITE, 1, (long)buf, size) != size)
            return -1;
    }
    return 0;
}
static FILE log_stream = FDEV_SETUP_STREAM(console, NULL, NULL, _FDEV_SETUP_WRITE);
FILE *const stdout = &log_stream;
FILE *const stderr = &log_stream;
FILE *const stdin = &log_stream;

void *_sbrk(ptrdiff_t bytes) {
    static uintptr_t next = GAME_HEAP;
    uintptr_t old = next;
    if (bytes < 0 || (uintptr_t)bytes > GAME_HEAP + REGION_SIZE - next) {
        errno = ENOMEM;
        return (void *)-1;
    }
    next += bytes;
    return (void *)old;
}
void *sbrk(intptr_t size) {
    return _sbrk(size);
}
void _exit(int status) {
    invoke(SYS_EXIT, status, 0, 0);
    for (;;) {
    }
}
int open(const char *name, int flags, ...) {
    if (!strcmp(name, info.filename) && !(flags & 3)) {
        for (int i = 3; i < 16; i++)
            if (!streams[i]) {
                streams[i] = 1;
                return i;
            }
    }
    errno = ENOENT;
    return -1;
}
int close(int fd) {
    if (fd >= 3 && fd < 16 && streams[fd]) {
        streams[fd] = 0;
        return 0;
    }
    return -1;
}
off_t lseek(int fd, off_t offset, int origin) {
    if (fd < 3 || fd >= 16 || !streams[fd])
        return -1;
    off_t base = origin == SEEK_END   ? (off_t)info.length
                 : origin == SEEK_CUR ? streams[fd] - 1
                                      : 0;
    if (offset < -base || offset > info.length - base)
        return -1;
    streams[fd] = base + offset + 1;
    return base + offset;
}
ssize_t read(int fd, void *dst, size_t n) {
    if (fd < 3 || fd >= 16 || !streams[fd])
        return -1;
    unsigned pos = streams[fd] - 1;
    if (n > info.length - pos)
        n = info.length - pos;
    memcpy(dst, (const void *)(WAD_BASE + pos), n);
    streams[fd] += n;
    return n;
}
ssize_t write(int fd, const void *data, size_t n) {
    if (fd != 1 && fd != 2)
        return -1;
    for (size_t i = 0; i < n; i++)
        console(((char *)data)[i], stdout);
    return n;
}
int mkdir(const char *path, mode_t mode) {
    (void)path;
    (void)mode;
    errno = EROFS;
    return -1;
}
void DG_Init(void) {
}
void DG_SetWindowTitle(const char *name) {
    printf("Game: %s\n", name);
}
uint32_t DG_GetTicksMs(void) {
    return invoke(SYS_TIME, 0, 0, 0);
}
void DG_SleepMs(uint32_t ms) {
    if (ms)
        invoke(SYS_SLEEP, 1, 0, 0);
}
void DG_DrawFrame(void) {
    static unsigned frames;
    if (invoke(SYS_FRAME, (long)DG_ScreenBuffer, 0, 0) < 0)
        _exit(2);
    if (++frames == 48)
        puts("Game presented 48 frames");
}
int DG_GetKey(int *down, unsigned char *code) {
    static const unsigned char map[128] = {[1] = KEY_ESCAPE,
                                           [2] = '1',
                                           [3] = '2',
                                           [4] = '3',
                                           [5] = '4',
                                           [6] = '5',
                                           [7] = '6',
                                           [8] = '7',
                                           [14] = KEY_BACKSPACE,
                                           [15] = KEY_TAB,
                                           [17] = KEY_UPARROW,
                                           [18] = KEY_USE,
                                           [21] = 'y',
                                           [28] = KEY_ENTER,
                                           [29] = KEY_FIRE,
                                           [30] = KEY_STRAFE_L,
                                           [31] = KEY_DOWNARROW,
                                           [32] = KEY_STRAFE_R,
                                           [42] = KEY_RSHIFT,
                                           [49] = 'n',
                                           [54] = KEY_RSHIFT,
                                           [56] = KEY_RALT,
                                           [57] = KEY_FIRE,
                                           [103] = KEY_UPARROW,
                                           [108] = KEY_DOWNARROW,
                                           [105] = KEY_LEFTARROW,
                                           [106] = KEY_RIGHTARROW};
    static unsigned char held[128];
    static int releasing;
    // A release that happens in another window never reaches this queue.
    // Synthesize the missing key-ups on the explicit focus-loss event.
    if (releasing) {
        for (int i = 0; i < 128; i++)
            if (held[i]) {
                held[i] = 0;
                *down = 0;
                *code = map[i];
                return 1;
            }
        releasing = 0;
    }
    if (cursor == keys.count) {
        cursor = 0;
        keys.count = 0;
        if (invoke(SYS_EVENT, (long)&keys, 1, 0) <= 0)
            return 0;
    }
    while (cursor < keys.count) {
        Action a = keys.queue[cursor++];
        if (a.key == -1) {
            releasing = 1;
            return DG_GetKey(down, code);
        }
        if ((unsigned)a.key >= 128 || !map[a.key])
            continue;
        held[a.key] = a.x;
        *down = a.x;
        *code = map[a.key];
        return 1;
    }
    return 0;
}
extern char __tdata[];
__attribute__((section(".text.boot"))) void _start(void) {
    // The executable has one thread. Picolibc locates TLS at TP + 16.
    __asm__ volatile("msr tpidr_el0,%0" ::"r"((uintptr_t)__tdata - 16) : "memory");
    if (invoke(SYS_GAME, (long)&info, 0, 0) < 0) {
        puts("Game disk unavailable");
        _exit(1);
    }
    char *args[] = {"doom",   "-iwad", info.filename, "-nosound", "-nomusic", "-mb", "16",
                    "-skill", "2",     "-warp",       "1",        "1",        NULL};
    doomgeneric_Create(12, args);
    for (;;)
        doomgeneric_Tick();
}
// The game volume is immutable. Config writes and saved games are unsupported.
int unlink(const char *s) {
    (void)s;
    errno = EROFS;
    return -1;
}
int rename(const char *s, const char *t) {
    (void)s;
    (void)t;
    errno = EROFS;
    return -1;
}

// Picolibc's GCC build expects the outlined halfword atomics and wide
// shifts from libgcc. These are the only runtime helpers it references.
uint16_t __aarch64_swp2_relax(uint16_t next, uint16_t *p) {
    return __atomic_exchange_n(p, next, __ATOMIC_RELAXED);
}
uint16_t __aarch64_cas2_acq_rel(uint16_t old, uint16_t next, uint16_t *p) {
    __atomic_compare_exchange_n(p, &old, next, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE);
    return old;
}
typedef unsigned __int128 Wide;
Wide __lshrti3(Wide x, unsigned n) {
    return x >> n;
}
Wide __ashlti3(Wide x, unsigned n) {
    return x << n;
}

// The read-only WAD already has an EL0 mapping. Give the engine its
// native mapped-file path and avoid seeking a buffered stream per lump.
static wad_file_t *wad_open(char *path);
static void wad_close(wad_file_t *file) {
    free(file);
}
static size_t wad_read(wad_file_t *file, unsigned offset, void *dst, size_t size) {
    if (offset > file->length || size > file->length - offset)
        return 0;
    memcpy(dst, file->mapped + offset, size);
    return size;
}
wad_file_class_t stdc_wad_file = {wad_open, wad_close, wad_read};
static wad_file_t *wad_open(char *path) {
    if (strcmp(path, info.filename))
        return NULL;
    wad_file_t *file = malloc(sizeof *file);
    if (file)
        *file = (wad_file_t){&stdc_wad_file, (byte *)WAD_BASE, info.length};
    return file;
}
