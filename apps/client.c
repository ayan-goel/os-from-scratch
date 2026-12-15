#include "client.h"
Color canvas[H][W];
static uint64_t clock_ms;
uint64_t millis(void) {
    return clock_ms;
}
__attribute__((section(".text.boot"))) void _start(void) {
    Messages events;
    for (;;) {
        long result = invoke(SYS_EVENT, (long)&events, 0, 0);
        if (result < 0)
            invoke(SYS_EXIT, 1, 0, 0);
        if (!result)
            continue;
        clock_ms = events.now;
        render(&events);
        invoke(SYS_FRAME, (long)canvas, 0, 0);
    }
}
