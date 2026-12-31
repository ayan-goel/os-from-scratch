#include "abi.h"
#include "bench.h"
#include "board.h"
#include "draw.h"
#include "files.h"
#include "fs.h"
#include "io.h"
#include "memory.h"
#include "net.h"
#include "proc.h"
#include "sched.h"
#include "server.h"
#include "shell.h"
#include "smp.h"
#include "space.h"
#include "store.h"

#include "trace.h"
#include "virtio.h"

#include "program.h"
#define STACK (USER_TEXT_BASE + USER_SIZE - PAGE)
typedef struct {
    uint64_t x[31], sp, pc, flags;
    uint64_t fpcr, fpsr, tls, pad, vectors[64];
} Frame;
_Static_assert(sizeof(Frame) == 816, "boot.S return layout");
extern int enter(Frame *);
typedef struct {
    Space vm;
    Frame regs;
    Command args;
    int waiting, killed;
    uint64_t brk;
} __attribute__((aligned(4096))) Image;
static Image images[NPROC];
proc_t proc_table[NPROC];
uint64_t sched_total_decisions;
static Image *image(proc_t *p) {
    return &images[p - proc_table];
}

proc_t *proc_find_by_pid(int pid) {
    for (proc_t *p = proc_table; p < proc_table + NPROC; p++)
        if (p->state && p->pid == pid)
            return p;
    return NULL;
}

static proc_t *allocate(void) {
    static int next = 1;
    for (proc_t *p = proc_table; p < proc_table + NPROC; p++) {
        if (p->state)
            continue;
        *p = (proc_t){.state = EMBRYO, .pid = next++, .start_tick = ticks};
        image(p)->killed = 0;
        queue_assign(p - proc_table);
        active_sched->on_proc_init(p);
        trace_emit(EV_SPAWN, p->pid);
        return p;
    }
    return NULL;
}
static void sync_code(Image *im) {
    // EL1 writes through a different alias than EL0 fetches. Clean to
    // the point of unification before invalidating stale instruction lines.
    unsigned step = 4u << ((READ(ctr_el0) >> 16) & 15);
    for (unsigned i = 0; i < im->vm.layout.end; i += step)
        if (im->vm.layout.perm[i / PAGE] == R_X)
            __asm__ volatile("dc cvau, %0" ::"r"(&im->vm.text[i]) : "memory");
    __asm__ volatile("dsb ish; ic ialluis; dsb ish; isb" ::: "memory");
}
static void load(proc_t *p, const void *data, const Layout *l, const char *name) {
    Image *im = image(p);
    space_destroy(&im->vm);
    space_init(&im->vm, p - proc_table);
    im->vm.layout = *l;
    im->brk = USER_TEXT_BASE + l->end;
    im->waiting = 0;
    for (int i = 0; i < 512; i++)
        if (l->perm[i])
            space_page(&im->vm, i, l->perm[i]);
    space_sync();
    copy_elf(data, im->vm.text);
    im->regs = (Frame){.sp = STACK + 4096, .pc = l->entry};
    int i = 0;
    for (; i < 15 && name[i]; i++)
        p->name[i] = name[i];
    p->name[i] = 0;
    memcpy(im->args.text, p->name, i + 1);
    sync_code(im);
}
proc_t *proc_exec_static(const void *bin, uint64_t size, uint64_t va, const char *name) {
    Layout l;
    if (va != USER_TEXT_BASE || !plan_elf(bin, size, &l))
        return NULL;
    proc_t *p = allocate();
    if (p) {
        files_init(p);
        load(p, bin, &l, name);
        p->state = RUNNABLE;
    }
    return p;
}
static void *translate(Image *im, uint64_t addr, uint64_t len, int write) {
    uint64_t off = addr - USER_TEXT_BASE;
    if (off >= USER_SIZE || len > USER_SIZE - off)
        return NULL;
    for (unsigned i = off / PAGE; i < (off + len + PAGE - 1) / PAGE; i++)
        if (!im->vm.layout.perm[i] || (write && im->vm.layout.perm[i] != RW_))
            return NULL;
    // Resolve first touches before copyin/copyout so user-supplied lazy
    // pointers cannot force a synchronous exception inside EL1.
    for (unsigned i = off / PAGE; i < (off + len + PAGE - 1) / PAGE; i++)
        space_touch(&im->vm, i, write);
    return im->vm.text + off;
}

