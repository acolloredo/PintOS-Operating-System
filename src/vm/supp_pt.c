#include <stdio.h>
#include <debug.h>
#include <hash.h>
#include <string.h>
#include "threads/malloc.h"
#include "vm/supp_pt.h"
#include "userprog/syscall.h"
#include "threads/thread.h"
#include "threads/palloc.h"
#include "userprog/process.h"
#include "threads/vaddr.h"
#include "vm/frame_table.h"
#include "filesys/file.h"
#include "userprog/file_lock.h"
#include "userprog/pagedir.h"

void supp_pt_acquire_lock(struct supp_pt *supp_pt);
void supp_pt_release_lock(struct supp_pt *supp_pt);
void supp_pt_assign_frame(struct page *page, bool park);

/** Adds a mapping from user virtu5al address UPAGE to kernel
   virtual address KPAGE to the page table.
   If WRITABLE is true, the user process may modify the page;
   otherwise, it is read-only.
   UPAGE must not already be mapped.
   KPAGE should probably be a page obtained from the user pool
   with palloc_get_page().
   Returns true on success, false if UPAGE is already mapped or
   if memory allocation fails. */
static bool
install_page(void *upage, void *kpage, bool writable)
{
  struct thread *t = thread_current();

  /* Verify that there's not already a page at that virtual
     address, then map our page there. */
  // printf("install page: page num %d page paddr %d page writeable %d\n", upage, kpage, writable);
  return (pagedir_get_page(t->pagedir, upage) == NULL && pagedir_set_page(t->pagedir, upage, kpage, writable));
}

void supp_pt_acquire_lock(struct supp_pt *supp_pt){
  lock_acquire(&supp_pt->supp_lock);
}

void supp_pt_release_lock(struct supp_pt *supp_pt){
  lock_release(&supp_pt->supp_lock);
}

unsigned page_hash(const struct hash_elem *elem, void *aux UNUSED);
bool page_less(const struct hash_elem *a_elem, const struct hash_elem *b_elem, void *aux UNUSED);

unsigned page_hash(const struct hash_elem *elem, void *aux UNUSED){
  const struct page *p = hash_entry (elem, struct page, hash_elem);
  return hash_bytes(&p->page_num, sizeof p->page_num);
}

bool page_less(const struct hash_elem *a_elem, const struct hash_elem *b_elem, void *aux UNUSED){
  const struct page *a = hash_entry (a_elem, struct page, hash_elem);
  const struct page *b = hash_entry (b_elem, struct page, hash_elem);

  return a->page_num < b->page_num;
}

void supp_pt_init(struct supp_pt *supp_pt){
  hash_init(&supp_pt->hash_table, page_hash, page_less, NULL);
  lock_init(&supp_pt->supp_lock);
  struct thread *curr_thread = thread_current();
  strlcpy(supp_pt->thread_name, curr_thread->name, 16);
}

void supp_pt_insert_file(struct supp_pt *supp_pt, void *vaddr, struct file *file, size_t page_read_bytes, size_t page_zero_bytes, bool writeable, off_t ofs){
  struct page *page = malloc (sizeof *page);
  page->page_num = pg_round_down(vaddr);
  page->file = file;
  page->page_read_bytes = page_read_bytes;
  page->page_zero_bytes = page_zero_bytes;
  page->status = PAGE_FILE;
  page->writeable = writeable;
  page->paddr = NULL;
  page->ofs = ofs;
  page->swap_slot_id = -1;
  // printf("page status: %d page num: %d paddr: %d writeable: %d\n", page->status, page->page_num, page->paddr, page->writeable);

  supp_pt_acquire_lock(supp_pt);
  hash_insert(&supp_pt->hash_table, &page->hash_elem);
  supp_pt_release_lock(supp_pt);
}

// only be called if your page is NOT in frame
// this will assing a page into a frame
void supp_pt_assign_frame(struct page *page, bool park){
  // printf("PAGE page num %d\n", page->page_num);
  void *paddr = frame_table_insert(page->page_num, page->writeable);
  page->paddr = paddr;
  page->status = PAGE_FRAME;
}

void *supp_pt_insert_stack(struct supp_pt *supp_pt, void *vaddr){
  struct page *page = malloc (sizeof *page);
  page->page_num = pg_round_down(vaddr);
  page->writeable = true;
  page->paddr = NULL;
  page->swap_slot_id = -1;

  // supp_pt_acquire_lock(supp_pt);
  hash_insert(&supp_pt->hash_table, &page->hash_elem);
  supp_pt_assign_frame(page, false);
  if (!install_page(page->page_num, page->paddr, page->writeable)){
    palloc_free_page(page->paddr); // SHOULD THIS BE SENT TO FRAME TABLE?
    // printf("HERE HERE\n");
    call_exit();
    // supp_pt_release_lock(supp_pt);
    // return false;
  }
  // supp_pt_release_lock(supp_pt);
  // printf("HERE HERE\n");
  return page->paddr;
}

