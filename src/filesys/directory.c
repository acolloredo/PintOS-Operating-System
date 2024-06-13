#include "filesys/directory.h"
#include <stdio.h>
#include <string.h>
#include <list.h>
#include "filesys/filesys.h"
#include "filesys/inode.h"
#include "threads/malloc.h"
#include "filesys/free-map.h"
#include "threads/thread.h"
#include "list.h"

#define SET_ENTRY_CNT 16

/** A directory. */
struct dir 
  {
    struct inode *inode;                /**< Backing store. */
    off_t pos;                          /**< Current position. */
  };

/** A single directory entry. */
struct dir_entry 
  {
    block_sector_t inode_sector;        /**< Sector number of header. */
    char name[NAME_MAX + 1];            /**< Null terminated file name. */
    bool in_use;                        /**< In use or free? */
  };

/** Creates a directory with space for ENTRY_CNT entries in the
   given SECTOR.  Returns true if successful, false on failure. */
bool dir_create (block_sector_t sector, size_t entry_cnt) {
  // IF SECTOR IS ROOT DIR SECTOR, PARENT DIR IS NULL
  return inode_create (sector, 0, true);
}

bool dir_create_new_dir (char *name, struct dir *parent){ // block_sector_t sector,
  block_sector_t inode_sector = 0;
  bool free_map_success = free_map_allocate(1, &inode_sector);
  if (free_map_success == false){
    printf("free map allocate failed\n");
    return false;
  }
  bool inode_create_success = inode_create(inode_sector, 0, true);
  if (inode_create_success == false){
    printf("inode create failed\n");
    return false;
  }
  bool parent_dir_add_success = dir_add(parent, name, inode_sector);
  if (parent_dir_add_success == false){
    printf("add to parent dir failed\n");
    return false;
  }
  // NEED TO UNCOMMENT
  // if (!parent_dir_add_success && inode_sector != 0){
  //   free_map_release(inode_sector, 1);
  // }
  
  return true;
}

/** Opens and returns the directory for the given INODE, of which
   it takes ownership.  Returns a null pointer on failure. */
struct dir *
dir_open (struct inode *inode) 
{
  struct dir *dir = calloc (1, sizeof *dir);
  if (inode != NULL && dir != NULL)
    {
      dir->inode = inode;
      dir->pos = 0;
      return dir;
    }
  else
    {
      inode_close (inode);
      free (dir);
      return NULL; 
    }
}

/** Opens the root directory and returns a directory for it.
   Return true if successful, false on failure. */
struct dir *
dir_open_root (void)
{
  return dir_open (inode_open (ROOT_DIR_SECTOR));
}

/** Opens and returns a new directory for the same inode as DIR.
   Returns a null pointer on failure. */
struct dir *
dir_reopen (struct dir *dir) 
{
  return dir_open (inode_reopen (dir->inode));
}

/** Destroys DIR and frees associated resources. */
void
dir_close (struct dir *dir) 
{
  if (dir != NULL)
    {
      inode_close (dir->inode);
      free (dir);
    }
}

/** Returns the inode encapsulated by DIR. */
struct inode *
dir_get_inode (struct dir *dir) 
{
  return dir->inode;
}

/** Searches DIR for a file with the given NAME.
   If successful, returns true, sets *EP to the directory entry
   if EP is non-null, and sets *OFSP to the byte offset of the
   directory entry if OFSP is non-null.
   otherwise, returns false and ignores EP and OFSP. */
static bool
lookup (const struct dir *dir, const char *name,
        struct dir_entry *ep, off_t *ofsp) 
{
  struct dir_entry e;
  size_t ofs;
  
  ASSERT (dir != NULL);
  ASSERT (name != NULL);

  for (ofs = 0; inode_read_at (dir->inode, &e, sizeof e, ofs) == sizeof e;
       ofs += sizeof e) 
    if (e.in_use && !strcmp (name, e.name)) 
      {
        if (ep != NULL)
          *ep = e;
        if (ofsp != NULL)
          *ofsp = ofs;
        return true;
      }
  return false;
}

/** Searches DIR for a file with the given NAME
   and returns true if one exists, false otherwise.
   On success, sets *INODE to an inode for the file, otherwise to
   a null pointer.  The caller must close *INODE. */
bool
dir_lookup (const struct dir *dir, const char *name,
            struct inode **inode) 
{
  struct dir_entry e;

  ASSERT (dir != NULL);
  ASSERT (name != NULL);

  // dir_print(dir);

  if (lookup (dir, name, &e, NULL)){
    // printf("LOOKUP FOUND\n");
    *inode = inode_open (e.inode_sector);
  }
  else
    *inode = NULL;

  return *inode != NULL;
}

/** Adds a file named NAME to DIR, which must not already contain a
   file by that name.  The file's inode is in sector
   INODE_SECTOR.
   Returns true if successful, false on failure.
   Fails if NAME is invalid (i.e. too long) or a disk or memory
   error occurs. */
