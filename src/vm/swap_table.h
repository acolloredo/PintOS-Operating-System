#ifndef VM_SWAP_TABLE_H
#define VM_SWAP_TABLE_H

#include <stddef.h>
#include <inttypes.h>
#include <hash.h>
#include "threads/synch.h"
#include "devices/block.h"
// typedef uint32_t block_sector_t;
// typedef uint32_t block_sector_t;

struct swap_slot {
  // hash elem
  // block sector?
  // should each slot have an ID?
  block_sector_t starting_sector; // should always be sizes of 
  int slot_id;
  bool allocated;

  struct hash_elem hash_elem;
};

struct swap_table {
  struct block *block_device;
  block_sector_t block_size; // uint32
  struct hash hash_table;
  struct lock swap_table_lock;
};

struct swap_table *swap_table;

void swap_table_init(void);
void swap_table_lock_release(void);
void swap_table_lock_acquire(void);
int swap_table_write_into(void *paddr);
struct swap_slot *find_slot(void);


#endif /**< vm/swap_table.h */