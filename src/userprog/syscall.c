#include "userprog/syscall.h"
#include <stdio.h>
#include <syscall-nr.h>
#include "threads/interrupt.h"
#include "threads/thread.h"
// #include "lib/esp_stack.c"
#include "filesys/file.h"
#include "lib/string.h"

static void syscall_handler (struct intr_frame *);
// void pop_gen(struct intr_frame *frame, void *dst, size_t size);


// void *custom_memcpy (void *dst_, const void *src_, size_t size) {
//   unsigned char *dst = dst_;
//   const unsigned char *src = src_;

//   ASSERT (dst != NULL || size == 0);
//   ASSERT (src != NULL || size == 0);

//   // src += size;

//   dst += size;

//   while (size-- > 0)
//     *dst-- = *src++;

//   return dst_;
// }

// void *pop_gen_2(struct intr_frame *frame, size_t size){
//   void *obj = frame->esp;
//   frame->esp -= size;
//   return obj;
// }

// int pop_int(struct intr_frame *frame){
//   int *output = frame->esp;
//   frame->esp += sizeof *output;
//   // fram
//   return *output;
// }

// void push_gen(struct intr_frame *frame, void *src, size_t size){
//   frame->esp++;
//   custom_memcpy(frame->esp, src, size);
//   frame->esp += size;
// }

// void pop_gen(struct intr_frame *frame, void *dst, size_t size){
//   custom_memcpy(dst, frame->esp, size);
//   frame->esp -= size;
// }

void *memcpy_push(void *esp_, const void *src_, size_t size){
  unsigned char *esp = esp_;
  const unsigned char *src = src_;

  ASSERT(esp != NULL || size == 0);
  ASSERT(src != NULL || size == 0);

  esp -= size;

  while (size-- > 0){
    *esp++ = *src++;
  }

  return esp;
}

void push_str(struct intr_frame *frame, char *string){
  size_t len = strlen(string);
  memcpy_push(frame->esp, string, len);
  frame->esp -= len;
}

// trying to put void *, and the user has to create an obj (with tmp val?) and send its address 
void *memcpy_pop(void *esp_, void *dst_, size_t size){
  unsigned char *esp = esp_;
  unsigned char *dst = dst_;

  ASSERT(esp != NULL || size == 0);
  ASSERT(dst != NULL || size == 0);
  
  // char *tmp = "aaaaaa";
  // strlcpy(tmp, esp_, size);
  // *dst = *tmp;

  while (size-- > 0){
  //   // *esp++;
  //   // *dst = 'a';
  //   // strncpy(tmp, esp, size);
  //   // *dst++;
    *dst++ = *esp++;
    // break;
  //   // *esp++ = *dst++;
  }
  // printf("TMP VAR%s\n", tmp);

  return esp;
}

// NOT FOR STRINGS
void push_gen(struct intr_frame *frame, void *src, size_t size){
  printf("PRE esp pointer %d\n", frame->esp);
  memcpy_push(frame->esp, src, size);
  frame->esp -= size;
  printf("POST esp pointer %d\n", frame->esp);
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
  
  // int *sys_call_num = (f->esp);
  // int test = *sys_call_num;
  // f->esp += sizeof sys_call_num;

  // char *empty_char = "";
  // char *single_char = "a";
  // char *my_name = "mathew";
  // printf("sizeof empty %d\n", sizeof empty_char);

  // char test_char = 'm';
  // push_gen(f, &test_char, sizeof test_char);
  char name[] = "mathew";
  push_str(f, name);
  hex_dump(0, f->esp, 20, true);
  char mathew[] = "xxxxxx";
  pop_str(f, mathew);
  char xxxxxx[] = "xxxxxx";
  push_str(f, xxxxxx);
  hex_dump(0, f->esp, 20, true);
  printf("THIS IS MATHEW %sasd\n", mathew);
  // memcpy(mathew, f->esp, strlen(mathew));
  // printf("this should be mathew: %sasd\n", mathew);
  // char *xxxxxx = "xxxxxx";
  // push_str(f, xxxxxx);
  // hex_dump(0, f->esp, 20, true);
  // printf("this should be mathew: %sasd\n", mathew);
  // mathew = pop_gen(f, &mathew, strlen(mathew))
  // char *char_out = "xxxxxx";
  // char *esp_tmp = f->esp;
  // printf("ESP WITH MATHEW %sasdasd\n", esp_tmp);
  // char *char_esp = (f->esp);
  // printf("CHAR ESP %c\n", *char_esp);
  // size_t test_size = strlen(char_out);
  // pop_gen(f, char_out, strlen(char_out));
  // printf("THIS IS CHAR OUT %s\n", char_out);
  // hex_dump(0, f->esp, 20, true);

  // int *test = (f->esp);
  // printf("SO HELP ME %d\n", *test);

  int sys_call_num = 0;
  // char *mathew = pop_gen(f, &sys_call_num, sizeof sys_call_num); // NEED TO TEST PUSHING STRINGS
  
  // push_str(f, char_out);
  // printf("this should be mathew: %sasd\n", mathew);
  // sys_call_num = *((int *) pop_gen_2(f, sizeof sys_call_num));

  

  // struct file *file_p;
  // pop_gen(f, &file_p, sizeof file_p);
  struct file *file_p;
  void *buffer_p;
  off_t size;

  switch (sys_call_num)
  {
  case SYS_WRITE:
    /* code */
    printf("I AM WRITING\n");
    
    // pop_gen(f, &file_p, sizeof file_p); // TODO CONCERN
    // pop_gen(f, &buffer_p, sizeof buffer_p); // TODO CONCERN
    // pop_gen(f, &size, sizeof size);
    break;
  
  default:
    printf("NOT A WRITE SYSCALL %d\n", sys_call_num);
    break;
  }

  // printf("FLOAT OUT %d\n", float_out);

  printf ("system call!\n");
  thread_exit ();
}