bool
dir_add (struct dir *dir, const char *name, block_sector_t inode_sector)
{
  struct dir_entry e;
  off_t ofs;
  bool success = false;

  ASSERT (dir != NULL);
  ASSERT (name != NULL);

  /* Check NAME for validity. */
  if (*name == '\0' || strlen (name) > NAME_MAX){
    // printf("NAME IS EMPTY OR TOO LONG\n");
    return false;
  }

  /* Check that NAME is not in use. */
  if (lookup (dir, name, NULL, NULL)){
    // printf("NAME ALREADY EXISTS\n");
    goto done;
  }
    

  /* Set OFS to offset of free slot.
     If there are no free slots, then it will be set to the
     current end-of-file.
     
     inode_read_at() will only return a short read at end of file.
     Otherwise, we'd need to verify that we didn't get a short
     read due to something intermittent such as low memory. */
  for (ofs = 0; inode_read_at (dir->inode, &e, sizeof e, ofs) == sizeof e;
       ofs += sizeof e) 
    if (!e.in_use)
      break;

  /* Write slot. */
  e.in_use = true;
  strlcpy (e.name, name, sizeof e.name);
  e.inode_sector = inode_sector;
  success = inode_write_at (dir->inode, &e, sizeof e, ofs) == sizeof e;
  // printf("SUCCESS %d\n", success);
  // printf("ADDED NAME %s WITH INODE SECTOR %d\n", name, inode_sector);
 done:
  return success;
}

/** Removes any entry for NAME in DIR.
   Returns true if successful, false on failure,
   which occurs only if there is no file with the given NAME. */
bool
dir_remove (struct dir *dir, const char *name) 
{
  struct dir_entry e;
  struct inode *inode = NULL;
  bool success = false;
  off_t ofs;

  ASSERT (dir != NULL);
  ASSERT (name != NULL);

  /* Find directory entry. */
  if (!lookup (dir, name, &e, &ofs))
    goto done;

  /* Open inode. */
  inode = inode_open (e.inode_sector);
  if (inode == NULL)
    goto done;

  /* Erase directory entry. */
  e.in_use = false;
  if (inode_write_at (dir->inode, &e, sizeof e, ofs) != sizeof e) 
    goto done;

  /* Remove inode. */
  inode_remove (inode);
  success = true;

 done:
  inode_close (inode);
  return success;
}

/** Reads the next directory entry in DIR and stores the name in
   NAME.  Returns true if successful, false if the directory
   contains no more entries. */
bool
dir_readdir (struct dir *dir, char name[NAME_MAX + 1])
{
  struct dir_entry e;

  while (inode_read_at (dir->inode, &e, sizeof e, dir->pos) == sizeof e) 
    {
      dir->pos += sizeof e;
      if (e.in_use)
        {
          strlcpy (name, e.name, NAME_MAX + 1);
          return true;
        } 
    }
  return false;
}

bool dir_readdir_syscall(struct inode *inode, char name[NAME_MAX+1]){
  struct dir *dir = dir_open(inode);
  if (dir == NULL){
    printf("dir_readdir_syscall: dir is null\n");
    call_exit();
  }
  bool result = dir_readdir(dir, name);
  dir_close(dir);
  return result;
}

void dir_print(struct dir *dir){
  char name[NAME_MAX+1];
  printf("STARTING PRINTING DIR\n");
  while (dir_readdir(dir, name)){
    printf("dir: %s\n");
  }
  printf("ENDING PRINTING DIR\n");
}

void dir_print_root(){
  struct dir *dir = dir_open_root();
  char name[NAME_MAX+1];
  printf("STARTING PRINTING DIR\n");
  while (dir_readdir(dir, name)){
    printf("dir: %s\n");
  }
  printf("ENDING PRINTING DIR\n");
  dir_close(dir);
}

bool find_parent_inode(char *dir_name, char **name, struct inode **inode){
  // CHANGE THIS
  struct dir *curr_dir;

  // print_cwd_list();
  // printf("DIR NAME %s\n", dir_name);
  
  struct thread *curr_thread = thread_current();
  struct inode *curr_dir_inode = NULL;
  // print_cwd_list();
  if (list_size(&curr_thread->curr_work_dir_list) == 0){
    curr_dir_inode = inode_open(ROOT_DIR_SECTOR);
    curr_dir = dir_open(curr_dir_inode);
  } else {
    struct list_elem *top_cwd_elem = list_rbegin(&curr_thread->curr_work_dir_list);
    struct curr_work_dir *top_cwd = list_entry(top_cwd_elem, struct curr_work_dir, list_elem);
    // printf("top cwd sector %d\n", top_cwd->dir_sector);
    curr_dir_inode = inode_open(top_cwd->dir_sector);
    curr_dir = dir_open(curr_dir_inode);
    // printf("CURR_DIR POINTER %p\n", curr_dir);
  }
  
  // printf("list size %d\n", list_size(&curr_thread->curr_work_dir_list));

  
  char *save_ptr;
  char *token_cur = strtok_r(dir_name, "/", &save_ptr);
  char *token_fut = strtok_r(NULL, "/", &save_ptr);
  bool dir_lookup_success = true;
  while (token_fut != NULL && dir_lookup_success){
    // printf("token cur: %s\n", token_cur);
    // dir_print(curr_dir);
    dir_lookup_success = dir_lookup(curr_dir, token_cur, &curr_dir_inode);
    dir_close(curr_dir);
    curr_dir = dir_open(curr_dir_inode);
    // printf("curr dir %p\n", curr_dir);
    
    token_cur = token_fut;
    token_fut = strtok_r(NULL, "/", &save_ptr);
  }
  // printf("end of tokenizing\n");
  if (dir_lookup_success == false){
    printf("dir look up failed\n");
    return false;
    // f->eax = false;
    // break;
  }
  // dir_print(curr_dir);
  *name = token_cur;
  *inode = curr_dir_inode;
  // printf("PARENT curr dir inode %p\n", curr_dir_inode);
  return true;
}

