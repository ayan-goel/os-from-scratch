#pragma once
#include "fs.h"
#define SLOTS 8
#define MAX_TEXT 2000
#define INODES 64
extern inode_t documents[INODES];
void mount_disk(void);
const char *disk_error(void);
const char *save(const char *name, const char *text, unsigned length);
#include "runtime.h"
uint32_t version_of(int slot);
