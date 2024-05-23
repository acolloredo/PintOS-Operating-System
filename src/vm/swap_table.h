#ifndef VM_SWAP_TABLE_H
#define VM_SWAP_TABLE_H

#include <stddef.h>
#include <inttypes.h>
#include <hash.h>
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
  // will prob need a hash table for swap slot
  struct hash hash_table;
};

struct swap_table *swap_table;

void swap_table_init(void);


#endif /**< vm/swap_table.h */