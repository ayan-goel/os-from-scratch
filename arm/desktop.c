#include "server.h"
#include "ui.h"
#include "virtio.h"

Window windows[APPS] = {{"Terminal", 46, 70, 546, 348}, {"Files", 604, 165, 356, 377},
                        {"Editor", 265, 214, 510, 395}, {"Tasks", 528, 422, 464, 325},
                        {"Snake", 303, 161, 418, 414},  {"Freedoom", 191, 124, 642, 445}};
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
// Pixel-aligned strokes keep the same silhouette at native and scaled sizes.
static void icon(int x, int y, int app, Color c) {
    switch (app) {
    case TERMINAL:
        for (int i = 0; i < 7; i++) {
            box(x + 2 + i, y + 4 + i, 3, 2, c);
            box(x + 2 + i, y + 16 - i, 3, 2, c);
        }
        box(x + 11, y + 16, 9, 2, c);
        break;
    case FILES:
        box(x + 1, y + 4, 8, 2, c);
        box(x + 1, y + 4, 2, 15, c);
        box(x + 9, y + 6, 12, 2, c);
        box(x + 19, y + 6, 2, 13, c);
        box(x + 1, y + 17, 20, 2, c);
        box(x + 2, y + 9, 17, 2, c);
        break;
    case EDITOR:
        outline(x + 4, y + 2, 15, 18, c);
        outline(x + 5, y + 3, 13, 16, c);
        for (int j = 6; j <= 14; j += 4)
            box(x + 8, y + j, j == 14 ? 4 : 7, 2, c);
        break;
    case TASKS:
        box(x + 2, y + 18, 18, 2, c);
        for (int i = 0; i < 4; i++) {
            int h = (int[]){7, 13, 9, 16}[i];
            box(x + 2 + 5 * i, y + 17 - h, 3, h, c);
        }
        break;
    case SNAKE:
        box(x + 2, y + 4, 13, 3, c);
        box(x + 2, y + 4, 3, 9, c);
        box(x + 2, y + 10, 17, 3, c);
        box(x + 16, y + 10, 3, 9, c);
        box(x + 3, y + 16, 16, 3, c);
        box(x + 13, y + 3, 6, 5, c);
        break;
    case GAME:
        outline(x + 1, y + 5, 20, 13, c);
        outline(x + 2, y + 6, 18, 11, c);
        box(x + 5, y + 10, 6, 2, c);
        box(x + 7, y + 8, 2, 6, c);
        box(x + 13, y + 12, 2, 2, c);
        box(x + 16, y + 9, 2, 2, c);
        break;
    }
}
static void brand(void) {
    for (int j = 0; j < 20; j++) {
        int x = 30 - j * 2 / 3;
        box(x, 14 + j, 3 + j / 3, 1, TITLE_ACTIVE);
        if (j >= 3) {
            int r = (j - 3) * 2 / 3;
            box(41 - r, 14 + j, 2 * r + 1, 1, WHITE);
            if (j > 12)
                box(41 - (j - 12) * 2 / 3, 14 + j, 1 + 2 * ((j - 12) * 2 / 3), 1, SHELF);
        }
    }
    text(62, 14, "Summit", WHITE, BOLD);
    box(138, 10, 1, 28, TERMINAL_RULE);
}
static void bar(void) {
    box(0, 0, W, BAR, SHELF);
    brand();
    for (int i = 0; i < APPS; i++) {
        int x = 150 + i * 130;
        int active = focus() == i;
        Color fg = active ? TITLE_ACTIVE : TERMINAL_TEXT;
        if (inside(x, 6, 124, 36))
            box(x, 4, 124, 40, TERMINAL_RULE);
        int left = x + (124 - width(windows[i].title, UI) - 30) / 2;
        icon(left, 13, i, fg);
        text(left + 30, 14, windows[i].title, fg, UI);
        if (active)
            box(x + 8, BAR - 3, 108, 3, fg);
        else if (visible(i))
            box(x + 59, BAR - 5, 6, 3, fg);
    }
    unsigned minutes = REG(0x9010000) / 60;
    char time[] = "00:00 UTC";
    time[0] += minutes / 60 % 24 / 10;
    time[1] += minutes / 60 % 24 % 10;
    time[3] += minutes % 60 / 10;
    time[4] += minutes % 10;
    text(938, 14, time, TERMINAL_TEXT, MONO);
}
static void frame(int app) {
    Window w = windows[app];
    int x = w.x, y = w.y, active = focus() == app;
    Color color = active ? TITLE_ACTIVE : TITLE_IDLE;
    // A narrow offset edge separates overlapping windows without repainting
    // the entire area under each client to calculate a blurred shadow.
    for (int i = 1; i <= 4; i++) {
        int right = x + w.w - 1 + i, bottom = y + w.h - 1 + i;
        if (right < W)
            for (int j = y + 4; j < y + w.h && j < H; j++)
                canvas[j][right] = blend(canvas[j][right], INK, 50);
        if (bottom < H)
            for (int j = x + 4; j < x + w.w + 4 && j < W; j++)
                canvas[bottom][j] = blend(canvas[bottom][j], INK, 50);
    }
    box(x, y, w.w, w.h, app == TERMINAL ? TERMINAL_BG : app == GAME ? INK : PAPER);
    box(x + 1, y + 1, w.w - 2, TITLE - 2, color);
    box(x + 1, y + TITLE - 1, w.w - 2, 1, active ? INK : LINE);
    outline(x, y, w.w, w.h, INK);
    icon(x + 12, y + 9, app, INK);
    text(x + 44, y + 11, w.title, INK, BOLD);
    if (active) {
        int start = x + 60 + width(w.title, BOLD);
        for (int j = -4; j <= 4; j += 4)
            box(start, y + 20 + j, x + w.w - 52 - start, 1, 0xd09835);
    }
    int cx = x + w.w - 22;
    int hover = inside(cx - 16, y + 4, 32, 32);
    if (hover)
        box(cx - 12, y + 8, 24, 24, DANGER);
    for (int j = -5; j <= 5; j++) {
        box(cx + j - 1, y + 19 + j, 2, 2, hover ? WHITE : INK);
        box(cx + j - 1, y + 19 - j, 2, 2, hover ? WHITE : INK);
    }
    server_paint(app, x, y + TITLE);
}
static void cursor(void) {
    for (int i = 0; i < 19; i++) {
        int w = i < 13 ? i * 3 / 4 + 1 : 18 - i;
        box(mx, my + i, w + 2, 1, INK);
        if (i > 1 && i < 17)
            box(mx + 1, my + i, w, 1, WHITE);
    }
    for (int i = 0; i < 9; i++)
        box(mx + 4 + i / 2, my + 12 + i, 5, 1, INK);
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
