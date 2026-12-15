#include "server.h"
#include "ui.h"
#include "virtio.h"

Window windows[APPS] = {
    {"Terminal", 46, 70, 546, 348, 0x66e4c1}, {"Files", 604, 165, 356, 377, 0xffc679},
    {"Editor", 265, 214, 510, 395, 0x9ed9ff}, {"Tasks", 534, 432, 464, 325, 0xb3abff},
    {"Snake", 303, 161, 418, 414, 0xaee881},  {"Freedoom", 191, 124, 642, 445, 0xff9477}};
static int order[APPS], count;
static int mx = 645, my = 339, drag = -1, dx, dy, dirty, online;
static int focus(void) {
    return count ? order[count - 1] : -1;
}
static int inside(int x, int y, int w, int h) {
    return mx >= x && my >= y && mx < x + w && my < y + h;
}
static int remove_window(int app) {
    for (int i = 0; i < count; i++)
        if (order[i] == app) {
            count--;
            for (; i < count; i++)
                order[i] = order[i + 1];
            return 1;
        }
    return 0;
}
void show(int app) {
    if (!server_launch(app))
        return;
    // Preserve the focus edge even if two clicks arrive between redraws.
    if (focus() == SNAKE && app != SNAKE)
        server_input(SNAKE, -3, 0, 0);
    if (focus() == GAME && app != GAME)
        server_input(GAME, -1, 0, 0);
    remove_window(app);
    order[count++] = app;
    dirty = 1;
}
static int clamp(int v, int lo, int hi) {
    return v < lo ? lo : v > hi ? hi : v;
}
void pointer(int x, int y, int down) {
    static int pressed;
    mx = x;
    my = y;
    dirty = 1;
    if (!down) {
        pressed = 0;
        drag = -1;
        return;
    }
    if (pressed) {
        if (drag >= 0) {
            Window *w = &windows[drag];
            w->x = clamp(x - dx, 0, W - w->w);
            w->y = clamp(y - dy, BAR, H - w->h);
        }
        return;
    }
    pressed = 1;
    for (int i = 0; i < APPS; i++)
        if (inside(150 + i * 130, 6, 124, 36)) {
            show(i);
            return;
        }
    for (int i = count - 1; i >= 0; i--) {
        int app = order[i];
        Window *w = &windows[app];
        if (!inside(w->x, w->y, w->w, w->h))
            continue;
        show(app);
        if (inside(w->x + w->w - 38, w->y + 4, 32, 32)) {
            remove_window(app);
            server_close(app);
        } else if (y < w->y + TITLE) {
            drag = app;
            dx = x - w->x;
            dy = y - w->y;
        } else
            server_input(app, 0, x - w->x, y - w->y - TITLE);
        return;
    }
}
void key(int c) {
    if (count)
        server_input(focus(), c, 0, 0);
    dirty = 1;
}
int game_key(unsigned code, int value) {
    if (focus() != GAME)
        return 0;
    server_input(GAME, code, value != 0, 0);
    return 1;
}
static void icon(int x, int y, int app) {
    Color c = windows[app].tint;
    rounded(x, y, 22, 22, 5, c);
    switch (app) {
    case TERMINAL:
        text(x + 3, y + 1, ">_", INK, MONO);
        break;
    case FILES:
        box(x + 4, y + 5, 6, 3, INK);
        box(x + 4, y + 7, 14, 10, INK);
        break;
    case EDITOR:
        for (int j = 6; j < 17; j += 4)
            box(x + 5, y + j, j == 14 ? 8 : 12, 2, INK);
        break;
    case TASKS:
        for (int i = 0; i < 3; i++)
            box(x + 5 + i * 5, y + 11 - 3 * i, 3, 6 + i * 3, INK);
        break;
    case GAME:
        text(x + 6, y + 2, "F", INK, BOLD);
        break;
    case SNAKE:
        box(x + 4, y + 5, 14, 3, INK);
        box(x + 4, y + 7, 3, 10, INK);
        box(x + 6, y + 14, 9, 3, INK);
        break;
    }
}
static void bar(void) {
    box(0, 0, W, BAR, 0x15192f);
    for (int i = 0; i < 16; i++) {
        box(22 - i, 15 + i, 2 * i + 1, 1, 0x978fff);
        box(36 - i * 2 / 3, 15 + i, 1 + i * 4 / 3, 1, 0xffc2ac);
    }
    text(54, 15, "Summit", WHITE, BOLD);
    for (int i = 0; i < APPS; i++) {
        int x = 150 + i * 130;
        if (focus() == i || inside(x, 6, 124, 36))
            rounded(x, 6, 124, 36, 9, 0x343951);
        icon(x + 11, 13, i);
        text(x + 42, 15, windows[i].title, WHITE, UI);
        for (int j = 0; j < count; j++)
            if (order[j] == i)
                box(x + 46, 40, 32, 2, windows[i].tint);
    }
    unsigned minutes = REG(0x9010000) / 60;
    char time[] = "00:00 UTC";
    time[0] += minutes / 60 % 24 / 10;
    time[1] += minutes / 60 % 24 % 10;
    time[3] += minutes % 60 / 10;
    time[4] += minutes % 10;
    text(939, 15, time, WHITE, MONO);
}
static void frame(int app) {
    Window w = windows[app];
    int x = w.x, y = w.y;
    for (int j = y - 4; j < y + w.h + 12 && j < H; j++)
        for (int i = x - 8; i < x + w.w + 8 && i < W; i++) {
            if (i < 0)
                continue;
            int dx = i < x ? x - i : i >= x + w.w ? i - x - w.w : 0;
            int dy = j < y + 4 ? y + 4 - j : j >= y + w.h + 4 ? j - y - w.h - 4 : 0;
            if (dx + dy < 9)
                canvas[j][i] = blend(canvas[j][i], 0x10142c, (9 - dx - dy) * 10);
        }
    rounded(x, y, w.w, w.h, 12, app == TERMINAL ? 0x151b2d : PAPER);
    rounded(x, y, w.w, TITLE, 12, focus() == app ? 0x2b314a : 0x444960);
    box(x, y + 20, w.w, 20, focus() == app ? 0x2b314a : 0x444960);
    icon(x + 13, y + 9, app);
    text(x + 45, y + 11, w.title, WHITE, BOLD);
    int cx = x + w.w - 22;
    rounded(cx - 10, y + 10, 20, 20, 10, inside(cx - 16, y + 4, 32, 32) ? 0xf26674 : 0x626782);
    for (int i = -4; i <= 4; i++) {
        box(cx + i, y + 20 + i, 2, 2, WHITE);
        box(cx + i, y + 20 - i, 2, 2, WHITE);
    }
    server_paint(app, x, y + TITLE);
}
static void cursor(void) {
    for (int i = 0; i < 19; i++) {
        int w = i < 13 ? i * 3 / 4 + 1 : 18 - i;
        box(mx, my + i, w + 2, 1, 0x0d1120);
        if (i > 1 && i < 17)
            box(mx + 1, my + i, w, 1, WHITE);
    }
    for (int i = 0; i < 9; i++)
        box(mx + 4 + i / 2, my + 12 + i, 5, 1, 0x0d1120);
    for (int i = 0; i < 8; i++)
        box(mx + 5 + i / 2, my + 12 + i, 3, 1, WHITE);
}
void desktop_init(void) {
    online = display_init();
    if (!online)
        return;
    devices();
    wallpaper();
    show(TASKS);
    show(TERMINAL);
    desktop();
    uart_puts("Desktop ready\n");
}
void desktop(void) {
    static uint64_t next, last_minute;
    if (!online)
        return;
    input_poll();
    server_poll(focus());
    uint64_t now = millis();
    if (now < next)
        return;
    next = now + 16;

    if (!dirty && last_minute == now / 60000)
        return;
    last_minute = now / 60000;
    desktop_refresh();
}
void desktop_refresh(void) {
    if (!online)
        return;
    // A serial screenshot request may arrive during the previous redraw.
    // Drain input again before publishing the frame it acknowledges.
    input_poll();
    restore();
    for (int i = 0; i < count; i++)
        frame(order[i]);
    bar();
    cursor();
    present();
    dirty = 0;
}
int visible(int app) {
    for (int i = 0; i < count; i++)
        if (order[i] == app)
            return 1;
    return 0;
}

void invalidate(void) {
    dirty = 1;
}

int display_online(void) {
    return online;
}
void forget_window(int app) {
    if (drag == app)
        drag = -1;
    remove_window(app);
    dirty = 1;
}
