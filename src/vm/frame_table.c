#include <stdio.h>
#include <debug.h>
#include <hash.h>
#include "threads/palloc.h"
#include "threads/malloc.h"
#include "vm/frame_table.h"
#include "userprog/syscall.h"
#include "threads/palloc.h"
#include "threads/palloc.h"
#include "userprog/pagedir.h"
#include "threads/thread.h"
#include "threads/vaddr.h"
#include "random.h"
#include "vm/supp_pt.h"
#include "vm/swap_table.h"

void frame_table_lock_acquire(void);
void frame_table_lock_release(void);
void fill_frames(int num_frames);
struct frame *find_frame(void);

unsigned frame_hash(const struct hash_elem *elem, void *aux UNUSED);
bool frame_less(const struct hash_elem *a_elem, const struct hash_elem *b_elem, void *aux UNUSED);

unsigned frame_hash(const struct hash_elem *elem, void *aux UNUSED) {
  const struct frame *f = hash_entry (elem, struct frame, hash_elem);
  return hash_bytes (&f->paddr, sizeof f->paddr);
}

bool frame_less(const struct hash_elem *a_elem, const struct hash_elem *b_elem, void *aux UNUSED) {
  const struct frame *a = hash_entry (a_elem, struct frame, hash_elem);
  const struct frame *b = hash_entry (b_elem, struct frame, hash_elem);

  return a->paddr < b->paddr;
}

void frame_table_lock_acquire(void){
  lock_acquire(&frame_table->hash_table_lock);
}

void frame_table_lock_release(void){
  lock_release(&frame_table->hash_table_lock);
}

void fill_frames(int num_frames){
  void *phys_addr = NULL;
  // enum intr_level old_level = intr_disable();
  int counter = 0;
  while ((phys_addr = palloc_get_page(PAL_USER)) != NULL && counter < num_frames){
    struct frame *frame = malloc(sizeof *frame);
    frame->allocated = false;
    frame->paddr = phys_addr;
    frame->page_num = -1;
    frame->writeable = NULL;
    frame->thread_owner = NULL;
    // frame->park = false;
    hash_insert(&frame_table->hash_table, &frame->hash_elem);
    counter++;
  }
  frame_table->num_frames = counter;
  // printf("NUM FRAMES FILLED %d\n", counter);
}

struct frame *find_frame(void){
  struct frame *output = NULL;
  struct hash_iterator i;

  hash_first(&i, &frame_table->hash_table);
  while (hash_next(&i)){
    struct frame *frame = hash_entry(hash_cur(&i), struct frame, hash_elem);
    if (frame->allocated == false){ //  && frame->park == false
      output = frame;
      break;
    }
  }

  return output;
}

struct frame *find_frame_index(int index){
  struct frame *output = NULL;
  struct hash_iterator i;

  hash_first(&i, &frame_table->hash_table);
  int counter = 0;
  while (hash_next(&i) && counter < index+1){
    output = hash_entry(hash_cur(&i), struct frame, hash_elem);
    counter++;
  }

  return output;
}

/*
  find a random frame to evict (can't be its own)
  try_acquire on that frame's supp pt until you acquire one

  pagedir_clear_page on that frame's page num on that thread's pagedir
  then do swap_table_write_into
  then set into the supp pt the swap id and that its in PAGE_SWAP
  then save that frame to the found_frame
  unlock supp pt
*/
struct frame *evict_frame(void){
  int random_int = random_ulong()%frame_table->num_frames;
  struct frame *frame = find_frame_index(random_int);
  struct lock supp_pt_lock = frame->thread_owner->supp_pt.supp_lock;
  while (frame->thread_owner != thread_current() && lock_try_acquire(&supp_pt_lock) == false){
    random_int = random_ulong()%frame_table->num_frames;
    frame = find_frame_index(random_int);
    supp_pt_lock = frame->thread_owner->supp_pt.supp_lock;
  }

  // struct frame *frame = NULL;
  // struct hash_iterator i;
  // hash_first(&i, &frame_table->hash_table);
  // while (hash_next(&i)){
  //   frame = hash_entry(hash_cur(&i), struct frame, hash_elem);
  //   if ((frame->thread_owner != thread_current() && lock_try_acquire(&frame->thread_owner->supp_pt.supp_lock) == false) ||)
  // }

