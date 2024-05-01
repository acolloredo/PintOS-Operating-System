#include "userprog/syscall.h"
#include <stdio.h>
#include <syscall-nr.h>
#include "threads/interrupt.h"
#include "threads/thread.h"
// #include "lib/esp_stack.h"
#include "filesys/file.h"
#include "lib/string.h"
#include <console.h>

static void syscall_handler(struct intr_frame *);

void *memcpy_push(void *esp_, const void *src_, size_t size)
{
  printf("MEMCPY SRC: %p\n", src_);
  unsigned char *esp = esp_;
  const unsigned char *src = src_;

  ASSERT(esp != NULL || size == 0);
  // ASSERT(src != NULL || size == 0);

  esp -= size;
  unsigned char *mem_start = esp;

  while (size-- > 0)
  {
    *esp++ = *src++;
  }

  return mem_start;
}

void *push_str(void **esp, char *string)
{
  size_t len = strlen(string) + 1;
  void *mem_start = memcpy_push(*esp, string, len);
  *esp -= len;
  return mem_start;
}

// RETURNS THE ADDRESS AT WHERE THE MEMORY WAS SAVED ON STACK
void *push_gen(void **esp, void *src, size_t size)
{
  void *mem_start = memcpy_push(*esp, src, size);
  *esp -= size;
  return mem_start;
}

// trying to put void *, and the user has to create an obj (with tmp val?) and send its address
void *memcpy_pop(void *esp_, void *dst_, size_t size)
{
  unsigned char *esp = esp_;
  unsigned char *dst = dst_;

  ASSERT(esp != NULL || size == 0);
  ASSERT(dst != NULL || size == 0);

  while (size-- > 0)
  {
    *dst++ = *esp++;
  }

  return esp;
}

/*
use case
int int_input = 10;
push_gen(f, &int_input, sizeof int_input)
*/

void *pop_gen(void **esp, void *dst, size_t size)
{
  char *pointer = memcpy_pop(*esp, dst, size);
  *esp += size;
  return pointer;
}

void *pop_str(void **esp, void *dst)
{
  size_t size = strlen(dst);
  void *pointer = memcpy_pop(*esp, dst, size);
  *esp += size;
  return pointer;
}

void syscall_init(void)
{
  intr_register_int(0x30, 3, INTR_ON, syscall_handler, "syscall");
}

static void
syscall_handler(struct intr_frame *f UNUSED)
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

  // char name[] = "mathew";
  // push_str(&f->esp, name);

  // char name2[] = "alexander";
  // printf("length of alexander: %lu\n", strlen(name2));
  // printf("size of alexander: %lu\n", sizeof(name2));
  // push_str(&f->esp, name2);

  // hex_dump(0, f->esp, 30, true);

  // printf("STACK IS: %s\n", (char *)f->esp);

  int sys_call_num = 0;
  pop_gen(&f->esp, &sys_call_num, sizeof sys_call_num);
  // printf("syscall num is: %d\n", sys_call_num);

  struct file *file_p;
  void *buffer_p;
  off_t size;

  switch (sys_call_num)
  {
  case SYS_WRITE:
    pop_gen(&f->esp, &file_p, sizeof file_p);
    pop_gen(&f->esp, &buffer_p, sizeof buffer_p);
    pop_gen(&f->esp, &size, sizeof size);

    // printf("file_p is: %d\n", (int)file_p);
    // printf("buffer is: %s\n", (char *)buffer_p);
    // printf("size is %d\n", size);

    if (file_p == 1)
    {
      putbuf(buffer_p, size);
    }
    else
    {
      file_write(file_p, buffer_p, size);
    }
    break;

  default:
    printf("NOT A WRITE SYSCALL %d\n", sys_call_num);
    break;
  }

  // printf("FLOAT OUT %d\n", float_out);

  printf("system call!\n");
  thread_exit();
}
