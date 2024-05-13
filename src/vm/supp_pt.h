#ifndef VM_SUPPPT_H
#define VM_SUPPPT_H

#include <stdio.h>
#include <debug.h>
#include <hash.h>

struct supp_pt {
    struct hash hash_table;
};

void init_supp_pt(struct supp_pt *supp_pt);
void supp_pt_insert(struct supp_pt *supp_pt, void *vaddr);
void supp_pt_access_mem(struct supp_pt *supp_pt, void *vaddr);
void supp_pt_free_pages(struct supp_pt *supp_pt);

#endif /**< vm/supp_pt.h */