void *user_range(proc_t *p, uint64_t va, uint64_t n, int write) {
    if (owns_game(p->pid) && va >= GAME_HEAP && va - GAME_HEAP < REGION_SIZE &&
        n <= REGION_SIZE - (va - GAME_HEAP))
        return (void *)(0x4e000000UL + (va - GAME_HEAP));
    return translate(image(p), va, n, write);
}
static void wait_child(proc_t *p) {
    Image *im = image(p);
    uint64_t addr = im->regs.x[0];
    void *dest = translate(im, addr, 4, 1);
    if (addr && !dest) {
        im->regs.x[0] = -1;
        return;
    }
    int children = 0;
    for (int i = 0; i < NPROC; i++) {
        proc_t *child = proc_table + i;
        if (!child->state || child->parent != p)
            continue;
        children++;
        if (child->state != ZOMBIE)
            continue;
        if (dest)
            memcpy(dest, &child->exit_status, 4);
        im->regs.x[0] = child->pid;
        child->state = UNUSED;
        return;
    }
    if (!children) {
        im->regs.x[0] = -1;
        return;
    }
    // Leave the status pointer in x0 until an exit completes this wait.
    im->waiting = 1;
    p->state = SLEEPING;
    trace_emit(EV_SLEEP, p->pid);
}
static void reap(void) {
    for (int i = 0; i < NPROC; i++) {
        proc_t *p = proc_table + i;
        if (p->state != ZOMBIE)
            continue;
        game_release(p->pid);
        server_exit(p->pid);
        files_exit(p);
        space_destroy(&image(p)->vm);
        for (int j = 0; j < NPROC; j++)
            if (proc_table[j].parent == p)
                proc_table[j].parent = NULL;
        proc_t *parent = p->parent;
        if (!parent) {
            p->state = UNUSED;
            continue;
        }
        if (image(parent)->waiting) {
            image(parent)->waiting = 0;
            parent->state = RUNNABLE;
            trace_emit(EV_WAKE, parent->pid);
            wait_child(parent);
        }
    }
}

