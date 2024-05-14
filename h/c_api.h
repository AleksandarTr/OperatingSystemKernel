#ifndef PROJECT_C_API_H
#define PROJECT_C_API_H

#include "../lib/hw.h"

#ifdef __cplusplus
extern "C" {
#endif

struct _sem;
typedef _sem* sem_t;

struct _process_control_block;
typedef _process_control_block* thread_t;

void *mem_alloc(size_t size);

int mem_free(void *);

int thread_create (thread_t* handle, void(*start_routine)(void*),void* arg);

int thread_exit();

void thread_dispatch();

int sem_open (sem_t* handle, unsigned init);

int sem_close (sem_t handle);

int sem_wait (sem_t handle);

int sem_signal(sem_t handle);

#ifdef __cplusplus
}
#endif

#endif
