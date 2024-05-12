#ifndef PROJECT_THREAD_H
#define PROJECT_THREAD_H

#include "process.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef PCB *thread_t;

int thread_create (thread_t* handle, void(*start_routine)(void*),void* arg);

int _thread_create (thread_t* handle, void(*start_routine)(void*),void* arg);

int _thread_create_ (thread_t* handle, void(*start_routine)(void*), void* arg, void* stack_space);

int thread_exit();

void thread_dispatch();

int _thread_exit();

void _thread_dispatch();

#ifdef __cplusplus
}
#endif

#endif //PROJECT_THREAD_H
