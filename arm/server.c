#include "server.h"
#include "abi.h"
#include "fs.h"
#include "io.h"
#include "sched.h"
#include "shell.h"
#include "store.h"
#include "ui.h"

typedef struct {
    int pid, requested, busy;
    Messages events;
    Color pixels[CH][CW];
} Client;
static Client clients[APPS];
static int fenced;
static const char *names[APPS] = {"terminal", "files", "editor", "tasks", "snake"};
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
    static uint64_t refresh, next;
    if (!fenced && visible(TASKS) && millis() >= refresh) {
        refresh = millis() + 350;
        clients[TASKS].requested = 1;
    }
    if (!fenced && visible(SNAKE) && millis() >= next) {
        next = millis() + 75;
        clients[SNAKE].requested = 1;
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
    case SYS_DOCS: {
        DocList *list = user_range(p, a[0], sizeof *list, 1);
        if (!list || (app != EDITOR && app != FILES))
            return -1;
        memset(list, 0, sizeof *list);
        for (int i = 0; i < SLOTS; i++)
            if (documents[i].name && documents[i].size <= MAX_TEXT &&
                allowed(i + 1, MODE_FILE | 0400)) {
                Doc *d = &list->entries[i];
                memcpy(d->name, documents[i].name, strlen(documents[i].name));
                d->size = documents[i].size;
                d->version = version_of(i);
                memcpy(d->data, documents[i].data, d->size);
            }
        if (disk_error())
            memcpy(list->error, disk_error(), strlen(disk_error()));
        return 0;
    }
    case SYS_SAVE: {
        Doc *d = user_range(p, a[0], sizeof *d, 0);
        if (!d || app != EDITOR || d->size > MAX_TEXT || d->name[31] ||
            save(d->name, d->data, d->size))
            return -1;
        clients[FILES].requested = 1;
        uart_puts("Saved document ");
        uart_puts(d->name);
        uart_putc('\n');
        return 0;
    }
    case SYS_SHOW:
        if (app != FILES || (a[0] != ~0UL && a[0] >= SLOTS))
            return -1;
        show(EDITOR);
        server_input(EDITOR, -1, a[0], 0);
        return 0;
    case SYS_TASKS: {
        Snapshot *out = user_range(p, a[0], sizeof *out, 1);
        if (!out || app != TASKS || a[1] > 5)
            return -1;
        if (a[1]) {
            char cmd[16] = "sched ";
            const char *policy = sched_policy_name_by_index(a[1] - 1);
            memcpy(cmd + 6, policy, strlen(policy));
            shell_exec_command(cmd);
        }
        out->policy = sched_policy_index(active_sched);
        out->quantum = timer_interval / 10000;
        out->switches = sched_total_decisions;
        for (int i = 0; i < NPROC; i++) {
            proc_t *r = proc_table + i;
            Task *t = out->tasks + i;
            *t = (Task){r->pid, r->state, r->cpu_ticks, r->burst_count, {0}};
            memcpy(t->name, r->name, 16);
        }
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

// Reserve a bounded turn for queued UI work. A policy such as V2 can
// otherwise leave a newly reclassified client behind continuous CPU jobs.
proc_t *server_ready(void) {
    static int cursor, consecutive;
    if (consecutive >= APPS) {
        consecutive = 0;
        return NULL;
    }
    for (int i = 0; i < APPS; i++) {
        Client *c = &clients[cursor++ % APPS];
        if (!c->pid || (!c->requested && !c->busy))
            continue;
        proc_t *p = proc_find_by_pid(c->pid);
        if (p && p->state == RUNNABLE) {
            consecutive++;
            return p;
        }
    }
    consecutive = 0;
    return NULL;
}
