#include "userprog/syscall.h"
#include <stdio.h>
#include <syscall-nr.h>
#include "threads/interrupt.h"
#include "threads/thread.h"
// #include "lib/esp_stack.h"
#include "filesys/file.h"
#include "lib/string.h"
#include <console.h>
#include "devices/shutdown.h"
#include "pagedir.h"
#include "threads/thread.h"
#include "userprog/process.h"
#include "threads/vaddr.h"
#include "filesys/filesys.h"
#include "userprog/file_lock.h"
#include "threads/malloc.h"

static void syscall_handler(struct intr_frame *);
bool is_mem_safe(const void *vaddr);
bool is_mem_safe(const void *vaddr);
void verify_buffer(const void *vaddr, size_t size);
void verify_mem(const void *vaddr);
void call_exit(void);
struct file_descrip *find_file(struct list *list, int fd);

void *memcpy_push(void *esp_, const void *src_, size_t size)
{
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
  // verify_mem(*esp);
  size_t len = strlen(string) + 1;
  void *mem_start = memcpy_push(*esp, string, len);
  *esp -= len;
  return mem_start;
}

// RETURNS THE ADDRESS AT WHERE THE MEMORY WAS SAVED ON STACK
void *push_gen(void **esp, void *src, size_t size)
{
  // verify_mem(*esp);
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
    verify_mem(esp);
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
  verify_mem(*esp);
  char *pointer = memcpy_pop(*esp, dst, size);
  *esp += size;
  return pointer;
}

