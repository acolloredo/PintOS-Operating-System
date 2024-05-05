#ifndef USERPROG_FILE_LOCK
#define USERPROG_FILE_LOCK

void init_file_lock(void);
void acquire_file_lock(void);
void release_file_lock(void);

#endif
