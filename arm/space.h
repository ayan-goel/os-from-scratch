#pragma once
#include "program.h"
typedef struct {
    uint64_t root[512], middle[512], user[512], alias[512];
    Layout layout;
    unsigned char *text;
} __attribute__((aligned(4096))) Space;
void space_init(Space *space, int id);
void space_destroy(Space *space);
void space_activate(Space *space);
void space_page(Space *space, int page, unsigned perm);
void space_sync(void);
void spaces_boot(uint64_t *root);
int space_touch(Space *s, unsigned i, int write);
void space_share(Space *from, Space *to);
extern uint64_t cow_copies;
#include "game.h"
int game_map(int pid, Space *s, GameInfo *out);
int owns_game(int pid);
void game_release(int pid);
