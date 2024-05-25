#include "userprog/process.h"
#include <debug.h>
#include <inttypes.h>
#include <round.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <list.h>
#include "userprog/gdt.h"
#include "userprog/pagedir.h"
#include "userprog/tss.h"
#include "userprog/syscall.h"
#include "filesys/directory.h"
#include "filesys/file.h"
#include "filesys/filesys.h"
#include "threads/flags.h"
#include "threads/init.h"
#include "threads/interrupt.h"
#include "threads/palloc.h"
#include "threads/thread.h"
#include "threads/vaddr.h"
#include "userprog/file_lock.h"
#include "threads/malloc.h"
#include "vm/supp_pt.h"
#include "vm/frame_table.h"

#define MAX_COMMAND_SIZE 1024
#define MAX_ARG_NUM 128

static thread_func start_process NO_RETURN;
static bool load(const char *cmdline, void (**eip)(void), void **esp);

/** Starts a new thread running a user program loaded from
   FILENAME.  The new thread may be scheduled (and may even exit)
   before process_execute() returns.  Returns the new process's
   thread id, or TID_ERROR if the thread cannot be created. */
tid_t process_execute(const char *file_name)
{
  char *fn_copy;
  tid_t tid;

  // printf("EXECUTING PROCESS %s\n", file_name);

  /* Make a copy of FILE_NAME.
     Otherwise there's a race between the caller and load(). */
  fn_copy = palloc_get_page(0);
  if (fn_copy == NULL)
    return TID_ERROR;
  strlcpy(fn_copy, file_name, PGSIZE);

  /* Create a new thread to execute FILE_NAME. */
  //printf("BEFORE THREAD CREATE\n");
  tid = thread_create(file_name, PRI_DEFAULT, start_process, fn_copy);
  struct thread *thread = thread_current();
  // printf("parent thread name %s\n",thread->name);
  sema_down(&thread->child_init_semaphore);
  struct thread *child_thread = get_thread_from_tid(tid);
  if (tid == TID_ERROR){
    palloc_free_page(fn_copy);
  }

  if (child_thread->sys_call_status == -1){
    tid = -1;
  }

  return tid;
}

/** A thread function that loads a user process and starts it
   running. */
static void
start_process(void *file_name_)
{
  
  char *file_name = file_name_;
  struct intr_frame if_;
  bool success;

  /* Initialize interrupt frame and load executable. */
  memset(&if_, 0, sizeof if_);
  if_.gs = if_.fs = if_.es = if_.ds = if_.ss = SEL_UDSEG;
  if_.cs = SEL_UCSEG;
  if_.eflags = FLAG_IF | FLAG_MBS;
  success = load(file_name, &if_.eip, &if_.esp);

  struct thread *current_thread = thread_current();
  // printf("CHILD thread name %s\n",current_thread->name);
  struct thread *parent_thread = get_thread_from_tid(current_thread->parent_tid);
  // printf("PARENT thread name %s\n",parent_thread->name);

  /* If load failed, quit. */
  palloc_free_page(file_name);
  if (!success)
    thread_exit();

  sema_up(&parent_thread->child_init_semaphore);

  /* Start the user process by simulating a return from an
     interrupt, implemented by intr_exit (in
     threads/intr-stubs.S).  Because intr_exit takes all of its
     arguments on the stack in the form of a `struct intr_frame',
     we just point the stack pointer (%esp) to our stack frame
     and jump to it. */
  asm volatile("movl %0, %%esp; jmp intr_exit" : : "g"(&if_) : "memory");
  NOT_REACHED();
}

/** Waits for thread TID to die and returns its exit status.  If
   it was terminated by the kernel (i.e. killed due to an
   exception), returns -1.  If TID is invalid or if it was not a
   child of the calling process, or if process_wait() has already
   been successfully called for the given TID, returns -1
   immediately, without waiting.

   This function will be implemented in problem 2-2.  For now, it
   does nothing. */

