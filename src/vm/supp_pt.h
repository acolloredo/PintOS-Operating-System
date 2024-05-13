#ifndef VM_SUPPPT_H
#define VM_SUPPPT_H

#include <stdio.h>
#include <debug.h>
#include <hash.h>

enum page_status
  {
    PAGE_FRAME,     /**< Page in a frame. */
    PAGE_SWAP,     /**< Page in a swap frame. */
    PAGE_FILE      /**< Page in a file. */
  };

struct page {
    enum page_status status;    /** Where is this page stored. */

    const void *vaddr;          /** Virtual Address of page. */

    struct hash_elem hash_elem;     /** For hash table*/
};

struct supp_pt {
    struct hash hash_table;
};

void init_supp_pt(struct supp_pt *supp_pt);
void supp_pt_insert(struct supp_pt *supp_pt, void *vaddr);
void supp_pt_access_mem(struct supp_pt *supp_pt, void *vaddr);
void supp_pt_free_pages(struct supp_pt *supp_pt);

#endif /**< vm/supp_pt.h */