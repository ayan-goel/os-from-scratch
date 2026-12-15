#include "memory.h"
#include "program.h"

#define RAM 0x40000000UL
// The upper 64 MiB belongs to the optional WAD and exclusive game heap.
#define FRAMES 49152
static uint16_t refs[FRAMES], available[FRAMES];
static unsigned count, first;
extern char __ram_start[];
static unsigned index_of(void *p) {
    uintptr_t addr = (uintptr_t)p;
    KASSERT(addr >= RAM + first * PAGE && addr < RAM + FRAMES * PAGE && !(addr % PAGE),
            "page outside pool");
    return (addr - RAM) / PAGE;
}
unsigned free_pages(void) {
    return count;
}
void *page_alloc(void) {
    if (!count)
        return NULL;
    unsigned index = available[--count];
    KASSERT(!refs[index], "duplicate free page");
    refs[index] = 1;
    return (void *)(RAM + index * PAGE);
}
unsigned references(void *p) {
    return refs[index_of(p)];
}
void page_ref(void *p) {
    unsigned i = index_of(p);
    KASSERT(refs[i] && refs[i] < 65535, "invalid page retain");
    refs[i]++;
}
void page_drop(void *p) {
    unsigned i = index_of(p);
    KASSERT(refs[i], "double free");
    if (!--refs[i])
        available[count++] = i;
}
// A separate aligned arena allows sub-page kernel objects to share space
// without mixing their lifetime with user frames or DMA buffers.
typedef struct Block {
    unsigned size, free;
    struct Block *next;
} Block;
static uint8_t heap[256 * 1024] __attribute__((aligned(16)));
void *kmalloc(unsigned size) {
    if (!size || size > sizeof heap)
        return NULL;
    size = (size + 15) & ~15u;
    for (Block *b = (void *)heap; b; b = b->next)
        if (b->free && b->size >= size) {
            if (b->size >= size + sizeof(Block) + 16) {
                Block *tail = (void *)((char *)(b + 1) + size);
                *tail = (Block){b->size - size - sizeof(Block), 1, b->next};
                b->size = size;
                b->next = tail;
            }
            b->free = 0;
            return b + 1;
        }
    return NULL;
}
void kfree(void *p) {
    if (!p)
        return;
    Block *b = (Block *)p - 1;
    KASSERT((uintptr_t)b >= (uintptr_t)heap && (uintptr_t)b < (uintptr_t)heap + sizeof heap &&
                !b->free,
            "invalid heap block");
    b->free = 1;
    // Adjacent free blocks must coalesce so repeated spawn/exit cannot
    // permanently fragment the arena into small allocations.
    for (b = (void *)heap; b && b->next;) {
        if (b->free && b->next->free) {
            b->size += sizeof(Block) + b->next->size;
            b->next = b->next->next;
        } else
            b = b->next;
    }
}
void memory_init(void) {
    // Everything up to the linker stack includes static queues and scanout.
    first = ((uintptr_t)__ram_start - RAM + PAGE - 1) / PAGE;
    for (unsigned i = first; i < FRAMES; i++)
        available[count++] = i;
    unsigned total = count;
    while (page_alloc()) {
    }
    KASSERT(!count && !page_alloc(), "exhausted allocator");
    for (unsigned i = first; i < FRAMES; i++)
        page_drop((void *)(RAM + i * PAGE));
    void *p = page_alloc();
    page_ref(p);
    page_drop(p);
    KASSERT(references(p) == 1, "shared frame released");
    page_drop(p);
    *(Block *)heap = (Block){sizeof heap - sizeof(Block), 1, NULL};
    void *a = kmalloc(13), *b = kmalloc(4096);
    KASSERT(a && b && a != b && !(15 & (uintptr_t)a), "kernel alignment");
    kfree(a);
    kfree(b);
    a = kmalloc(sizeof heap - sizeof(Block));
    KASSERT(a && !kmalloc(1) && count == total, "memory reuse");
    kfree(a);
    uart_puts("PMM and kernel heap OK\n");
}
