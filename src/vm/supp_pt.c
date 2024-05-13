#include <stdio.h>
#include <debug.h>
#include <hash.h>
#include "threads/palloc.h"
#include "threads/malloc.h"
#include "vm/page.h"
#include "vm/supp_pt.h"

unsigned page_hash(const struct hash_elem *elem, void *aux UNUSED) {
  const struct page *p = hash_entry (elem, struct page, hash_elem);
  return hash_bytes (&p->vaddr, sizeof p->vaddr);
}

bool page_less(const struct hash_elem *a_elem, const struct hash_elem *b_elem, void *aux UNUSED) {
  const struct page *a = hash_entry (a_elem, struct page, hash_elem);
  const struct page *b = hash_entry (b_elem, struct page, hash_elem);

  return a->vaddr < b->vaddr;
}

void init_supp_pt(struct supp_pt *supp_pt) {
    hash_init(&supp_pt->hash_table, page_hash, page_less, NULL);
}

void supp_pt_insert(struct supp_pt *supp_pt, void *vaddr) {
    struct page *p = malloc(sizeof *p);
    p->vaddr = vaddr;
    p->status = PAGE_FRAME;
    hash_insert(&supp_pt->hash_table, &p->hash_elem);
    // Insert into frame table
    // use pagedir to go from vaddr to paddr
}

void supp_pt_access_mem(struct supp_pt *supp_pt, void *vaddr) {
    struct page p;
    p.vaddr = vaddr;

    if (hash_find(&supp_pt->hash_table, &p.hash_elem)) {
        // Get paddr from vaddr
        // Search frame table for frame. If it exists and hasnt been allocated yet, allocate it.
    }
    else {
        // Page fault
    }
}

void supp_pt_free_pages(struct supp_pt *supp_pt) {
    // For each page in supp_pt
    // Access frame from paddr
    // If frame is allocated, deallocate the memory and mark it as such
    // Free memory for each page struct using hash_clear and an action function
}