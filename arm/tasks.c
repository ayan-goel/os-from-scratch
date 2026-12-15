#include "proc.h"
#include "runtime.h"
#include "sched.h"
#include "shell.h"
#include "ui.h"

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
        char command[16] = "sched ";
        const char *policy = sched_policy_name_by_index((x - 16) / 86);
        memcpy(command + 6, policy, strlen(policy));
        shell_exec_command(command);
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
    for (int i = 0; i < 5; i++)
        button(x + 16 + i * 86, y + 12, 80, labels[i], sched_policy_index(active_sched) == i);
    text(x + 18, y + 56, "Quantum", MUTED, UI);
    text(x + 92, y + 56, decimal(buf, timer_interval / 10000), INK, BOLD);
    text(x + 126, y + 56, "ms", MUTED, UI);
    text(x + 202, y + 56, "Switches", MUTED, UI);
    text(x + 278, y + 56, decimal(buf, sched_total_decisions), INK, BOLD);
    box(x + 16, y + 86, 432, 26, 0xe9eaf4);
    text(x + 23, y + 90, "PID", MUTED, BOLD);
    text(x + 78, y + 90, "Process", MUTED, BOLD);
    text(x + 201, y + 90, "State", MUTED, BOLD);
    text(x + 309, y + 90, "Ticks", MUTED, BOLD);
    text(x + 383, y + 90, "Bursts", MUTED, BOLD);
    task_page(0);
    int n = 0;
    for (int i = 0; i < NPROC; i++) {
        proc_t *p = &proc_table[i];
        if (!p->state)
            continue;
        int row = n++ - offset;
        if (row < 0 || row >= 5)
            continue;
        int cy = y + 117 + row * 24;
        const char *state[] = {"", "Starting", "Ready", "Running", "Sleeping", "Exited"};
        text(x + 23, cy, decimal(buf, p->pid), INK, MONO);
        text(x + 78, cy, p->name, INK, MONO);
        text(x + 201, cy, state[p->state], p->state == SLEEPING ? MUTED : 0x147463, UI);
        const char *s = decimal(buf, p->cpu_ticks);
        text(x + 350 - width(s, MONO), cy, s, INK, MONO);
        s = decimal(buf, p->burst_count);
        text(x + 436 - width(s, MONO), cy, s, INK, MONO);
    }
    if (!n) {
        text(x + 122, y + 146, "No user processes running", INK, BOLD);
        text(x + 73, y + 174, "Try  run spin 2  in Terminal to see CPU ticks.", MUTED, UI);
    }
    box(x + 16, y + 234, 432, 1, 0xdde1ec);
    text(x + 20, y + 250, decimal(buf, n), ACCENT, BOLD);
    text(x + 46, y + 250, "of 64 slots in use", MUTED, UI);
    if (n > 5) {
        button(x + 301, y + 242, 66, "Prev", 0);
        button(x + 375, y + 242, 71, "Next", 0);
    }
}