// Keep the program break below page 384. The upper arena belongs to
// anonymous mappings, with a separate unmapped guard under the stack.
static long resize(Image *im, uint64_t *a) {
    enum { ARENA = 384, LIMIT = STACK_PAGE - 1 };
    uint64_t addr = a[0], bytes = a[1];
    unsigned lo, hi;
    int release = 0;
    if (a[8] == SYS_BRK) {
        if (!addr)
            return im->brk;
        if (addr < USER_TEXT_BASE + im->vm.layout.end || addr > USER_TEXT_BASE + ARENA * PAGE)
            return -1;
        lo = (im->brk - USER_TEXT_BASE + PAGE - 1) / PAGE;
        hi = (addr - USER_TEXT_BASE + PAGE - 1) / PAGE;
        if (hi < lo) {
            unsigned tmp = lo;
            lo = hi;
            hi = tmp;
            release = 1;
        }
        im->brk = addr;
    } else {
        if (!bytes || bytes > (LIMIT - ARENA) * PAGE || addr % PAGE)
            return -1;
        unsigned n = (bytes + PAGE - 1) / PAGE;
        release = a[8] == SYS_MUNMAP;
        if (release && !addr)
            return -1;
        if (addr && (addr < USER_TEXT_BASE + ARENA * PAGE ||
                     addr > USER_TEXT_BASE + (LIMIT - n) * PAGE))
            return -1;
        lo = addr ? (addr - USER_TEXT_BASE) / PAGE : ARENA;
        for (;; lo++) {
            if (lo + n > LIMIT)
                return -1;
            unsigned i = 0;
            while (i < n && !!im->vm.layout.perm[lo + i] == release)
                i++;
            if (i == n)
                break;
            if (addr)
                return -1;
        }
        hi = lo + n;
    }
    for (unsigned i = lo; i < hi; i++)
        if (release)
            space_page(&im->vm, i, 0);
        else
            im->vm.layout.perm[i] = RW_;
    space_sync();
    return a[8] == SYS_MMAP ? (long)(USER_TEXT_BASE + lo * PAGE) : 0;
}
void terminate_proc(proc_t *p) {
    // A remote CPU may still be using the address space. Its next trap
    // consumes the request before running the interrupted syscall.
    if (p->state == RUNNING && p != current) {
        image(p)->killed = 1;
        return;
    }
    p->exit_status = -1;
    p->state = ZOMBIE;
    trace_emit(EV_EXIT, p->pid);
}
static void syscall(proc_t *p) {
    Image *im = image(p);
    uint64_t *x = im->regs.x;
    if (x[8] == SYS_GAME) {
        GameInfo *info = user_range(p, x[0], sizeof(GameInfo), 1);
        x[0] = (same(p->name, "doom") || same(p->name, "wadtest"))
                   ? game_map(p->pid, &im->vm, info)
                   : -1;
        return;
    }
    if (x[8] == SYS_MEMSTAT) {
        x[0] = x[0] ? cow_copies : free_pages();
        return;
    }
    if (x[8] >= SYS_EVENT) {
        x[0] = window_service(p, x);
        return;
    }
    switch (x[8]) {
    case SYS_NET:
        x[0] = net_call(x);
        return;
    case SYS_EXIT:
        p->exit_status = x[0];
        p->state = ZOMBIE;
        trace_emit(EV_EXIT, p->pid);
        return;
    case SYS_GETARGS: {
        Command *line = user_range(p, x[0], sizeof *line, 1);
        if (!line)
            break;
        *line = im->args;
        x[0] = 0;
        return;
    }
    case SYS_TIME:
        x[0] = millis();
        return;
    case SYS_KILL: {
        proc_t *target = proc_find_by_pid(x[0]);
        if (!target || target->state == ZOMBIE)
            break;
        terminate_proc(target);
        x[0] = 0;
        return;
    }
    case SYS_GETPID:
        x[0] = p->pid;
        return;
    case SYS_MMAP:
    case SYS_MUNMAP:
    case SYS_BRK:
        x[0] = resize(im, x);
        return;
    case SYS_MKDIR:
    case SYS_UNLINK:
    case SYS_RENAME:
    case SYS_CHMOD:
    case SYS_CHDIR:
    case SYS_GETCWD:
    case SYS_PIPE:
    case SYS_DUP2:
    case SYS_OPEN:
    case SYS_CLOSE:
    case SYS_STAT:
    case SYS_SEEK:
    case SYS_READDIR:
    case SYS_READ:
    case SYS_WRITE: {
        long result = file_call(p, x);
        if (result == RETRY_IO) {
            // No bytes were consumed. Retry the SVC with its original arguments
            // after a timer wake, allowing the other endpoint to make progress.
            im->regs.pc -= 4;
            p->state = SLEEPING;
            p->wake_tick = ticks + 1;
            trace_emit(EV_SLEEP, p->pid);
        } else
            x[0] = result;
    }
        return;
    case SYS_FORK: {
        if (owns_game(p->pid))
            break;
        proc_t *child = allocate();
        if (!child)
            break;
        files_fork(p, child);
        Image *dest = image(child);
        dest->regs = im->regs;
        dest->brk = im->brk;
        dest->waiting = 0;
        dest->args = im->args;
        space_init(&dest->vm, child - proc_table);
        space_share(&im->vm, &dest->vm);
        image(child)->regs.x[0] = 0;
        memcpy(child->name, p->name, sizeof p->name);
        child->parent = p;
        child->state = RUNNABLE;
        x[0] = child->pid;
        return;
    }
    case SYS_EXEC: {
        char name[16];
        for (unsigned i = 0; i < sizeof name; i++) {
            char *c = translate(im, x[0] + i, 1, 0);
            if (!c)
                break;
            if ((name[i] = *c))
                continue;
            const inode_t *bin = fs_lookup(name);
            Layout layout;
            if (!bin || bin->type != FT_BINARY || !plan_elf(bin->data, bin->size, &layout))
                break;
            game_release(p->pid);
            load(p, bin->data, &layout, name);
            return;
        }
        break;
    }
    case SYS_WAIT:
        wait_child(p);
        return;
    case SYS_YIELD:
        p->voluntary_yields++;
        p->state = RUNNABLE;
        trace_emit(EV_YIELD, p->pid);
        x[0] = 0;
        return;
    case SYS_SLEEP:
        p->sleep_calls++;
        p->wake_tick = ticks + x[0];
        p->state = SLEEPING;
        trace_emit(EV_SLEEP, p->pid);
        x[0] = 0;
        return;
    }
    x[0] = -1;
}

