#pragma once
#include "board.h"
#define W 1024
#define H 768
typedef uint32_t Color;
extern Color canvas[H][W];
int display_init(void);
void present(void);
void box(int x, int y, int w, int h, Color c);
Color blend(Color a, Color b, unsigned opacity);
enum { MONO, UI, BOLD };
int width(const char *s, int font);
void text(int x, int y, const char *s, Color c, int font);
void desktop_init(void);
void desktop(void);
void desktop_refresh(void);
