#ifndef VM_FRAME_TABLE_H
#define VM_FRAME_TABLE_H

#include <stdio.h>
#include <debug.h>
#include <hash.h>

struct frame {
    uintptr_t *paddr;          /** Physical Address of the frame. */

    bool allocated;            /** Has memory for this frame been allocated? */

    struct hash_elem hash_elem;
};

// Where to initialize? init.c?

struct frame_table {
    struct hash hash_table;

    // How do we know the max frame count?
    // int unallocated_frames;
};

void frame_table_init(struct frame_table *frame_table);
void frame_table_insert(struct frame_table *frame_table, void *paddr);
void frame_table_check_mem(struct frame_table *frame_table, void *paddr);

#endif /**< vm/frame_table.h */