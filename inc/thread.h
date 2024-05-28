#ifndef PROJECT_THREAD_H
#define PROJECT_THREAD_H

#include "process.h"

typedef _process_control_block *thread_t;

int _thread_create (thread_t* handle, void(*start_routine)(void*),void* arg); // Internal function called with the syscall for thread_create through a function

int _thread_create_ (thread_t* handle, void(*start_routine)(void*), void* arg, void* stack_space); // Internal function called with the syscall for thread_create

int _thread_exit(); // Internal function called with the syscall for thread_exit

void _thread_dispatch(); // Internal function called with the syscall for thread_dispatch

void _time_sleep (time_t); // Internal function called with the syscall for tine_sleep

#endif
