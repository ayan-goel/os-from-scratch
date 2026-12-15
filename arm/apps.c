#include "io.h"
#include "server.h"
#include "shell.h"
#include "ui.h"
#include "virtio.h"

void paint(int app, int x, int y) {
    if (app == SNAKE)
        draw_snake(x, y);
    if (app == TASKS)
        draw_tasks(x, y);
    if (app == TERMINAL)
        server_paint(app, x, y);
    if (app == FILES)
        draw_files(x, y);
    if (app == EDITOR)
        draw_editor(x, y);
}
void click(int app, int x, int y) {
    if (app == TASKS)
        task_click(x, y);
    if (app == FILES || app == EDITOR)
        doc_click(app, x, y);
}
void type(int app, int c) {
    if (app == SNAKE)
        snake_key(c);
    if (app == TASKS && (c == UP || c == DOWN))
        task_page(c == UP ? -5 : 5);
    if (app == TERMINAL)
        server_input(app, c, 0, 0);
    if (app == EDITOR)
        edit_key(c);
}
int update(int focus, uint64_t now) {
    static uint64_t refresh;
    static uint64_t head;
    int changed = head != output_ring.head;
    head = output_ring.head;
    if (visible(TASKS) && now >= refresh) {
        refresh = now + 250;
        changed = 1;
    }
    return snake_tick(focus, now) || changed;
}
