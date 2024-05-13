#ifndef VM_PAGE_H
#define VM_PAGE_H

#include <stdio.h>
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

#endif /**< vm/page.h */