static void on_tick(void) {
    if (!cpu_id()) {
        active_sched->on_periodic();
        for (int i = 0; i < NPROC; i++) {
            proc_t *p = &proc_table[i];
            if (p->state == SLEEPING && !image(p)->waiting && ticks >= p->wake_tick) {
                p->state = RUNNABLE;
                trace_emit(EV_WAKE, p->pid);
            }
        }
    }
    if (current && current->state == RUNNING) {
        current->cpu_ticks++;
        if (active_sched->should_preempt(current)) {
            current->involuntary_preempts++;
            current->state = RUNNABLE;
            trace_emit(EV_PREEMPT, current->pid);
        }
    }
}

static void dispatch(void) {
    queue_select();
    if (!measuring)
        current = server_ready();
    // A NULL pick can also mean end of sweep. Retry once before idling.
    for (int i = 0; i < 2 && !current; i++) {
        int k = sched_policy_index(active_sched);
        uint64_t start = READ(cntvct_el0);
        if (measuring) {
            Sample *stats = bench_cpu();
            uint64_t before = sample_cycles();
            current = active_sched->pick_next();
            uint64_t cost = sample_cycles() - before;
            // Keep idle scans separate so sleep-heavy jobs cannot hide
            // the cost of a pick that actually dispatched a process.
            stats->calls++;
            stats->cycles += cost;
            if (current) {
                stats->hits++;
                stats->hit_cycles += cost;
            }
        } else {
            current = active_sched->pick_next();
        }
        sched_cycles_total[k] += READ(cntvct_el0) - start;
        sched_decisions_total[k]++;
    }
    if (!current)
        return;
    note_dispatch(current->pid);
    sched_total_decisions++;
    current->state = RUNNING;
    current->burst_start_tick = ticks;
    if (!current->first_run_tick)
        current->first_run_tick = ticks;
    trace_emit(EV_RUN, current->pid);
}
static char line[80];
void console_key(int c) {
    static unsigned n;
    if (c == 13 || c == 10) {
        out_puts("$ ");
        out_puts(line);
        out_putc('\n');
        shell_exec_command(line);
        n = 0;
    } else if (c == 8 || c == 127) {
        if (n)
            n--;
    } else if (c >= 32 && c < 127 && n < sizeof(line) - 1)
        line[n++] = c;
    line[n] = 0;
}
const char *shell_current_input(void) {
    return line;
}

