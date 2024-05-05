#include "threads/synch.h"
#include "userprog/file_lock.h"

static struct lock global_file_lock;

void init_file_lock(){
  lock_init(&global_file_lock);
}

void acquire_file_lock(){
  lock_acquire(&global_file_lock);
}

void release_file_lock(){
  lock_release(&global_file_lock);
}
