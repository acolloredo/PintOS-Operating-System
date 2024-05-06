#ifndef USERPROG_SYSCALL_H
#define USERPROG_SYSCALL_H

#include "threads/interrupt.h"
#include <stdio.h>

/** Process identifier. */
typedef int pid_t;
#define PID_ERROR ((pid_t)-1)

void syscall_init(void);

void *memcpy_push(void *esp_, const void *src_, size_t size);
void *push_str(void **esp, char *string);
void *push_gen(void **esp, void *src, size_t size);

void *memcpy_pop(void *esp_, void *dst_, size_t size);
void *pop_str(void **esp, void *dst);
void *pop_gen(void **esp, void *dst, size_t size);

void verify_mem(const void *vaddr);
void call_exit(void);

#endif /**< userprog/syscall.h */