void *pop_str(void **esp, void *dst)
{
  size_t size = strlen(dst) + 1;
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

  if (is_mem_safe(f->esp) == false){
    call_exit();
  }

  int sys_call_num = 0;
  pop_gen(&f->esp, &sys_call_num, sizeof sys_call_num);
  is_mem_safe(&sys_call_num);
  // printf("syscall num is: %d\n", sys_call_num);

  // Current thread for use in syscalls
  // struct thread *t = thread_current();

  // struct file *file_p;
  int fd;
  void *buffer_p;
  unsigned size;

  int status = -1;

  const char *cmd_line;

  const char *file_name; 
  unsigned inital_size;

  const char *file;
  struct file_descrip *file_descrip_obj;
  struct thread *thread;
  unsigned position = 0;
  struct file *file_p;
  off_t bytes_written = 0;

  // Args and Returns for WAIT
  pid_t pid;
  pid_t wait_pid = -1;
  int child_status;
  struct thread *thread;
  struct file_descrip *file_descrip_obj;
  off_t bytes_written = 0;
  unsigned position = 0;

  switch (sys_call_num){
    case SYS_HALT:
      shutdown_power_off();
      break;

    case SYS_EXIT:
      thread = thread_current();
      pop_gen(&f->esp, &status, sizeof status);
      // verify_mem(&status);
      thread->sys_call_status = status;
      // printf("EXITING");
      // process_exit();
      thread_exit();
      break;

    case SYS_EXEC:
      // printf("in exec\n");
      pop_gen(&f->esp, &cmd_line, sizeof cmd_line);
      verify_buffer(cmd_line, sizeof cmd_line);

      pid = process_execute(cmd_line);
      // if (pid == TID_ERROR) {
      //   call_exit();
      //   break;
      // }

      // Add the pid to some list in thread structure
      // add_child(t, pid);
      
      // Return pid by placing in eax
      f->eax = pid;
      break;
    case SYS_WRITE:
      thread = thread_current();

      // printf("I AM WRITING\n");
      // WRITE NEEDS TO VALIDATE THE WHOLE BUFFER
      pop_gen(&f->esp, &fd, sizeof fd);
      pop_gen(&f->esp, &buffer_p, sizeof buffer_p);
      pop_gen(&f->esp, &size, sizeof size);
      
      // verify_mem(&fd);
      // verify_mem(&size);
      verify_buffer(buffer_p, size);

      if (fd == 0){
        f->eax = -1;
        break;
      } else if (fd == 1){
        putbuf(buffer_p, size);
        bytes_written = size;
      } else {
        file_descrip_obj = find_file(&thread->file_descrip_list, fd);
        if (file_descrip_obj == NULL){
          // call_exit();
          f->eax = -1;
          break;
        }
        acquire_file_lock();
        bytes_written = file_write(file_descrip_obj->file_obj, buffer_p, size);
        release_file_lock();
      }
      f->eax = bytes_written;

      break;

    case SYS_WAIT:
      pop_gen(&f->esp, &wait_pid, sizeof wait_pid);
      child_status = process_wait(wait_pid);
      f->eax = child_status;
      break;

    case SYS_CREATE:
      pop_gen(&f->esp, &file_name, sizeof file_name);
      pop_gen(&f->esp, &inital_size, sizeof inital_size);
      verify_mem(file_name);
      // is_mem_safe(file_name);
      // is_mem_safe(&inital_size);
      // create(file_name, inital_size);
      acquire_file_lock();
      bool create_output = filesys_create(file_name, inital_size);
      release_file_lock();
      f->eax = create_output;
      break;
    case SYS_REMOVE:
      pop_gen(&f->esp, &file, sizeof file);
      verify_mem(file);
      acquire_file_lock();
      bool remove_output = filesys_remove(file);
      release_file_lock();
      f->eax = remove_output;
      // remove(file);
      break;
    // WHAT IF YOU OPEN A FILE THAT IS ALREADY OPENED?
    case SYS_OPEN:
      
      thread = thread_current();

      pop_gen(&f->esp, &file, sizeof file);
      verify_mem(file);
      acquire_file_lock();
      struct file *file_obj = filesys_open(file);
      release_file_lock();
      if (file_obj == NULL){
        f->eax = -1;
        
        break;
      }
      file_descrip_obj = malloc(sizeof(struct file_descrip));
      file_descrip_obj->fd = thread->next_fd;
      thread->next_fd += 1;
      file_descrip_obj->file_obj = file_obj;

      enum intr_level old_level_open = intr_disable();
      list_push_back(&thread->file_descrip_list, &file_descrip_obj->list_elem);
      intr_set_level (old_level_open);

      f->eax = file_descrip_obj->fd;

      
      break;
    case SYS_FILESIZE:
      pop_gen(&f->esp, &fd, sizeof fd);
      // is_mem_safe(&fd);
      thread = thread_current();
      
      file_descrip_obj = find_file(&thread->file_descrip_list, fd);
      
      if (file_descrip_obj == NULL){
        // call_exit();
        f->eax = -1;
        break;
      }
      acquire_file_lock();
      off_t output = file_length(file_descrip_obj->file_obj);
      release_file_lock();
      f->eax = output;
      break;
    case SYS_READ:
      thread = thread_current();

      pop_gen(&f->esp, &fd, sizeof fd);
      // pop_gen(&f->esp, &buffer_p, size);
      pop_gen(&f->esp, &buffer_p, sizeof buffer_p);
      pop_gen(&f->esp, &size, sizeof size);
      // verify_mem(&fd);
      // verify_mem(&size);
      verify_buffer(buffer_p, size); 

      // thread = thread_current();
      file_descrip_obj = find_file(&thread->file_descrip_list, fd);

      if (file_descrip_obj == NULL){
        call_exit();
      }
      acquire_file_lock();
      off_t bytes_read = file_read(file_descrip_obj->file_obj, buffer_p, size);
      release_file_lock();
      f->eax = bytes_read;
      break;
    case SYS_WRITE:
      // pop_gen(&f->esp, &file_p, sizeof file_p); // TODO CONCERN
      // pop_gen(&f->esp, &buffer_p, sizeof buffer_p); // TODO CONCERN
      // pop_gen(&f->esp, &size, sizeof size);

      // if (file_p == 1){
      //   putbuf(buffer_p, size);
      // } else {
      //   file_write(file_p, buffer_p, size);
      // }
      // break;

      // printf("I AM WRITING\n");
      // WRITE NEEDS TO VALIDATE THE WHOLE BUFFER
      thread = thread_current();
      
      thread = thread_current();

      pop_gen(&f->esp, &fd, sizeof fd);
      file_descrip_obj = find_file(&thread->file_descrip_list, fd);
      if (file_descrip_obj == NULL){
        f->eax = -1;
        
        break;
      }
      acquire_file_lock();
      off_t output = file_length(file_descrip_obj->file_obj);
      release_file_lock();
      f->eax = output;
      
      
      break;
    case SYS_READ:
      
      thread = thread_current();

      pop_gen(&f->esp, &fd, sizeof fd);
      // pop_gen(&f->esp, &buffer_p, size);
      pop_gen(&f->esp, &buffer_p, sizeof buffer_p);
      pop_gen(&f->esp, &size, sizeof size);
      // verify_mem(&fd);
      // verify_mem(&size);
      verify_buffer(buffer_p, size); 

      // thread = thread_current();
      file_descrip_obj = find_file(&thread->file_descrip_list, fd);

      if (file_descrip_obj == NULL){
        
        call_exit();
      }
      acquire_file_lock();
      off_t bytes_read = file_read(file_descrip_obj->file_obj, buffer_p, size);
      release_file_lock();
      f->eax = bytes_read;

      
      break;
    case SYS_SEEK:
      
      thread = thread_current();

      pop_gen(&f->esp, &fd, sizeof fd);
      pop_gen(&f->esp, &position, sizeof position);
      file_descrip_obj = find_file(&thread->file_descrip_list, fd);
      if (file_descrip_obj == NULL){
        
        call_exit();
      }
      acquire_file_lock();
      file_seek(file_descrip_obj->file_obj, position);
      release_file_lock();
      
      break;
    case SYS_TELL:
      
      thread = thread_current();

      pop_gen(&f->esp, &fd, sizeof fd);
      file_descrip_obj = find_file(&thread->file_descrip_list, fd);
      if (file_descrip_obj == NULL){
        f->eax = -1;
        break;
      }
      acquire_file_lock();
      off_t tell_output = file_tell(file_descrip_obj->file_obj);
      release_file_lock();
      f->eax = tell_output;

      
      break;
    case SYS_CLOSE:
      
      thread = thread_current();

      pop_gen(&f->esp, &fd, sizeof fd);
      file_descrip_obj = find_file(&thread->file_descrip_list, fd);
      if (file_descrip_obj == NULL){
        call_exit();
      }
      acquire_file_lock();
      file_close(file_descrip_obj->file_obj);
      release_file_lock();

      enum intr_level old_level_close = intr_disable();
      list_remove(&file_descrip_obj->list_elem);
      intr_set_level (old_level_close);

      free(file_descrip_obj);

      
      break;
    default:
      // printf("NOT A WRITE SYSCALL\n");
      call_exit();
      break;
  }

  // printf("FLOAT OUT %d\n", float_out);

  // printf("system call!\n");
  // thread_exit();
}

struct file_descrip *find_file(struct list *list, int fd){
  enum intr_level old_level = intr_disable();
  struct file_descrip *output = NULL;
  struct list_elem *curr = list_begin(list);
  while (list_end(list) != curr){
    struct file_descrip *curr_obj = list_entry(curr, struct file_descrip, list_elem);
    if (curr_obj->fd == fd){
      output = curr_obj;
      break;
    }
  }
  intr_set_level (old_level);
  return output;
}

void call_exit(){
  struct thread *t = thread_current();
  t->sys_call_status = -1;
  thread_exit();
  // process_exit();
}

void verify_mem(const void *vaddr){
  if (is_mem_safe(vaddr) == false){
    call_exit();
  }
}

void verify_buffer(const void *vaddr, size_t size){
  while (size-- > 0){
    // printf("verify\n");
    verify_mem(vaddr++);
  }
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
  uint32_t *pagedir = t->pagedir;
  // MIGHT NEED TO SHIFT VADDR
  if (pagedir_get_page(pagedir, vaddr) == NULL){
    return false;
  }
  return true;
}