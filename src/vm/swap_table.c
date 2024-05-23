#include "vm/swap_table.h"

#include "threads/malloc.h"
#include "userprog/syscall.h"

unsigned slot_hash(const struct hash_elem *elem, void *aux UNUSED);
bool slot_less(const struct hash_elem *a_elem, const struct hash_elem *b_elem, void *aux UNUSED);

unsigned slot_hash(const struct hash_elem *elem, void *aux UNUSED){
  const struct swap_slot *swap_slot = hash_entry (elem, struct swap_slot, hash_elem);
  return hash_bytes(&swap_slot->slot_id, sizeof swap_slot->slot_id);
}

bool slot_less(const struct hash_elem *a_elem, const struct hash_elem *b_elem, void *aux UNUSED){
  const struct swap_slot *a_slot = hash_entry (a_elem, struct swap_slot, hash_elem);
  const struct swap_slot *b_slot = hash_entry (b_elem, struct swap_slot, hash_elem);

  return a_slot->slot_id < b_slot->slot_id;
}

void swap_table_init(void){
  // printf("HERE HERE HERE\n");
  swap_table = malloc(sizeof *swap_table);
  if (swap_table == NULL){
    printf("NO MORE MALLOC SPACE\n");
    call_exit();
  }
  swap_table->block_device = block_get_role(BLOCK_SWAP);
  if (swap_table->block_device == NULL){
    printf("NO SWAP DRIVER\n");
    call_exit();
  }
  swap_table->block_size = block_size(swap_table->block_device);
  hash_init(&swap_table->hash_table, slot_hash, slot_less, NULL);
  for (int id = 0; id < swap_table->block_size/8; id++){
    // printf("ID %d\n", id);
    struct swap_slot *slot = malloc(sizeof *slot);
    slot->slot_id = id;
    slot->starting_sector = id*8;
    slot->allocated = false;
    hash_insert(&swap_table->hash_table, &slot->hash_elem);
  }
  // printf("block size %d\n", swap_table->block_size);
}

// 8 blocks in a page
// so create all the page sized blocks (swap slot) in the page table and have them "unallocated"
// then behavior similar to frame table
// when you want to insert into swap, you get a swap slot that is unallocated and read into it
// if there aren't any slots available, panic

// swap_table_write_into (paddr)
// find a slot available
// iterate through the buffer 8 times, and write from the slot sector ... sector+8

// SUPP PT SHOULD BE LOCKED HERE

// void swap_table_write_into(){}

// swap_table_read_from (swap id)
// find the slot specified
// IN FRAME TABLE, lock down the frame
// iterate thorugh the buffer 8 times, and write from the sector...sector+8 into buffer

// IF SWAP IS FULL, PANIC