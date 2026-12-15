#pragma once
#include "defs.h"
void memory_init(void);
void *page_alloc(void);
void page_ref(void *p);
void page_drop(void *p);
unsigned references(void *p);
unsigned free_pages(void);
void *kmalloc(unsigned size);
void kfree(void *p);