// TODO IF ITS HITTING THE FAN, PUT INTR DISABLES HERE
int process_wait(tid_t child_tid)
{
  // Iterate through child list, see if child_tid is in there
  // Return -1 if it isn't, or if waiting bool is true
  // If child is in there, iterate through all_threads and look for the pid
  // When found, block on a cond var that waits until thread dies
  struct thread *cur = thread_current();
  bool found_child = false;
  int child_status = -1;
  // printf("IN PROCESS WAIT\n");

  struct list_elem *e;
  for (e = list_begin (&cur->child_list); e != list_end (&cur->child_list);
      e = list_next (e))
  {
    struct child_pid *child = list_entry (e, struct child_pid, elem);
    if (child->pid == child_tid) {
      if (child->waiting)
        return -1;
      found_child = true;
      child->waiting = true;
      cur->waiting_child_tid = child->pid;
      child_status = wait_on_tid(child_tid);
      break;
    }
  }

  if (!found_child)
    return -1;

  return child_status;
}

/** Free the current process's resources. */
void process_exit(void)
{
  struct thread *cur = thread_current();
  uint32_t *pd;

  printf("%s: exit(%d)\n", cur->name, cur->sys_call_status);

  // iterate through file descrip list
  // remove an element
  // get the file_descrip object
  // close the file object
  // page free that object
  // struct list_elem *curr_elem = list_begin(&cur->file_descrip_list);
  // while (curr_elem != list_end(&cur->file_descrip_list)){
  //   struct list_elem *next = list_remove(curr_elem);
  //   struct file_descrip *file_descrip_obj = list_entry(curr_elem, struct file_descrip, list_elem);
  //   file_close(file_descrip_obj->file_obj);
  //   // palloc_free_page(file_descrip_obj);
  //   free(file_descrip_obj);
  //   curr_elem = next;
  // }


  /* Destroy the current process's page directory and switch back
     to the kernel-only page directory. */
  pd = cur->pagedir;
  if (pd != NULL)
  {
    /* Correct ordering here is crucial.  We must set
       cur->pagedir to NULL before switching page directories,
       so that a timer interrupt can't switch back to the
       process page directory.  We must activate the base page
       directory before destroying the process's page
       directory, or our active page directory will be one
       that's been freed (and cleared). */
    cur->pagedir = NULL;
    pagedir_activate(NULL);
    pagedir_destroy(pd);
  }
}

/** Sets up the CPU for running user code in the current
   thread.
   This function is called on every context switch. */
void process_activate(void)
{
  struct thread *t = thread_current();

  /* Activate thread's page tables. */
  // printf("************thread pagedir being activated for %s (tid: %d)\n", t->name, t->tid);
  pagedir_activate(t->pagedir);

  /* Set thread's kernel stack for use in processing
     interrupts. */
  tss_update();
}

/** We load ELF binaries.  The following definitions are taken
   from the ELF specification, [ELF1], more-or-less verbatim.  */

/** ELF types.  See [ELF1] 1-2. */
typedef uint32_t Elf32_Word, Elf32_Addr, Elf32_Off;
typedef uint16_t Elf32_Half;

/** For use with ELF types in printf(). */
#define PE32Wx PRIx32 /**< Print Elf32_Word in hexadecimal. */
#define PE32Ax PRIx32 /**< Print Elf32_Addr in hexadecimal. */
#define PE32Ox PRIx32 /**< Print Elf32_Off in hexadecimal. */
#define PE32Hx PRIx16 /**< Print Elf32_Half in hexadecimal. */

/** Executable header.  See [ELF1] 1-4 to 1-8.
   This appears at the very beginning of an ELF binary. */
struct Elf32_Ehdr
{
  unsigned char e_ident[16];
  Elf32_Half e_type;
  Elf32_Half e_machine;
  Elf32_Word e_version;
  Elf32_Addr e_entry;
  Elf32_Off e_phoff;
  Elf32_Off e_shoff;
  Elf32_Word e_flags;
  Elf32_Half e_ehsize;
  Elf32_Half e_phentsize;
  Elf32_Half e_phnum;
  Elf32_Half e_shentsize;
  Elf32_Half e_shnum;
  Elf32_Half e_shstrndx;
};

/** Program header.  See [ELF1] 2-2 to 2-4.
   There are e_phnum of these, starting at file offset e_phoff
   (see [ELF1] 1-6). */
struct Elf32_Phdr
{
  Elf32_Word p_type;
  Elf32_Off p_offset;
  Elf32_Addr p_vaddr;
  Elf32_Addr p_paddr;
  Elf32_Word p_filesz;
  Elf32_Word p_memsz;
  Elf32_Word p_flags;
  Elf32_Word p_align;
};

