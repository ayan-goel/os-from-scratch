#include "client.h"
static Snapshot snapshot;
#define NPROC 64
#define proc_table snapshot.tasks
static int offset;
static int total(void) {
    int n = 0;
    for (int i = 0; i < NPROC; i++)
        if (proc_table[i].state)
            n++;
    return n;
}
void task_page(int step) {
    offset += step;
    if (offset >= total())
        offset = total() - 1;
    if (offset < 0)
        offset = 0;
    offset -= offset % 5;
}
void task_click(int x, int y) {
    if (y >= 12 && y < 40 && x >= 16 && x < 446 && (x - 16) % 86 < 80) {
        invoke(SYS_TASKS, (long)&snapshot, 1 + (x - 16) / 86, 0);
    }
    if (y >= 242 && y < 272) {
        if (x >= 301 && x < 367)
            task_page(-5);
        if (x >= 375 && x < 446)
            task_page(5);
    }
}
void draw_tasks(int x, int y) {
    char buf[21];
    const char *labels[] = {"RR", "MLFQ", "V1", "V2", "Bandit"};
    for (int i = 0; i < 5; i++) {
        const int left = x + 16 + i * 86;
        button(left, y + 12, 80, labels[i], snapshot.policy == i);
        if (snapshot.policy == i)
            box(left + 24, y + 42, 32, 2, ACCENT);
    }
    text(x + 16, y + 56, "Quantum", MUTED, UI);
    text(x + 96, y + 56, decimal(buf, snapshot.quantum), INK, BOLD);
    text(x + 100 + width(decimal(buf, snapshot.quantum), BOLD), y + 56, "ms", MUTED, UI);
    text(x + 236, y + 56, "Dispatches", MUTED, UI);
    text(x + 324, y + 56, decimal(buf, snapshot.switches), INK, BOLD);
    box(x + 16, y + 86, 432, 26, FIELD);
    box(x + 16, y + 111, 432, 1, DIVIDER);
    text(x + 24, y + 90, "PID", MUTED, BOLD);
    text(x + 76, y + 90, "Process", MUTED, BOLD);
    text(x + 212, y + 90, "State", MUTED, BOLD);
    text(x + 350 - width("Ticks", BOLD), y + 90, "Ticks", MUTED, BOLD);
    text(x + 436 - width("Bursts", BOLD), y + 90, "Bursts", MUTED, BOLD);
    task_page(0);
    int n = 0;
    for (int i = 0; i < NPROC; i++) {
        Task *p = &proc_table[i];
        if (!p->state)
            continue;
        int row = n++ - offset;
        if (row < 0 || row >= 5)
            continue;
        int cy = y + 115 + row * 24;
        if (row % 2 == 0)
            box(x + 16, cy - 3, 432, 24, WHITE);
        const char *state[] = {"", "Starting", "Ready", "Running", "Sleeping", "Exited"};
        text(x + 24, cy, decimal(buf, p->pid), INK, MONO);
        text(x + 76, cy, p->name, INK, MONO);
        if (p->state == 3)
            box(x + 16, cy - 1, 3, 20, ACCENT);
        text(x + 212, cy, state[p->state], p->state == 3 ? ACCENT : MUTED,
             p->state == 3 ? BOLD : UI);
        const char *s = decimal(buf, p->cpu_ticks);
        text(x + 350 - width(s, MONO), cy, s, INK, MONO);
        s = decimal(buf, p->burst_count);
        text(x + 436 - width(s, MONO), cy, s, INK, MONO);
    }
    if (!n) {
        text(x + 122, y + 146, "No user processes running", INK, BOLD);
        text(x + 73, y + 174, "Try  run spin 2  in Terminal to see CPU ticks.", MUTED, UI);
    }
    box(x + 16, y + 234, 432, 1, DIVIDER);
    text(x + 16, y + 248, decimal(buf, n), ACCENT, BOLD);
    text(x + 22 + width(decimal(buf, n), BOLD), y + 248, "of 64 slots", MUTED, UI);
    for (int i = 0; i < NPROC; i++)
        box(x + 124 + i * 2, y + 252, 1, 11, i < n ? ACCENT : DIVIDER);
    if (n > 5) {
        button(x + 301, y + 242, 66, "Prev", 0);
        button(x + 375, y + 242, 71, "Next", 0);
    }
}

void render(Messages *m) {
    invoke(SYS_TASKS, (long)&snapshot, 0, 0);
    for (int i = 0; i < m->count; i++) {
        Action a = m->queue[i];
        if (!a.key)
            task_click(a.x, a.y);
        if (a.key == UP || a.key == DOWN)
            task_page(a.key == UP ? -5 : 5);
    }
    box(0, 0, W, H, PAPER);
    draw_tasks(0, 0);
}
