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
#include "abi.h"
#define CAPACITY 16320
int resolve(int cwd, const char *path);
int describe(int id, FileInfo *out);
int list_entry(int dir, int index, FileInfo *out);
int create_node(int cwd, const char *path, unsigned mode);
int move_node(int cwd, const char *from, const char *to);
int remove_node(int id);
int change_mode(int id, unsigned mode);
int write_node(int id, const void *buf, unsigned size);
int allowed(int id, unsigned flags);
int current_path(int id, char *out);
int file_busy(int id);
