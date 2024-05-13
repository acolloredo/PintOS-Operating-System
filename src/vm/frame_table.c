#include <stdio.h>
#include <debug.h>
#include <hash.h>
#include "threads/palloc.h"
#include "threads/malloc.h"
#include "vm/frame_table.h"

unsigned frame_hash(const struct hash_elem *elem, void *aux UNUSED) {
  const struct frame *f = hash_entry (elem, struct frame, hash_elem);
  return hash_bytes (&f->paddr, sizeof f->paddr);
}

bool frame_less(const struct hash_elem *a_elem, const struct hash_elem *b_elem, void *aux UNUSED) {
  const struct frame *a = hash_entry (a_elem, struct frame, hash_elem);
  const struct frame *b = hash_entry (b_elem, struct frame, hash_elem);

  return a->paddr < b->paddr;
}

void init_frame_table(struct frame_table *frame_table) {
    hash_init(&frame_table->hash_table, frame_hash, frame_less, NULL);
}

void frame_table_insert(struct frame_table *frame_table, void *paddr) {
    struct frame *f = malloc(sizeof *f);
    f->paddr = paddr;
    f->allocated = false;
    hash_insert(&frame_table->hash_table, &f->hash_elem);
    // We need some sort of check for max size for eviction
}

void frame_table_check_mem(struct frame_table *frame_table, void *paddr) {
    struct frame f;
    f.paddr = paddr;

    struct hash_elem *e = hash_find(&frame_table->hash_table, &f.hash_elem);

    if (e) {
        struct frame *found = hash_entry(e, struct frame, hash_elem);
        if (!found->allocated) {
            // palloc_get_page(PAL_USER) ??
        }
    }
    else {
        // Page fault?? Not entirely sure
    }
}