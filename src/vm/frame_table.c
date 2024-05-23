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

void *frame_table_insert_stack(void *page_num){
  frame_table_lock_acquire();

  struct frame *found_frame = find_frame();
  if (found_frame == NULL){
    printf("RAN OUT OF FRAMES\n");
    frame_table_lock_release();
    call_exit();
  }
  found_frame->allocated = true;
  found_frame->page_num = page_num;
  found_frame->writeable = true; // assuming this is writeable bc its for stack
  found_frame->thread_owner = thread_current();
  void *output_paddr = found_frame->paddr;

  frame_table_lock_release();
  return output_paddr;
}

void *frame_table_insert(void *page_num, bool writeable){
  frame_table_lock_acquire();

  // if (frame_table->frames_filled == false){
  //   fill_frames(300);
  // }
  // frame_table->frames_filled = true;

  struct frame *found_frame = find_frame();
  if (found_frame == NULL){
    printf("RAN OUT OF FRAMES\n");
    frame_table_lock_release();
    call_exit();
  }

  found_frame->allocated = true;
  found_frame->page_num = page_num;
  found_frame->writeable = writeable;
  found_frame->thread_owner = thread_current();
  void *output_paddr = found_frame->paddr;

  frame_table_lock_release();
  return output_paddr;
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