  // print_frame_table(false);
  // at this point, frame has been found
  pagedir_clear_page(frame->thread_owner->pagedir, frame->page_num);
  // hex_dump(0, frame->paddr, 200, true);
  // hex_dump(0, f->esp, 20, true);
  int slot_id = swap_table_write_into(frame->paddr);
  // memset(frame->paddr, 0, 4096);
  // hex_dump(0, frame->paddr, 200, true);
  // swap_table_read_from(slot_id, buffer);
  // swap_table_read_from(slot_id, frame->paddr);
  // hex_dump(0, frame->paddr, 200, true);
  printf("frame paddr: %d page num: %d allocated: %d writeable: %d\n", frame->paddr, frame->page_num, frame->allocated, frame->writeable);
  struct page *page_to_evict = supp_pt_find_page(&frame->thread_owner->supp_pt, frame->page_num);
  page_to_evict->status = PAGE_SWAP;
  page_to_evict->swap_slot_id = slot_id;
  frame->allocated = false;
  if (frame->thread_owner != thread_current()){
    lock_release(&supp_pt_lock);
  }
  return frame;
}

// void *frame_table_insert_stack(void *page_num){
//   frame_table_lock_acquire();
//   struct frame *found_frame = find_frame();
//   if (found_frame == NULL){
//     printf("RAN OUT OF FRAMES\n");
//     frame_table_lock_release();
//     call_exit();
//   }
//   found_frame->allocated = true;
//   found_frame->page_num = page_num;
//   found_frame->writeable = true; // assuming this is writeable bc its for stack
//   found_frame->thread_owner = thread_current();
//   void *output_paddr = found_frame->paddr;
//   frame_table_lock_release();
//   return output_paddr;
// }

void *frame_table_insert(void *page_num, bool writeable){
  frame_table_lock_acquire();

  // if (frame_table->frames_filled == false){
  //   fill_frames(2); // TODO SHOULD BE 300
  // }
  // frame_table->frames_filled = true;

  struct frame *found_frame = find_frame();
  if (found_frame == NULL){
    // print_frame_table(true);
    // printf("RAN OUT OF FRAMES OR ARE ALL PARKED\n");
    // DO SWAP HERE
    // found_frame = evict_frame();
    
    frame_table_lock_release();
    call_exit();
  }

  found_frame->allocated = true;
  found_frame->page_num = page_num;
  found_frame->writeable = writeable;
  found_frame->thread_owner = thread_current();
  // found_frame->park = park;
  void *output_paddr = found_frame->paddr;
  // printf("INPUT PAGE NUM %d\n", page_num);
  // printf("frame paddr: %d page num: %d allocated: %d writeable: %d\n", found_frame->paddr, found_frame->page_num, found_frame->allocated, found_frame->writeable);

  frame_table_lock_release();
  return output_paddr;
}

void frame_table_release_park(void *paddr){
  frame_table_lock_acquire();
  struct frame frame;
  frame.paddr = paddr;
  struct hash_elem *elem = hash_find(&frame_table->hash_table, &frame.hash_elem);
  struct frame *found_frame = hash_entry (elem, struct frame, hash_elem);
  // found_frame->park = false;
  frame_table_lock_release();
}

void frame_table_init(void) {
    frame_table = malloc(sizeof *frame_table);
    hash_init(&frame_table->hash_table, frame_hash, frame_less, NULL);
    lock_init(&frame_table->hash_table_lock);
    frame_table->frames_filled = false;
    frame_table->num_frames = 0;
    fill_frames(1000);
} 

void print_frame_table(bool print_unallocated){
  frame_table_lock_acquire();

  struct hash_iterator i;

  hash_first(&i, &frame_table->hash_table);
  printf("FRAME TABLE START\n");
  while (hash_next(&i)){
    struct frame *frame = hash_entry(hash_cur(&i), struct frame, hash_elem);
    if ((frame->allocated == false && print_unallocated == true) || frame->allocated){
      printf("frame paddr: %d page num: %d allocated: %d writeable: %d\n", frame->paddr, frame->page_num, frame->allocated, frame->writeable);
    }
  }
  printf("FRAME TABLE END\n");

  frame_table_lock_release();
}