bool dir_makedir(char *dir_name){
  struct dir *curr_dir = dir_open_root();
  // printf("ROOT dir %p\n", curr_dir);
  struct inode *curr_dir_inode = NULL;
  char *save_ptr;
  char *token_cur = strtok_r(dir_name, "/", &save_ptr);
  char *token_fut = strtok_r(NULL, "/", &save_ptr);
  bool dir_lookup_success = true;
  while (token_fut != NULL && dir_lookup_success){
    // printf("token cur: %s\n", token_cur);
    dir_lookup_success = dir_lookup(curr_dir, token_cur, &curr_dir_inode);
    dir_close(curr_dir);
    curr_dir = dir_open(curr_dir_inode);
    // printf("curr dir %p\n", curr_dir);
    
    token_cur = token_fut;
    token_fut = strtok_r(NULL, "/", &save_ptr);
  }

  // printf("end of tokenizing\n");
  if (dir_lookup_success == false){
    printf("dir look up failed\n");
    return false;
    // f->eax = false;
    // break;
  }

  // printf("dir to add %s\n", token_cur);
  // printf("PARENT curr dir inode %p\n", curr_dir_inode);
  dir_create_new_dir(token_cur, curr_dir);
  
  // dir_print(curr_dir);
  // dir_print_root();

  dir_close(curr_dir);

  return true;
}

bool dir_chdir(char *ch_dir_name){
  // get the dir object of the cwd
  /*
  go through the ch_dir_name
  for every token:
    check if that token is in the curr directory, if so change the curr directory to that 
      add this new inode sector to the cwd list
    if its not,
      return false and print it (ISSUE, IF A PART OF THE CH_DIR IS VALID THEN IT WILL BE THE NEW CWD)
    if its .., print it and return false
  */
  struct thread *curr_thread = thread_current();
  struct list_elem *top_cwd_elem = list_rbegin(&curr_thread->curr_work_dir_list);
  struct curr_work_dir *top_cwd = list_entry(top_cwd_elem, struct curr_work_dir, list_elem);
  struct dir *curr_dir = dir_open(inode_open(top_cwd->dir_sector));
  // printf("root sector %d top_cwd directory sector %d\n", ROOT_DIR_SECTOR, top_cwd->dir_sector);

  struct inode *curr_dir_inode = NULL;
  char *save_ptr;
  char *token_cur = strtok_r(ch_dir_name, "/", &save_ptr);
  // char *token_fut = strtok_r(NULL, "/", &save_ptr);
  bool dir_lookup_success = true;
  while (token_cur != NULL && dir_lookup_success){
    // printf("token cur: %s\n", token_cur);
    dir_lookup_success = dir_lookup(curr_dir, token_cur, &curr_dir_inode);
    dir_close(curr_dir);

    if (dir_lookup_success == false){
      printf("COULDN'T FIND DIR IN CHDIR\n");
      return false;
    }
    
    // add the curr dir inode to the cwd list
    struct curr_work_dir *new_cwd = malloc(sizeof *new_cwd);
    new_cwd->dir_sector = inode_get_inumber(curr_dir_inode);
    list_push_back(&curr_thread->curr_work_dir_list, &new_cwd->list_elem);

    curr_dir = dir_open(curr_dir_inode);
    // printf("curr dir %p\n", curr_dir);
    
    // token_cur = token_fut;
    // token_fut = strtok_r(NULL, "/", &save_ptr);
    token_cur = strtok_r(NULL, "/", &save_ptr);
  }

  // print_cwd_list();
  dir_close(curr_dir);
  return true;
}

void print_cwd_list(){
  struct thread *curr_thread = thread_current();

  struct list_elem *elem;
  printf("START CWD LIST\n");
  for (elem = list_begin(&curr_thread->curr_work_dir_list); elem != list_end(&curr_thread->curr_work_dir_list); elem = list_next(elem)){
    struct curr_work_dir *cwd = list_entry(elem, struct curr_work_dir, list_elem);
    printf("cwd sector %d\n", cwd->dir_sector);
  }
  printf("END CWD LIST\n");
}