/** Values for p_type.  See [ELF1] 2-3. */
#define PT_NULL 0           /**< Ignore. */
#define PT_LOAD 1           /**< Loadable segment. */
#define PT_DYNAMIC 2        /**< Dynamic linking info. */
#define PT_INTERP 3         /**< Name of dynamic loader. */
#define PT_NOTE 4           /**< Auxiliary info. */
#define PT_SHLIB 5          /**< Reserved. */
#define PT_PHDR 6           /**< Program header table. */
#define PT_STACK 0x6474e551 /**< Stack segment. */

/** Flags for p_flags.  See [ELF3] 2-3 and 2-4. */
#define PF_X 1 /**< Executable. */
#define PF_W 2 /**< Writable. */
#define PF_R 4 /**< Readable. */

static bool setup_stack(void **esp);
char *add_args_to_stack(void **esp, const char *file_name);
static bool validate_segment(const struct Elf32_Phdr *, struct file *);
static bool load_segment(struct file *file, off_t ofs, uint8_t *upage,
                         uint32_t read_bytes, uint32_t zero_bytes,
                         bool writable);

/** Loads an ELF executable from FILE_NAME into the current thread.
   Stores the executable's entry point into *EIP
   and its initial stack pointer into *ESP.
   Returns true if successful, false otherwise. */
bool load(const char *cmdline, void (**eip)(void), void **esp)
{
  struct thread *t = thread_current();
  struct Elf32_Ehdr ehdr;
  struct file *file = NULL;
  off_t file_ofs;
  bool success = false;
  int i;

  /* Check that the command line argument is smaller than 2KB. */
  if (strlen(cmdline) > MAX_COMMAND_SIZE)
    goto done;

  /* Allocate and activate page directory. */
  t->pagedir = pagedir_create();
  if (t->pagedir == NULL)
    goto done;
  process_activate();

  /* Set up stack. */
  if (!setup_stack(esp))
    goto done;

  char *file_name = add_args_to_stack(esp, cmdline);
  if (!file_name)
    goto done;

  strlcpy(t->name, file_name, 16);

  supp_pt_init(&t->supp_pt);

  /* Open executable file. */
  acquire_file_lock();
  file = filesys_open(file_name);
  
  if (file == NULL)
  {
    printf("load: %s: open failed\n", file_name);
    t->sys_call_status = -1;
    goto done;
  }

  /* Read and verify executable header. */
  if (file_read(file, &ehdr, sizeof ehdr) != sizeof ehdr || memcmp(ehdr.e_ident, "\177ELF\1\1\1", 7) || ehdr.e_type != 2 || ehdr.e_machine != 3 || ehdr.e_version != 1 || ehdr.e_phentsize != sizeof(struct Elf32_Phdr) || ehdr.e_phnum > 1024)
  {
    printf("load: %s: error loading executable\n", file_name);
    goto done;
  }

  /* Read program headers. */
  file_ofs = ehdr.e_phoff;
  for (i = 0; i < ehdr.e_phnum; i++)
  {
    struct Elf32_Phdr phdr;

    if (file_ofs < 0 || file_ofs > file_length(file))
      goto done;
    file_seek(file, file_ofs);

    if (file_read(file, &phdr, sizeof phdr) != sizeof phdr)
      goto done;
    file_ofs += sizeof phdr;
    switch (phdr.p_type)
    {
    case PT_NULL:
    case PT_NOTE:
    case PT_PHDR:
    case PT_STACK:
    default:
      /* Ignore this segment. */
      break;
    case PT_DYNAMIC:
    case PT_INTERP:
    case PT_SHLIB:
      goto done;
    case PT_LOAD:
      if (validate_segment(&phdr, file))
      {
        bool writable = (phdr.p_flags & PF_W) != 0;
        uint32_t file_page = phdr.p_offset & ~PGMASK;
        uint32_t mem_page = phdr.p_vaddr & ~PGMASK;
        uint32_t page_offset = phdr.p_vaddr & PGMASK;
        uint32_t read_bytes, zero_bytes;
        if (phdr.p_filesz > 0)
        {
          /* Normal segment.
             Read initial part from disk and zero the rest. */
          read_bytes = page_offset + phdr.p_filesz;
          zero_bytes = (ROUND_UP(page_offset + phdr.p_memsz, PGSIZE) - read_bytes);
        }
        else
        {
          /* Entirely zero.
             Don't read anything from disk. */
          read_bytes = 0;
          zero_bytes = ROUND_UP(page_offset + phdr.p_memsz, PGSIZE);
        }
        if (!load_segment(file, file_page, (void *)mem_page,
                          read_bytes, zero_bytes, writable))
          goto done;
      }
      else
        goto done;
      break;
    }
  }

  /* Start address. */
  *eip = (void (*)(void))ehdr.e_entry;

  success = true;

done:
  /* We arrive here whether the load is successful or not. */
  release_file_lock();
  // file_close(file); TODO HAS TO BE CLSOED EVENTUALLY
  return success;
}

