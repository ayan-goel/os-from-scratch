#include "virtio.h"
#include "draw.h"

#define BARRIER() __asm__ volatile("dmb osh" ::: "memory")
static int configure(Queue *q, uintptr_t port, unsigned number) {
    q->port = port;
    q->number = number;
    REG(port + 0x30) = number;
    if (REG(port + 0x34) < QLEN)
        return 0;
    REG(port + 0x38) = QLEN;
    // All DMA storage lives below 4 GiB in identity-mapped guest RAM.
    REG(port + 0x80) = (uintptr_t)q->desc;
    REG(port + 0x84) = 0;
    REG(port + 0x90) = (uintptr_t)&q->avail;
    REG(port + 0x94) = 0;
    REG(port + 0xa0) = (uintptr_t)&q->used;
    REG(port + 0xa4) = 0;
    q->avail.flags = 1;
    BARRIER();
    REG(port + 0x44) = 1;
    return 1;
}
int queue_pair(Queue *q, Queue *tx, uintptr_t port, uint32_t features) {
    if (REG(port + 4) != 2)
        return 0;
    q->port = port;
    REG(port + 0x70) = 0;
    while (REG(port + 0x70)) {
    }
    REG(port + 0x70) = 3;
    REG(port + 0x14) = 1;
    if (!(REG(port + 0x10) & 1))
        return 0;
    REG(port + 0x24) = 1;
    REG(port + 0x20) = 1;
    REG(port + 0x24) = 0;
    REG(port + 0x20) = features;
    REG(port + 0x70) = 11;
    if (!(REG(port + 0x70) & 8))
        return 0;
    if (!configure(q, port, 0) || (tx && !configure(tx, port, 1)))
        return 0;
    REG(port + 0x70) = 15;
    return 1;
}
int queue_open(Queue *q, uintptr_t port, uint32_t features) {
    return queue_pair(q, NULL, port, features);
}
void submit(Queue *q, unsigned id) {
    q->avail.id[q->avail.index % QLEN] = id;
    // Publish descriptor contents before the producer index, then ring the doorbell.
    BARRIER();
    q->avail.index++;
    BARRIER();
    REG(q->port + 0x50) = q->number;
}
int completed(Queue *q) {
    if (q->seen == q->used.index)
        return -1;
    BARRIER();
    q->length = q->used.item[q->seen % QLEN].len;
    unsigned id = q->used.item[q->seen++ % QLEN].id;
    KASSERT(id < QLEN, "invalid descriptor");
    return id;
}

typedef struct {
    uint16_t type, code;
    int32_t value;
} Event;
static Queue inputs[2];
static Event events[2][QLEN];
static int count;
void devices(void) {
    for (uintptr_t port = 0xa000000; port < 0xa004000; port += 512) {
        if (REG(port) != 0x74726976)
            continue;
        if (REG(port + 8) != 18 || count == 2)
            continue;
        Queue *q = &inputs[count];
        if (!queue_open(q, port, 0))
            continue;
        for (int j = 0; j < QLEN; j++) {
            q->desc[j] = (Desc){(uintptr_t)&events[count][j], sizeof(Event), 2, 0};
            submit(q, j);
        }
        count++;
    }
    uart_puts("Input queues: ");
    uart_putdec(count);
    uart_putc('\n');
}
static void keyboard(int code, int value) {
    static int shift, ctrl;
    static const char plain[] =
        "\0\0331234567890-=\b\tqwertyuiop[]\n\0asdfghjkl;'\x60\0\\zxcvbnm,./\0*\0 ";
    static const char upper[] =
        "\0\033!@#$%^&*()_+\b\tQWERTYUIOP{}\n\0ASDFGHJKL:\"~\0|ZXCVBNM<>?\0*\0 ";
    if (code == 42 || code == 54)
        shift = value;
    if (code == 29 || code == 97)
        ctrl = value;
    if (game_key(code, value) || !value)
        return;
    if (code < (int)sizeof plain) {
        int c = (shift ? upper : plain)[code];
        if (c)
            key(ctrl ? (c & 31) : c);
    }
    if (code == 103)
        key(UP);
    if (code == 108)
        key(DOWN);
    if (code == 105)
        key(LEFT);
    if (code == 106)
        key(RIGHT);
    if (code == 111)
        key(DEL);
    if (code == 102)
        key(HOME);
    if (code == 107)
        key(END);
}
// When the board has no virtio input devices the browser acts as a
// single producer in guest RAM. It publishes only complete four-word
// records. Bound the work per tick to leave time for the focused client.
volatile struct {
    uint32_t head, tail;
    uint32_t events[256][4];
} web_input;

static void drain_web(void) {
    for (unsigned n = 0; n < 32; n++) {
        unsigned tail = web_input.tail;
        if (tail == web_input.head)
            break;
        BARRIER();
        volatile uint32_t *record = web_input.events[tail & 255];
        unsigned type = record[0], a = record[1], b = record[2], down = record[3];
        BARRIER();
        web_input.tail = tail + 1;
        if (type == 1 && a < 128)
            keyboard(a, !!b);
        if (type == 2 && a < W && b < H)
            pointer(a, b, !!down);
    }
}
void input_poll(void) {
    if (!count) {
        drain_web();
        return;
    }
    static int x = W / 2, y = H / 2, down, changed;
    for (int i = 0; i < count; i++) {
        int id;
        while ((id = completed(&inputs[i])) >= 0) {
            Event e = events[i][id];
            if (e.type == 1 && e.code < 256)
                keyboard(e.code, e.value);
            if (e.type == 1 && e.code == 272) {
                down = e.value;
                changed = 1;
            }
            if (e.type == 3 && e.code <= 1) {
                if (e.code)
                    y = e.value * (H - 1) / 32767;
                else
                    x = e.value * (W - 1) / 32767;
                changed = 1;
            }
            if (e.type == 0 && changed) {
                pointer(x, y, down);
                changed = 0;
            }
            submit(&inputs[i], id);
        }
    }
}
