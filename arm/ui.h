#pragma once
#include "draw.h"

enum App { TERMINAL, FILES, EDITOR, TASKS, SNAKE, APPS };
typedef struct {
    const char *title;
    int x, y, w, h;
    Color tint;
} Window;
#define INK 0x20273c
#define MUTED 0x58657b
#define PAPER 0xf9fafc
#define ACCENT 0x4c4bd1
#define WHITE 0xffffff
#define BAR 48
#define TITLE 40
extern Window windows[APPS];
void show(int app);
void button(int x, int y, int w, const char *label, int selected);
void rounded(int x, int y, int w, int h, int r, Color color);
void wallpaper(void);
void restore(void);
void paint(int app, int x, int y);
void click(int app, int x, int y);
void type(int app, int c);
int update(int focus, uint64_t now);
void draw_files(int x, int y);
void draw_editor(int x, int y);
void doc_click(int app, int x, int y);
void edit_key(int c);
void draw_tasks(int x, int y);
void task_click(int x, int y);
void task_page(int step);
int visible(int app);
void snake_key(int c);
int snake_tick(int focus, uint64_t now);
void draw_snake(int x, int y);
void editor_init(void);
