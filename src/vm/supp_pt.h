#ifndef VM_SUPPPT_H
#define VM_SUPPPT_H

#include <stdio.h>
#include <debug.h>
#include <hash.h>
#include "threads/synch.h"
#include "filesys/off_t.h"
#include "devices/block.h"

enum page_status {
  PAGE_FRAME,
  PAGE_SWAP,
  PAGE_FILE,
  PAGE_ZERO
};

struct page {
  enum page_status status;

  // void *vaddr; // IS THIS NEEDED? you only need to save the page right?
  void *page_num; // should be page_round_down
  void *paddr;
  // should have sector for swap?
  block_sector_t swap_slot_id;

  struct hash_elem hash_elem;

  struct file *file;
  size_t page_read_bytes;
  size_t page_zero_bytes;
  bool writeable;
  off_t ofs;
};

struct supp_pt {
  struct hash hash_table;
  struct lock supp_lock;
  char thread_name[16]; // thread's name that owns the supp pt
};

void supp_pt_init(struct supp_pt *supp_pt);
void print_supp_pt(struct supp_pt *supp_pt);
bool supp_pt_check_mem(struct supp_pt *supp_pt, void *vaddr, void *esp);
void supp_pt_insert_file(struct supp_pt *supp_pt, void *vaddr, struct file *file, size_t page_read_bytes, size_t page_zero_bytes, bool writeable, off_t ofs);
struct page *supp_pt_find_page(struct supp_pt *supp_pt, void *page_num);
void *supp_pt_insert_stack(struct supp_pt *supp_pt, void *vaddr);

#endif /**< vm/supp_pt.h */