/** load() helpers. */

static bool install_page(void *upage, void *kpage, bool writable);

/** Checks whether PHDR describes a valid, loadable segment in
   FILE and returns true if so, false otherwise. */
static bool
validate_segment(const struct Elf32_Phdr *phdr, struct file *file)
{
  /* p_offset and p_vaddr must have the same page offset. */
  if ((phdr->p_offset & PGMASK) != (phdr->p_vaddr & PGMASK))
    return false;

  /* p_offset must point within FILE. */
  if (phdr->p_offset > (Elf32_Off)file_length(file))
    return false;

  /* p_memsz must be at least as big as p_filesz. */
  if (phdr->p_memsz < phdr->p_filesz)
    return false;

  /* The segment must not be empty. */
  if (phdr->p_memsz == 0)
    return false;

  /* The virtual memory region must both start and end within the
     user address space range. */
  if (!is_user_vaddr((void *)phdr->p_vaddr))
    return false;
  if (!is_user_vaddr((void *)(phdr->p_vaddr + phdr->p_memsz)))
    return false;

  /* The region cannot "wrap around" across the kernel virtual
     address space. */
  if (phdr->p_vaddr + phdr->p_memsz < phdr->p_vaddr)
    return false;

  /* Disallow mapping page 0.
     Not only is it a bad idea to map page 0, but if we allowed
     it then user code that passed a null pointer to system calls
     could quite likely panic the kernel by way of null pointer
     assertions in memcpy(), etc. */
  if (phdr->p_vaddr < PGSIZE)
    return false;

  /* It's okay. */
  return true;
}

/** Loads a segment starting at offset OFS in FILE at address
   UPAGE.  In total, READ_BYTES + ZERO_BYTES bytes of virtual
   memory are initialized, as follows:

        - READ_BYTES bytes at UPAGE must be read from FILE
          starting at offset OFS.

        - ZERO_BYTES bytes at UPAGE + READ_BYTES must be zeroed.

   The pages initialized by this function must be writable by the
   user process if WRITABLE is true, read-only otherwise.

   Return true if successful, false if a memory allocation error
   or disk read error occurs. */
static bool
load_segment(struct file *file, off_t ofs, uint8_t *upage,
             uint32_t read_bytes, uint32_t zero_bytes, bool writable)
{
  ASSERT((read_bytes + zero_bytes) % PGSIZE == 0);
  ASSERT(pg_ofs(upage) == 0);
  ASSERT(ofs % PGSIZE == 0);

  file_seek(file, ofs);
  struct thread *curr_thread = thread_current();
  size_t total_bytes_read = 0;
  while (read_bytes > 0 || zero_bytes > 0)
  {
    /* Calculate how to fill this page.
       We will read PAGE_READ_BYTES bytes from FILE
       and zero the final PAGE_ZERO_BYTES bytes. */
    size_t page_read_bytes = read_bytes < PGSIZE ? read_bytes : PGSIZE;
    size_t page_zero_bytes = PGSIZE - page_read_bytes;

    /* Get a page of memory. */
    // uint8_t *kpage = palloc_get_page(PAL_USER);
    // if (kpage == NULL)
    //   return false;

    // // printf("file ofs %d\n", file_tell(file));
    // /* Load this page. */
    // if (file_read(file, kpage, page_read_bytes) != (int)page_read_bytes)
    // {
    //   palloc_free_page(kpage);
    //   return false;
    // }
    
    // memset(kpage + page_read_bytes, 0, page_zero_bytes);

    // /* Add the page to the process's address space. */
    // // printf("install page: page num %d page paddr %d page writeable %d\n", upage, kpage, writable);
    // if (!install_page(upage, kpage, writable))
    // {
    //   palloc_free_page(kpage);
    //   return false;
    // }

    // printf("upage %s\n", upage);

    supp_pt_insert_file(&curr_thread->supp_pt, upage, file, page_read_bytes, page_zero_bytes, writable, ofs+total_bytes_read);
    total_bytes_read += page_read_bytes;
    // printf("INSERTED UPAGE %d\n", upage);
    // print_supp_pt(&curr_thread->supp_pt);

    /* Advance. */
    read_bytes -= page_read_bytes;
    zero_bytes -= page_zero_bytes;
    upage += PGSIZE;
  }
  return true;
}

