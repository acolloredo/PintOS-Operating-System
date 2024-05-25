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
    hash_insert(&frame_table->hash_table, &frame->hash_elem);
    counter++;
  }
  // printf("NUM FRAMES FILLED %d\n", counter);
}

struct frame *find_frame(void){
  struct frame *output = NULL;
  struct hash_iterator i;

  hash_first(&i, &frame_table->hash_table);
  while (hash_next(&i)){
    struct frame *frame = hash_entry(hash_cur(&i), struct frame, hash_elem);
    if (frame->allocated == false){
      output = frame;
      break;
    }
  }

  return output;
}

void *frame_table_insert(void *page_num, bool writeable){
  frame_table_lock_acquire();

  struct frame *found_frame = find_frame();
  if (found_frame == NULL){
    // Do eviction policy here
    // Pick a frame and move it to swap
    // Assign this page to that frame
    printf("RAN OUT OF FRAMES\n");
    found_frame = evict_frame();

    if (found_frame == NULL) {
      printf("RAN OUT OF SWAP SPACE\n");
      frame_table_lock_release();
      call_exit();
    }
  }

  found_frame->allocated = true;
  found_frame->page_num = page_num;
  found_frame->writeable = writeable;
  found_frame->thread_owner = thread_current();
  void *output_paddr = found_frame->paddr;

  frame_table_lock_release();
  return output_paddr;
}

struct frame *evict_frame(void) {
  // Think of some efficient way to pick a frame, for now just pick first in hash iteration
  struct frame *victim = NULL;
  struct hash_iterator i;
  struct lock *victim_lock;

  hash_first(&i, &frame_table->hash_table);
  while (hash_next(&i)){
    struct frame *frame = hash_entry(hash_cur(&i), struct frame, hash_elem);
    // For now, simply the first frame we find gets evicted.
    victim = frame;
    victim_lock = &victim->thread_owner->supp_pt.supp_lock;
    // Try acquire the lock of the victims owners supp_pt
    if (!lock_try_acquire(victim_lock) && victim->thread_owner != thread_current()) {
      continue;
    }
    // If evicting your own page, do not acquire lock
    else if (victim->thread_owner == thread_current()){
      break;
    }
    lock_acquire(victim_lock);
    break;
  }
  // Write the data from victim to swap in chunks of 512
  int slot_id = swap_table_write_into(victim->paddr);

  // Find the corresponding page in the supp_pt of the owner
  struct page *page = find_page_from_page_num(&victim->thread_owner->supp_pt, victim->page_num);
  if (!page) {
    // PAGE NOT FOUND IN OWNERS SUPP_PT
    // Release the lock if you acquired it
    if (victim->thread_owner != thread_current()) {
      lock_release(victim_lock);
    }

    return NULL;
  }

  // Tell frame owner that the page is now stored in SWAP
  // Tell it the slot id
  page->status = PAGE_SWAP;
  page->slot_id = slot_id;

  // Remove this page from their pagedir
  pagedir_clear_page(victim->thread_owner->pagedir, page->page_num);

  // Release the lock if you acquired it
  if (victim->thread_owner != thread_current()) {
    lock_release(victim_lock);
  }

  // Set this frame to be unallocated and with no owner
  victim->allocated = false;
  victim->thread_owner = NULL;

  return victim;
}

void frame_table_init(void) {
    frame_table = malloc(sizeof *frame_table);
    hash_init(&frame_table->hash_table, frame_hash, frame_less, NULL);
    lock_init(&frame_table->hash_table_lock);
    frame_table->frames_filled = false;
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