#pragma once
#include "fs.h"
#define SLOTS 8
#define MAX_TEXT 2000
extern inode_t documents[SLOTS];
void mount_disk(void);
const char *disk_error(void);
const char *save(const char *name, const char *text, unsigned length);
int same(const char *a, const char *b);
