#ifndef PROJECT_THREAD_H
#define PROJECT_THREAD_H

#include "process.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef _process_control_block *thread_t;

int _thread_create (thread_t* handle, void(*start_routine)(void*),void* arg);

int _thread_create_ (thread_t* handle, void(*start_routine)(void*), void* arg, void* stack_space);

int _thread_exit();

void _thread_dispatch();

void _time_sleep (time_t);

#ifdef __cplusplus
}
#endif

#endif //PROJECT_THREAD_H
