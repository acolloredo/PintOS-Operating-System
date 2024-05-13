#ifndef VM_FRAME_H
#define VM_FRAME_H

#include <stdio.h>
#include <hash.h>

struct frame {
    uintptr_t *paddr;          /** Physical Address of the frame. */

    bool allocated;            /** Has memory for this frame been allocated? */

    struct hash_elem hash_elem;
};


#endif /**< vm/frame.h */