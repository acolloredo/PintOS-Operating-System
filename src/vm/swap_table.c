#include "vm/swap_table.h"

#include "threads/malloc.h"
#include "userprog/syscall.h"

unsigned slot_hash(const struct hash_elem *elem, void *aux UNUSED);
bool slot_less(const struct hash_elem *a_elem, const struct hash_elem *b_elem, void *aux UNUSED);
void swap_table_lock_release(void);
void swap_table_lock_acquire(void);
struct swap_slot *find_slot(void);

unsigned slot_hash(const struct hash_elem *elem, void *aux UNUSED){
  const struct swap_slot *swap_slot = hash_entry (elem, struct swap_slot, hash_elem);
  return hash_bytes(&swap_slot->slot_id, sizeof swap_slot->slot_id);
}

bool slot_less(const struct hash_elem *a_elem, const struct hash_elem *b_elem, void *aux UNUSED){
  const struct swap_slot *a_slot = hash_entry (a_elem, struct swap_slot, hash_elem);
  const struct swap_slot *b_slot = hash_entry (b_elem, struct swap_slot, hash_elem);

  return a_slot->slot_id < b_slot->slot_id;
}

void swap_table_lock_acquire(void){
  lock_acquire(&swap_table->swap_table_lock);
}

void swap_table_lock_release(void){
  lock_release(&swap_table->swap_table_lock);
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
  lock_init(&swap_table->swap_table_lock);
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

struct swap_slot *find_slot(void){
  struct swap_slot *output = NULL;
  struct hash_iterator i;

  hash_first(&i, &swap_table->hash_table);
  while (hash_next(&i)){
    struct swap_slot *slot = hash_entry (hash_cur(&i), struct swap_slot, hash_elem);
    if (slot->allocated == false){
      output = slot;
      break;
    }
  }

  return output;
}

// DOESN'T CHECK IF SWAP DOESN'T EXIST
struct swap_slot *find_slot_id(int slot_id){
  struct swap_slot hash_find_slot;
  hash_find_slot.slot_id = slot_id;
  struct hash_elem *found_elem = hash_find(&swap_table->hash_table, &hash_find_slot.hash_elem);
  struct swap_slot *swap_slot = hash_entry(found_elem, struct swap_slot, hash_elem);
  return swap_slot;
}

// SUPP PT SHOULD BE LOCKED HERE (or do we lock the page instead)
// frame table is writing into this
int swap_table_write_into(void *paddr){
  swap_table_lock_acquire();

  struct swap_slot *swap_slot = find_slot();
  if (swap_slot == NULL){
    PANIC("RAN OUT OF SWAP");
  }
  for (int i = 0; i < 8; i++){
    // block_write(swap_table->block_device, swap_slot->slot_id+i, paddr+(512*i));
    block_write(swap_table->block_device, swap_slot->starting_sector+i, paddr+(512*i));
    // printf("BLOCK WRITE\n");
  }
  int output_id = swap_slot->slot_id;

  swap_table_lock_release();

  return output_id;
}

// SUPP PT SHOULD BE LOCKED HERE
// page table writes into this
// swap_table_read_from (swap id)
// find the slot specified
// IN FRAME TABLE, lock down the frame
// iterate thorugh the buffer 8 times, and write from the sector...sector+8 into buffer
// this clears up a slot, so mark it unallocated
void swap_table_read_from(int slot_id, void *paddr){
  swap_table_lock_acquire();

  struct swap_slot *slot = find_slot_id(slot_id);
  printf("slot slot id: %d starting sector: %d allocated: %d\n", slot->slot_id, slot->starting_sector, slot->allocated);
  for (int i = 0; i < 8; i++){
    // block_read(swap_table->block_device, slot->starting_sector+i, paddr+(512*i));
    block_read(swap_table->block_device, slot->starting_sector+i, paddr);
  }

  swap_table_lock_release();
}

// IF SWAP IS FULL, PANIC