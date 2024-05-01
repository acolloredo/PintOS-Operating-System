#include "userprog/syscall.h"
#include <stdio.h>
#include <syscall-nr.h>
#include "threads/interrupt.h"
#include "threads/thread.h"
// #include "lib/esp_stack.h"
#include "filesys/file.h"
#include "lib/string.h"
#include <console.h>
// #include "devices/shutdown.h"
#include "lib/user/syscall.h"
#include "src/threads/vaddr.h"
#include "pagedir.h"

static void syscall_handler (struct intr_frame *);

void *memcpy_push(void *esp_, const void *src_, size_t size){
  unsigned char *esp = esp_;
  const unsigned char *src = src_;

  ASSERT(esp != NULL || size == 0);
  ASSERT(src != NULL || size == 0);

  esp -= size;
  unsigned char *mem_start = esp;

  while (size-- > 0){
    *esp++ = *src++;
  }

  return mem_start;
}

void *push_str(struct intr_frame *frame, char *string){
  size_t len = strlen(string);
  void *mem_start = memcpy_push(frame->esp, string, len);
  frame->esp -= len;
  return mem_start;
}

// RETURNS THE ADDRESS AT WHERE THE MEMORY WAS SAVED ON STACK
void *push_gen(struct intr_frame *frame, void *src, size_t size){
  void *mem_start = memcpy_push(frame->esp, src, size);
  frame->esp -= size;
  return mem_start;
}

// trying to put void *, and the user has to create an obj (with tmp val?) and send its address 
void *memcpy_pop(void *esp_, void *dst_, size_t size){
  unsigned char *esp = esp_;
  unsigned char *dst = dst_;

  ASSERT(esp != NULL || size == 0);
  ASSERT(dst != NULL || size == 0);

  while (size-- > 0){
    *dst++ = *esp++;
  }

  return esp;
}

/*
use case
int int_input = 10;
push_gen(f, &int_input, sizeof int_input)
*/

void *pop_gen(struct intr_frame *frame, void *dst, size_t size){
  char *pointer = memcpy_pop(frame->esp, dst, size);
  frame->esp += size;
  return pointer;
}

void pop_str(struct intr_frame *frame, void *dst){
  size_t size = strlen(dst);
  memcpy_pop(frame->esp, dst, size);
  frame->esp += size;
}

void
syscall_init (void) 
{
  intr_register_int (0x30, 3, INTR_ON, syscall_handler, "syscall");
}

static void
syscall_handler (struct intr_frame *f UNUSED) 
{
  /*
  Have to pop from the stack and check which syscall version it is
  get it from *f
  sys_call_num = *f->esp
  switch (sys_call_num){

  }
  */
  
  /* testing pushing and popping int (testing push and pop gen) */
  // printf("PRE PUSH\n");
  // hex_dump(0, f->esp, 20, true);
  // int input_int = 8;
  // push_gen(f, &input_int, sizeof input_int);
  // int output_int = 0;
  // pop_gen(f, &output_int, sizeof output_int);
  // printf("OUTPUT INT %d\n", output_int);
  // printf("POST POP\n");
  // hex_dump(0, f->esp, 20, true);

  if (is_mem_safe(f->esp) == false){
    // TODO 
  }

  int sys_call_num = 0;
  pop_gen(f, &sys_call_num, sizeof sys_call_num);

  struct file *file_p;
  void *buffer_p;
  off_t size;

  int status = -1;

  switch (sys_call_num){
    case SYS_HALT:
      // shutdown_power_off();
      halt();
      break;
    case SYS_EXIT:
      pop_gen(f, &status, sizeof status);
      if (is_mem_safe(&status) == false);
      exit(status);
      break;
    case SYS_EXEC:
      
      break;
    case SYS_WRITE:
      // printf("I AM WRITING\n");
      
      pop_gen(f, &file_p, sizeof file_p);
      pop_gen(f, &buffer_p, sizeof buffer_p);
      pop_gen(f, &size, sizeof size);
      
      if (is_mem_safe(file_p) == false); // todo
      if (is_mem_safe(buffer_p) == false);
      if (is_mem_safe(&size) == false);

      if (file_p == 1){
        putbuf(buffer_p, size);
      } else {
        file_write(file_p, buffer_p, size);
      }
      break;
    
    default:
      printf("NOT A WRITE SYSCALL %d\n", sys_call_num);
      break;
  }

  // printf("FLOAT OUT %d\n", float_out);

  printf ("system call!\n");
  thread_exit ();
}

bool is_mem_safe(const void *vaddr){
  // is null?
  if (vaddr == NULL){
    return false;
  }
  // is in kernel?
  if (is_kernel_vaddr(vaddr)){
    return false;
  }
  // is in user mem
  // has valid entry 
  struct thread *t = thread_current();
  uint32_t *pagedir = NULL;
  #ifdef USERPROG
  uint32_t *pagedir = t->pagedir;
  #endif
  if (pagedir_get_page(pagedir, vaddr) == NULL){
    return false;
  }
  return true;
}