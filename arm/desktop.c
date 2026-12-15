#include "draw.h"
#include "virtio.h"
static int online;
void desktop_init(void) {
    online = display_init();
    if (!online)
        return;
    devices();
    box(0, 0, W, H, 0x193650);
    text(80, 80, "ARM64  /  Display online", 0xffffff, BOLD);
    text(80, 110, "abcdefghijklmnopqrstuvwxyz  1234567890", 0x5cded0, MONO);
    present();
    uart_puts("Desktop ready\n");
}
void key(int c) {
    console_key(c);
}
void pointer(int x, int y, int down) {
    box(x, y, 16, 16, down ? 0xfabc35 : 0xffffff);
    present();
    uart_puts("pointer\n");
}
void desktop(void) {
    if (online)
        input_poll();
}