/** Create a minimal stack by mapping a zeroed page at the top of
   user virtual memory. */
static bool
setup_stack(void **esp)
{
  uint8_t *kpage;
  bool success = false;

  kpage = palloc_get_page(PAL_USER | PAL_ZERO);
  // printf("SET UP STAGE PAGE %d\n", ((uint8_t *)PHYS_BASE) - PGSIZE);
  // kpage = frame_table_insert(pg_round_down(((uint8_t *)PHYS_BASE) - PGSIZE), true);
  // kpage = supp_pt_insert_stack(&thread_current()->supp_pt, ((uint8_t *)PHYS_BASE) - PGSIZE);
  if (kpage != NULL)
  {
    success = install_page(((uint8_t *)PHYS_BASE) - PGSIZE, kpage, true);
    if (success)
    {
      *esp = PHYS_BASE;
    }
    else
    {
      palloc_free_page(kpage);
    }
  }

  return success;
}

char *add_args_to_stack(void **esp, const char *file_name)
{
  /** Parse the argument in file_name and add to stack according
      to PintOS calling conventions. */

  size_t length = 0;
  char *command_copy;
  char buffer[MAX_COMMAND_SIZE];
  length = strlcpy(buffer, file_name, sizeof(buffer));
  if (length == MAX_COMMAND_SIZE || length == 0)
  {
    // ERROR
    return NULL;
  }
  command_copy = buffer;
  int argc = 0;

  // Referenced when pushing NULL to stack
  int null_spacer = 0;

  // Count of letters pushed to stack to facilitate word alignment bits
  int count = 0;

  // Array of addresses for aruments
  void *addrs[MAX_ARG_NUM];

  // Need to get the command name to load somewhere
  char *parsed_file_name;
  bool seen_file_name = false;

  char *token, *save_ptr;
  for (token = strtok_r(command_copy, " ", &save_ptr); token != NULL;
       token = strtok_r(NULL, " ", &save_ptr))
  {
    if (!seen_file_name)
    {
      parsed_file_name = token;
      seen_file_name = true;
    }
    push_str(esp, token);
    // printf("\nPUSHING ARGV[%d] (%s) WITH ADDR %p\n", argc, token, *esp);
    addrs[argc] = *esp;
    argc++;
    if (argc >= MAX_ARG_NUM)
    {
      // ERROR
      return NULL;
    }
    count += strlen(token) + 1;
  }

  // Get the alignment to next multiple of 4
  size_t alignment = 4 - (count % 4);
  if (alignment > 0)
  {
    push_gen(esp, &null_spacer, alignment);
  }

  // Push a NULL ptr to the top of argv
  push_gen(esp, &null_spacer, sizeof(void *));

  // printf("\n");
  for (int i = 0; i < argc; i++)
  {
    // Push the pointers to the argv strings
    // printf("PUSHING ADDR %p\n", addrs[argc - i - 1]);
    push_gen(esp, &addrs[argc - i - 1], sizeof(char *));
  }
  // printf("\n");

  void **argv_addr = esp;
  // Push argv
  push_gen(esp, argv_addr, sizeof argv_addr);

  // Push argc
  push_gen(esp, &argc, sizeof argc);

  // Pushing fake return address
  push_gen(esp, &null_spacer, sizeof(void *));

  // hex_dump((off_t)PHYS_BASE, *esp, 76, true);

  return parsed_file_name;
}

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
  return (pagedir_get_page(t->pagedir, upage) == NULL && pagedir_set_page(t->pagedir, upage, kpage, writable));
}
