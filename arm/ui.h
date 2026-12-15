#pragma once
#include "draw.h"

enum App { TERMINAL, FILES, EDITOR, TASKS, SNAKE, GAME, APPS };
typedef struct {
    const char *title;
    int x, y, w, h;
} Window;
// Match the browser's graphite, paper and spruce controls in XRGB8888.
#define INK 0x17221f
#define MUTED 0x485851
#define PAPER 0xf6f7f2
#define WHITE 0xffffff
#define ACCENT 0x0c6353
#define SELECTED 0xcde8de
#define DIVIDER 0xc5cec7
#define LINE 0x89978e
#define FIELD 0xe4e9e3
#define TITLE_ACTIVE 0xf9bf50
#define TITLE_IDLE 0xdce2dc
#define SHELF 0x182824
#define TERMINAL_BG 0x11201e
#define TERMINAL_TEXT 0xe0ebe3
#define TERMINAL_RULE 0x3c524c
#define MINT 0x89dfc0
#define DANGER 0xb73f2b
#define FRUIT 0xff845e
#define HEAD 0xffd16a
#define BAR 48
#define TITLE 40
extern Window windows[APPS];
void show(int app);
void button(int x, int y, int w, const char *label, int selected);
void rounded(int x, int y, int w, int h, int r, Color color);
void wallpaper(void);
void restore(void);
int visible(int app);
int display_online(void);
void forget_window(int app);
void outline(int x, int y, int w, int h, Color color);
