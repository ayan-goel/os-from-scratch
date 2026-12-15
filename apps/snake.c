#include "client.h"
#include "runtime.h"
#include "ui.h"
#include "virtio.h"

enum { NX = 24, NY = 17, CELLS = NX * NY };
typedef struct {
    int x, y;
} Point;
static Point snake[CELLS], target, heading, pending;
static int length, best;
static enum { READY, PLAYING, PAUSED, LOST, WON } phase;
static uint64_t next_move;

static void restart(void) {
    length = 4;
    for (int i = 0; i < length; i++)
        snake[i] = (Point){9 - i, 8};
    heading = pending = (Point){1, 0};
    target = (Point){15, 8};
    phase = READY;
}
static int occupied(Point p, int n) {
    for (int i = 0; i < n; i++)
        if (p.x == snake[i].x && p.y == snake[i].y)
            return 1;
    return 0;
}
static void place(void) {
    // Select an empty cell by rank. Even the final fruit takes one finite pass.
    unsigned rank = millis() % (CELLS - length);
    for (int i = 0; i < CELLS; i++) {
        Point p = {i % NX, i / NX};
        if (!occupied(p, length) && rank-- == 0) {
            target = p;
            return;
        }
    }
}
void snake_key(int c) {
    if (c == -3) {
        if (phase == PLAYING)
            phase = PAUSED;
        return;
    }
    // Ctrl-K deliberately faults in this EL0 client for the isolation demo.
    if (c == 11)
        *(volatile unsigned *)0x40080000UL = 1;
    if (!length)
        restart();
    if (c == 'r' || c == 'R') {
        restart();
        return;
    }
    if (c == ' ' || c == 10) {
        if (phase == LOST || phase == WON)
            restart();
        phase = phase == PLAYING ? PAUSED : PLAYING;
        next_move = millis() + 150;
        return;
    }
    Point d = {0, 0};
    if (c == LEFT || c == 'a')
        d.x = -1;
    if (c == RIGHT || c == 'd')
        d.x = 1;
    if (c == UP || c == 'w')
        d.y = -1;
    if (c == DOWN || c == 's')
        d.y = 1;
    if ((d.x || d.y) && d.x * heading.x + d.y * heading.y >= 0) {
        pending = d;
        if (phase == READY)
            snake_key(' ');
    }
}
int snake_tick(int focus, uint64_t now) {
    if (phase != PLAYING)
        return 0;
    if (focus != SNAKE) {
        phase = PAUSED;
        return 1;
    }
    if (now < next_move)
        return 0;
    next_move = now + 150;
    heading = pending;
    Point p = {snake[0].x + heading.x, snake[0].y + heading.y};
    int fruit = p.x == target.x && p.y == target.y;
    // The tail vacates its cell on this step unless the snake grows.
    if (p.x < 0 || p.x >= NX || p.y < 0 || p.y >= NY || occupied(p, length - 1 + fruit)) {
        phase = LOST;
        return 1;
    }
    if (fruit)
        length++;
    memmove(snake + 1, snake, (length - 1) * sizeof(Point));
    snake[0] = p;
    if (length - 4 > best)
        best = length - 4;
    if (length == CELLS)
        phase = WON;
    else if (fruit)
        place();
    return 1;
}
void draw_snake(int x, int y) {
    if (!length)
        restart();
    char buf[21];
    text(x + 18, y + 16, "Score", MUTED, BOLD);
    text(x + 75, y + 16, decimal(buf, length - 4), INK, BOLD);
    text(x + 132, y + 16, "Best", MUTED, BOLD);
    text(x + 176, y + 16, decimal(buf, best), INK, BOLD);
    const char *status[] = {"Space to start", "Playing", "Paused", "Game over", "You won"};
    text(x + 398 - width(status[phase], BOLD), y + 16, status[phase], ACCENT, BOLD);
    for (int j = 0; j < NY; j++)
        for (int i = 0; i < NX; i++)
            box(x + 17 + i * 16, y + 50 + j * 16, 16, 16, (i + j) % 2 ? SHELF : TERMINAL_BG);
    if (phase != WON)
        rounded(x + 18 + target.x * 16, y + 51 + target.y * 16, 14, 14, 6, FRUIT);
    for (int i = length - 1; i >= 0; i--) {
        int a = x + 18 + snake[i].x * 16, b = y + 51 + snake[i].y * 16;
        rounded(a, b, 15, 15, 2, i ? MINT : HEAD);
        if (!i) {
            for (int side = -1; side <= 1; side += 2)
                box(a + 6 + 3 * heading.x + side * 3 * heading.y,
                    b + 6 + 3 * heading.y + side * 3 * heading.x, 3, 3, INK);
        }
    }
    text(x + 18, y + 338, "Arrows", INK, BOLD);
    text(x + 74, y + 338, "Turn", MUTED, UI);
    text(x + 137, y + 338, "Space", INK, BOLD);
    text(x + 188, y + 338, "Play / pause", MUTED, UI);
    text(x + 334, y + 338, "R", INK, BOLD);
    text(x + 350, y + 338, "Reset", MUTED, UI);
}

void render(Messages *m) {
    for (int i = 0; i < m->count; i++)
        snake_key(m->queue[i].key);
    snake_tick(m->focused ? SNAKE : -1, m->now);
    box(0, 0, W, H, PAPER);
    draw_snake(0, 0);
}