bool supp_pt_check_mem(struct supp_pt *supp_pt, void *vaddr, void *esp){
  supp_pt_acquire_lock(supp_pt);

  struct page hash_find_page;
  void *page_num = pg_round_down(vaddr);
  hash_find_page.page_num = page_num;
  struct hash_elem *found_elem = hash_find(&supp_pt->hash_table, &hash_find_page.hash_elem);

  // print_supp_pt(supp_pt);

  // struct thread *t = thread_current();

  if (found_elem == NULL && is_stack_vaddr(vaddr, esp)) {
    // ADDR IN STACK
    struct page *stack_page = malloc(sizeof *stack_page);
    stack_page->status = PAGE_ZERO;
    stack_page->page_num = page_num;
    stack_page->writeable = true;

    found_elem = &stack_page->hash_elem;
    hash_insert(&supp_pt->hash_table, &stack_page->hash_elem);
    // supp_pt_release_lock(supp_pt);
    // return true;
  }

  else if (found_elem == NULL) {
    // printf("INVALID PAGE %d\n", page_num);
    supp_pt_release_lock(supp_pt);
    return false;
  }

  // printf("FOUND THE ELEM\n");
  struct page *page = hash_entry(found_elem, struct page, hash_elem);

  switch (page->status){
    case PAGE_FILE:
      // printf("PAGE FAULT ON PAGE WITH FILE STATUS\n");
      supp_pt_assign_frame(page, false);
      if (page->paddr == NULL){
        supp_pt_release_lock(supp_pt);
        return false;
      }
      // printf("FILE OFFSET %d\n", file_tell(page->file));
      acquire_file_lock();
      file_seek(page->file, page->ofs);
      off_t bytes_read = file_read(page->file, page->paddr, page->page_read_bytes);
      release_file_lock();
      // printf("bytes read %d, page_read_bytes %d\n", bytes_read, (int)page->page_read_bytes);
      if (bytes_read != (int) page->page_read_bytes){
        palloc_free_page(page->paddr); // SHOULD THIS BE SENT TO FRAME TABLE?
        supp_pt_release_lock(supp_pt);
        return false;
      }
      memset(page->paddr + page->page_read_bytes, 0, page->page_zero_bytes);
      
      if (!install_page(page->page_num, page->paddr, page->writeable)){
        palloc_free_page(page->paddr); // SHOULD THIS BE SENT TO FRAME TABLE?
        supp_pt_release_lock(supp_pt);
        return false;
      }
      // printf("upage %s\n", page->page_num);
      supp_pt_release_lock(supp_pt);
      // print_supp_pt(supp_pt);
      return true;
      break;
    case PAGE_ZERO:
      supp_pt_assign_frame(page, false);
      if (page->paddr == NULL){
        supp_pt_release_lock(supp_pt);
        return false;
      }

      if (!install_page(page->page_num, page->paddr, page->writeable)){
        palloc_free_page(page->paddr); // SHOULD THIS BE SENT TO FRAME TABLE?
        supp_pt_release_lock(supp_pt);
        return false;
      }

      supp_pt_release_lock(supp_pt);
      return true;
      break;
    case PAGE_FRAME:
      // if it hits here, it means that the fault addr doesn't have permissions to modify the page, so return false
      // ie: when prog writes to a block of code (marked as read only)
      // printf("PAGE FRAME\n");
      // printf("page status: %d page num: %d paddr: %d writeable: %d\n", page->status, page->page_num, page->paddr, page->writeable);
      supp_pt_release_lock(supp_pt);
      return false;
      break;
    case PAGE_SWAP:
      /*
      lock supp pt
      get a frame
      read in from swap into recieved paddr
      install into page
      */
      // printf("PAGE SWAP\n");
      // supp_pt_assign_frame(page, true);
      // swap_table_read_from(page->swap_slot_id, page->paddr);
      
      // if (!install_page(page->page_num, page->paddr, page->writeable)){
      //   palloc_free_page(page->paddr); // SHOULD THIS BE SENT TO FRAME TABLE?
      //   supp_pt_release_lock(supp_pt);
      //   return false;
      // }
      // frame_table_release_park(page->paddr);
      // supp_pt_release_lock(supp_pt);
      // return true;
      return false;
      break;
    default:
      printf("NO HANDLER FOR OTHER STATUS\n");
      supp_pt_release_lock(supp_pt);
      return false;
      break;
  }
}

// THIS FUNCTION ASSUMES YOU HAVE THE LOCK ON THE SUPP PT ALREADY
struct page *supp_pt_find_page(struct supp_pt *supp_pt, void *page_num){
  // printf("FINDING PAGE NUM %d\n", page_num);
  // print_supp_pt(supp_pt);
  struct page hash_find_page;
  hash_find_page.page_num = page_num;
  struct hash_elem *found_elem = hash_find(&supp_pt->hash_table, &hash_find_page.hash_elem);
  if (found_elem == NULL){
    printf("FOUND ELEM FOUND NULL\n");
    call_exit();
  }
  struct page *page = hash_entry(found_elem, struct page, hash_elem);
  return page;
}

void print_supp_pt(struct supp_pt *supp_pt){
  // supp_pt_acquire_lock(supp_pt);

  struct hash_iterator i;

  hash_first(&i, &supp_pt->hash_table);
  printf("SUPP TABLE START %s\n", supp_pt->thread_name);
  while (hash_next(&i)){
    struct page *page = hash_entry(hash_cur(&i), struct page, hash_elem);
    printf("page status: %d page num: %d paddr: %d writeable: %d\n", page->status, page->page_num, page->paddr, page->writeable);
  }
  printf("SUPP TABLE END\n");

  // supp_pt_release_lock(supp_pt);
}