#include "game.h"
#include "abi.h"
#include "runtime.h"
#include "space.h"
#include "virtio.h"

#define WAD_PA 0x4c000000UL
#define HEAP_PA (WAD_PA + REGION_SIZE)
#define BLOCK (2UL << 20)
#define XN ((1UL << 53) | (1UL << 54))
static Queue drive;
static int owner, ready;
static GameInfo info;
static uint8_t header[65536];
static int read_chunk(unsigned sector, void *dst) {
    static uint64_t request[2];
    static volatile uint8_t status;
    status = 255;
    request[1] = sector;
    drive.desc[0] = (Desc){(uintptr_t)request, sizeof request, 1, 1};
    drive.desc[1] = (Desc){(uintptr_t)dst, 65536, 3, 2};
    drive.desc[2] = (Desc){(uintptr_t)&status, 1, 2, 0};
    submit(&drive, 0);
    uint64_t until = millis() + 2000;
    while (completed(&drive) < 0)
        if (millis() >= until)
            return 0;
    return status == 0 && drive.length == 65537;
}
static int load_wad(void) {
    for (uintptr_t p = 0xa000000; p < 0xa004000; p += 512) {
        if (REG(p) != 0x74726976 || REG(p + 8) != 2 || REG(p + 0x100) != 65664 ||
            REG(p + 0x104))
            continue;
        if (!queue_open(&drive, p, 32) || !read_chunk(0, header))
            return 0;
        memcpy(&info, header, sizeof info);
        for (int i = 0; i < 8; i++)
            if (info.magic[i] != "SUMWAD01"[i])
                return 0;
        if (info.filename[15] || info.length < 12 || info.length > REGION_SIZE)
            return 0;
        memset((void *)WAD_PA, 0, REGION_SIZE);
        for (unsigned off = 0; off < info.length; off += 65536)
            if (!read_chunk(128 + off / 512, (void *)(WAD_PA + off)))
                return 0;
        const uint32_t *wad = (const void *)WAD_PA;
        return wad[0] == 0x44415749 && wad[2] <= info.length &&
               wad[1] <= (info.length - wad[2]) / 16;
    }
    return 0;
}
int game_map(int pid, Space *s, GameInfo *out) {
    // Only one client holds the reserved arena. The WAD is immutable, both
    // regions are non-executable and a new owner never sees old heap data.
    if (!out || owner)
        return -1;
    if (!ready)
        ready = load_wad() ? 1 : -1;
    if (ready < 0)
        return -1;
    memset((void *)HEAP_PA, 0, REGION_SIZE);
    for (unsigned i = 0; i < REGION_SIZE / BLOCK; i++) {
        s->middle[(WAD_BASE - 0x80000000UL) / BLOCK + i] = (WAD_PA + i * BLOCK) | XN | 0x7c5;
        s->middle[(GAME_HEAP - 0x80000000UL) / BLOCK + i] = (HEAP_PA + i * BLOCK) | XN | 0x745;
    }
    space_sync();
    owner = pid;
    *out = info;
    return 0;
}
int owns_game(int pid) {
    return owner == pid;
}
void game_release(int pid) {
    if (owns_game(pid))
        owner = 0;
}
