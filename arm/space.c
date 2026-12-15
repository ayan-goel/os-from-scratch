#include "space.h"
#include "memory.h"
#include "proc.h"
#define NORMAL 0x704UL
#define PXN (1UL << 53)
#define UXN (1UL << 54)
#define FRAME 0xfffff000UL
static uint64_t aliases[512] __attribute__((aligned(4096)));
static uint64_t *kernel;
void spaces_boot(uint64_t *root) {
    kernel = root;
    root[3] = (uintptr_t)aliases | 3;
}
void space_sync(void) {
    __asm__ volatile("dsb ishst; tlbi vmalle1is; dsb ish; isb" ::: "memory");
}
void space_init(Space *s, int id) {
    // The supervisor-only aliases let copyout complete wait() in a different
    // process without changing the syscall handler's translation context.
    memset(s, 0, sizeof *s);
    s->text = (unsigned char *)(0xc0000000UL + id * USER_SIZE);
    s->root[0] = kernel[0];
    s->root[1] = kernel[1];
    s->root[3] = kernel[3];
    s->root[2] = (uintptr_t)s->middle | 3;
    s->middle[0] = (uintptr_t)s->user | 3;
    aliases[id] = (uintptr_t)s->alias | 3;
}
void space_activate(Space *s) {
    WRITE(ttbr0_el1, s ? s->root : kernel);
    __asm__ volatile("isb; tlbi vmalle1; dsb ish; isb" ::: "memory");
}
void space_page(Space *s, int page, unsigned perm) {
    if (s->alias[page]) {
        page_drop((void *)(s->alias[page] & FRAME));
        s->alias[page] = s->user[page] = 0;
    }
    s->layout.perm[page] = perm;
    if (!perm)
        return;
    void *frame = page_alloc();
    // At most 64 spaces of 2 MiB fit in 256 MiB RAM, checked during boot.
    KASSERT(frame, "frame reservation");
    memset(frame, 0, PAGE);
    s->alias[page] = (uintptr_t)frame | NORMAL | PXN | UXN | 3;
    s->user[page] = (uintptr_t)frame | NORMAL | PXN | (perm == R_X ? 0xc3 : UXN | 0x43);
}
void space_destroy(Space *s) {
    if (!s->text)
        return;
    for (int i = 0; i < 512; i++)
        if (s->alias[i])
            space_page(s, i, 0);
    s->text = NULL;
    space_sync();
}
uint64_t cow_copies;
void space_share(Space *from, Space *to) {
    to->layout = from->layout;
    for (int i = 0; i < 512; i++)
        if (from->alias[i]) {
            page_ref((void *)(from->alias[i] & FRAME));
            // The read-only bit protects both the user and supervisor aliases.
            // An executable mapping never gains write access on a fault.
            from->user[i] |= 128;
            from->alias[i] |= 128;
            to->user[i] = from->user[i];
            to->alias[i] = from->alias[i];
        }
    space_sync();
}
int space_touch(Space *s, unsigned i, int write) {
    if (i >= 512 || !s->layout.perm[i] || (write && s->layout.perm[i] != RW_))
        return 0;
    if (!s->alias[i]) {
        space_page(s, i, s->layout.perm[i]);
        space_sync();
        return 1;
    }
    if (write && (s->user[i] & 128)) {
        void *old = (void *)(s->user[i] & FRAME);
        void *frame = old;
        if (references(old) > 1) {
            frame = page_alloc();
            KASSERT(frame, "COW frame budget");
            memcpy(frame, old, PAGE);
            page_drop(old);
            cow_copies++;
        }
        // Break-before-make also invalidates any stale supervisor alias.
        s->user[i] = s->alias[i] = 0;
        space_sync();
        s->user[i] = (uintptr_t)frame | NORMAL | PXN | UXN | 0x43;
        s->alias[i] = (uintptr_t)frame | NORMAL | PXN | UXN | 3;
        space_sync();
        return 1;
    }
    return 0;
}
