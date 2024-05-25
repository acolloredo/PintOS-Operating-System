#ifndef VM_FRAME_TABLE_H
#define VM_FRAME_TABLE_H

#include <stdio.h>
#include <debug.h>
#include <hash.h>
#include "threads/synch.h"

struct frame {
  void *paddr; 
  uintptr_t page_num; // should be sent by the supp_pt, pg_round_down
  bool allocated;
  bool writeable;
  struct thread *thread_owner;

  // struct thread *owner;
  bool park;

  struct hash_elem hash_elem;
};

struct frame_table {
  struct hash hash_table;
  struct lock hash_table_lock;
  bool frames_filled;
  int num_frames;
};

struct frame_table *frame_table;

void frame_table_init(void);
void *frame_table_insert(void *page_num, bool writeable, bool park);
void print_frame_table(bool print_unallocated);
void frame_table_release_park(void *paddr);

#endif /**< vm/frame_table.h */