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

struct frame_table {
    struct hash hash_table;

    // How do we know the max frame count?
    // int max_frame_count;
};

void init_frame_table(struct frame_table *frame_table);

#endif /**< vm/frame_table.h */