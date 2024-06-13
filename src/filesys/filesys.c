#include "filesys/filesys.h"
#include <debug.h>
#include <stdio.h>
#include <string.h>
#include "filesys/file.h"
#include "filesys/free-map.h"
#include "filesys/inode.h"
#include "filesys/directory.h"

/** Partition that contains the file system. */
struct block *fs_device;

static void do_format (void);

/** Initializes the file system module.
   If FORMAT is true, reformats the file system. */
void
filesys_init (bool format) 
{
  fs_device = block_get_role (BLOCK_FILESYS);
  if (fs_device == NULL)
    PANIC ("No file system device found, can't initialize file system.");

  inode_init ();
  free_map_init ();

  if (format) 
    do_format ();

  free_map_open ();
}

/** Shuts down the file system module, writing any unwritten data
   to disk. */
void
filesys_done (void) 
{
  free_map_close ();
}

/** Creates a file named NAME with the given INITIAL_SIZE.
   Returns true if successful, false otherwise.
   Fails if a file named NAME already exists,
   or if internal memory allocation fails. */
bool
filesys_create (const char *name, off_t initial_size) 
{
  // printf("NAME %s\n", name);
  char *actual_file_name = NULL;
  struct inode *inode = NULL;
  bool find_parent_inode_result = find_parent_inode(name, &actual_file_name, &inode);
  // printf("RESULT %d inode pointer %p actual file name %s\n", find_parent_inode_result, inode, actual_file_name);

  block_sector_t inode_sector = 0;
  struct dir *dir = NULL;
  // struct dir *dir = dir_open_root ();
  // struct dir *dir = inode == NULL ? dir_open_root() ? dir_open(inode);
  if (inode == NULL){
    dir = dir_open_root();
  } else {
    dir = dir_open(inode);
  }

  // dir_print(dir);

  bool success = dir != NULL;
  if (success == false){
    printf("dir is null\n");
    dir_close (dir);
    return false;
  }
  success = free_map_allocate (1, &inode_sector);
  if (success == false){
    printf("free map allocate failed\n");
    dir_close (dir);
    return false;
  }
  success = inode_create (inode_sector, initial_size, false);
  if (success == false){
    printf("inode create failed\n");
    dir_close (dir);
    return false;
  }
  success = dir_add (dir, actual_file_name, inode_sector);
  if (success == false){
    // printf("dir add failed\n");
    if (inode_sector != 0){
      free_map_release (inode_sector, 1);
    }
    dir_close (dir);
    return false;
  }

  return success;

  // bool success = (dir != NULL
  //                 && free_map_allocate (1, &inode_sector)
  //                 && inode_create (inode_sector, initial_size, false)
  //                 && dir_add (dir, name, inode_sector));
  // if (!success && inode_sector != 0) 
  //   free_map_release (inode_sector, 1);
  // dir_close (dir);

  // return success;
}

/** Opens the file with the given NAME.
   Returns the new file if successful or a null pointer
   otherwise.
   Fails if no file named NAME exists,
   or if an internal memory allocation fails. */
struct file *
filesys_open (const char *name)
{
  // printf("NAME %s\n", name);
  char *actual_file_name = NULL;
  struct inode *parent_inode = NULL;
  bool find_parent_inode_result = find_parent_inode(name, &actual_file_name, &parent_inode);
  // printf("RESULT %d inode pointer %p actual file name %s\n", find_parent_inode_result, parent_inode, actual_file_name);

  if (find_parent_inode_result == false){
    // printf("FIND PARENT INODE FAILED\n");
    return NULL;
  }
  // THIS IS IF YOU ARE BEING PASSED /, WHICH MEANS IT WANTS YOU TO OPEN THE ROOT DIR
  if (actual_file_name == NULL){
    // printf("opening root dir\n");
    return file_open(parent_inode);
  }

  // struct dir *dir = dir_open_root ();
  // struct inode *inode = NULL;
  struct dir *dir = NULL;

  if (parent_inode == NULL){
    dir = dir_open_root();
  } else {
    dir = dir_open(parent_inode);
  }
  // dir_print(dir);

  struct inode *file_inode = NULL;

  if (dir != NULL)
    dir_lookup (dir, actual_file_name, &file_inode);
  dir_close (dir);

  // printf("NAME %s\n", name);

  // printf("file inode %p\n", file_inode);

  return file_open (file_inode);
}

/** Deletes the file named NAME.
   Returns true if successful, false on failure.
   Fails if no file named NAME exists,
   or if an internal memory allocation fails. */
bool
filesys_remove (const char *name) 
{
  struct dir *dir = dir_open_root ();
  bool success = dir != NULL && dir_remove (dir, name);
  dir_close (dir); 

  return success;
}

/** Formats the file system. */
static void
do_format (void)
{
  printf ("Formatting file system...");
  free_map_create ();
  if (!dir_create (ROOT_DIR_SECTOR, 16))
    PANIC ("root directory creation failed");
  free_map_close ();
  printf ("done.\n");
}
