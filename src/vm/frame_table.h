#ifndef VM_FRAME_TABLE_H
#define VM_FRAME_TABLE_H

#include <stdio.h>
#include <debug.h>
#include <hash.h>

struct frame_table {
    struct hash hash_table;
};

void init_frame_table(struct frame_table *frame_table);

#endif /**< vm/frame_table.h */