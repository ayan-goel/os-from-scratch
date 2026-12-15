#include "server.h"
#include "abi.h"
#include "fs.h"
#include "io.h"
#include "shell.h"
#include "ui.h"

typedef struct {
    int pid, requested, busy;
    Messages events;
    Color pixels[CH][CW];
} Client;
static Client clients[APPS];
static int fenced;
static const char *names[APPS] = {"terminal"};
int server_launch(int app) {
    Client *c = &clients[app];
    if (!names[app])
        return 0;
    if (!proc_find_by_pid(c->pid)) {
        const inode_t *file = fs_lookup(names[app]);
        if (!file || file->type != FT_BINARY)
            return 0;
        proc_t *p = proc_exec_static(file->data, file->size, USER_TEXT_BASE, names[app]);
        if (!p)
            return 0;
        memset(c, 0, sizeof *c);
        c->pid = p->pid;
        uart_puts("Window ");
        uart_puts(p->name);
        uart_puts(" pid ");
        uart_putdec(p->pid);
        uart_putc('\n');
    }
    c->requested = 1;
    return 1;
}
void server_input(int app, int key, int x, int y) {
    Client *c = &clients[app];
    if (c->events.count < 64)
        c->events.queue[c->events.count++] = (Action){key, x, y};
    c->requested = 1;
}
void server_paint(int app, int x, int y) {
    Client *c = &clients[app];
    Window w = windows[app];
    // The server owns screen coordinates. A client can only replace its interior.
    for (int j = 0; j < w.h - TITLE - 4; j++)
        memcpy(&canvas[y + j][x + 1], &c->pixels[j][1], (w.w - 2) * 4);
}
void server_fence(void) {
    fenced = 1;
}
void server_poll(int focus) {
    static uint64_t last;
    if (last != output_ring.head) {
        clients[TERMINAL].requested = 1;
        last = output_ring.head;
    }
    int pending = 0;
    for (int i = 0; i < APPS; i++) {
        Client *c = &clients[i];
        proc_t *p = proc_find_by_pid(c->pid);
        if (!p)
            continue;
        c->events.focused = focus == i;
        if (c->requested && p->state == SLEEPING && p->wake_tick == ~0UL)
            p->state = RUNNABLE;
        pending |= c->requested || c->busy;
    }
    if (fenced && !pending) {
        fenced = 0;
        desktop_refresh();
        uart_puts("Scanout ready\n");
    }
}
long window_service(proc_t *p, uint64_t *a) {
    int app = 0;
    while (app < APPS && clients[app].pid != p->pid)
        app++;
    if (app == APPS)
        return -1;
    Client *c = &clients[app];
    switch (a[8]) {
    case SYS_EVENT: {
        Messages *out = user_range(p, a[0], sizeof *out, 1);
        if (!out)
            return -1;
        if (!c->requested) {
            p->state = SLEEPING;
            p->wake_tick = ~0UL;
            return 0;
        }
        c->events.now = millis();
        *out = c->events;
        c->events.count = 0;
        c->requested = 0;
        c->busy = 1;
        return 1;
    }
    case SYS_FRAME: {
        void *pixels = user_range(p, a[0], sizeof c->pixels, 0);
        if (!pixels)
            return -1;
        memcpy(c->pixels, pixels, sizeof c->pixels);
        c->busy = 0;
        invalidate();
        return 0;
    }
    case SYS_OUTPUT: {
        Output *out = user_range(p, a[0], sizeof *out, 1);
        if (!out || app != TERMINAL)
            return -1;
        out->head = output_ring.head;
        out->tail = output_ring.tail;
        memcpy(out->data, output_ring.buf, sizeof out->data);
        return 0;
    }
    case SYS_COMMAND: {
        Command *cmd = user_range(p, a[0], sizeof *cmd, 0);
        if (!cmd || app != TERMINAL)
            return -1;
        Command local = *cmd;
        local.text[127] = 0;
        out_puts("$ ");
        out_puts(local.text);
        out_putc('\n');
        shell_exec_command(local.text);
        return 0;
    }
    }
    return -1;
}
