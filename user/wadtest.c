#include "game.h"
#include "ulib.h"
__attribute__((section(".text.boot"))) void _start(void) {
    GameInfo info;
    if (invoke(SYS_GAME, (long)&info, 0, 0))
        exit(1);
    const volatile uint32_t *wad = (void *)WAD_BASE;
    if (wad[1] != 3163 || info.length != 28795076)
        exit(2);
    volatile unsigned *arena = (void *)GAME_HEAP;
    if (*arena)
        exit(3);
    *arena = 7;
    arena[REGION_SIZE / 4 - 1] = 42;
    yield();
    if (*arena != 7 || arena[REGION_SIZE / 4 - 1] != 42)
        exit(4);
    puts("PASS Freedoom volume and arena\n");
    *(volatile unsigned *)WAD_BASE = 0;
    exit(5);
}