static void service(void) {
    static uint64_t sent;
    desktop();
    int c;
    while ((c = uart_getc()) >= 0) {
        // Serial form feed is a display fence for headless clients. Leave
        // keyboard focus, command history and document contents untouched.
        if (c == 12) {
            input_poll();
            server_fence();
        } else
            console_key(c);
    }
    if (sent > output_ring.head || sent < output_ring.tail)
        sent = output_ring.tail;
    while (sent < output_ring.head)
        uart_putc(output_ring.buf[sent++ % output_ring.cap]);
}

void boot(void) {
    uart_puts("ARM64 EL1 online\n");
    board_init();
    memory_init();
    start_cores();
    KASSERT(free_pages() >= NPROC * 512, "user frame budget");
    io_init();
    fs_init();
    KASSERT(!translate(images, 0x40080000, 1, 0) && !translate(images, STACK + 4095, 4, 1),
            "user bounds");
    uart_puts("MMU bounds OK\n");
    mount_disk();
    net_init();
    desktop_init();
    out_puts("ARM64 Operating System  /  ");
    out_putdec(cpu_count);
    out_puts(cpu_count == 1 ? " CPU online\n\n" : " CPUs online\n\n");
    out_puts("  write main.c int main(){return 6*7;}\n");
    out_puts("  c4 main.c       Compile and run your first program\n\n");
    out_puts("  ping 10.0.2.2   Reach the virtual gateway\n");
    out_puts("  run spin 2      Watch two workers in Tasks\n");
    out_puts("  ps              Find process IDs for kill <pid>\n\n");
    out_puts("Shell ready. Type help for commands.\n");
    start_scheduling();
    schedule_cpu();
}
void schedule_cpu(void) {
    acquire_kernel();
    for (;;) {
        if (!current)
            dispatch();
        if (current) {
            space_activate(&image(current)->vm);
            release_kernel();
            int interrupt = enter(&image(current)->regs);
            space_activate(NULL);
            acquire_kernel();
            if (image(current)->killed)
                terminate_proc(current);
            else if (!interrupt) {
                if ((READ(esr_el1) >> 26) == 0x15)
                    syscall(current);
                else if (!((READ(esr_el1) >> 26) == 0x24 &&
                           READ(far_el1) - USER_TEXT_BASE < USER_SIZE &&
                           space_touch(&image(current)->vm,
                                       (READ(far_el1) - USER_TEXT_BASE) / PAGE,
                                       READ(esr_el1) & 64))) {
                    uart_puts("EL0 fault ");
                    uart_puthex64(READ(esr_el1));
                    uart_puthex64(READ(elr_el1));
                    uart_putc('\n');
                    out_puts("Process fault in ");
                    out_puts(current->name);
                    out_puts(". Reopen from the taskbar.\n");
                    current->exit_status = -1;
                    current->state = ZOMBIE;
                    trace_emit(EV_EXIT, current->pid);
                }
            }
        } else {
            release_kernel();
            __asm__ volatile("wfi");
            acquire_kernel();
        }
        // IRQs are masked in EL1. WFI wakes on a pending PPI even while masked.
        if (timer_irq()) {
            on_tick();
            if (!cpu_id())
                service();
        }
        if (current && current->state != RUNNING) {
            current->last_burst = ticks - current->burst_start_tick;
            current->burst_sum += current->last_burst;
            current->burst_count++;
            active_sched->on_burst_end(current);
            current = NULL;
        }
        reap();
        if (measuring)
            bench_check();
    }
}

int run_program(const char *name, const char *args) {
    const inode_t *f = fs_lookup(name);
    if (!f || f->type != FT_BINARY)
        return 0;
    unsigned n = strlen(name), m = strlen(args);
    if (n + m + 2 > sizeof(Command))
        return 0;
    proc_t *p = proc_exec_static(f->data, f->size, USER_TEXT_BASE, name);
    if (!p)
        return 0;
    Command *c = &image(p)->args;
    c->text[n] = ' ';
    memcpy(c->text + n + 1, args, m + 1);
    return p->pid;
}
