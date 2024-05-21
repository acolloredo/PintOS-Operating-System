#ifndef VM_FRAME_H
#define VM_FRAME_H

#include <stdio.h>

struct frame {
    uintptr_t *paddr;          /** Physical Address of the frame. */
};


#endif /**< vm/frame.h */