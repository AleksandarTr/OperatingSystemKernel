#ifndef PROJECT_SYSCALL_C_H
#define PROJECT_SYSCALL_C_H

#include "../lib/hw.h"

#ifdef __cplusplus
extern "C" {
#endif

struct _sem; // Internal structure for a semaphore
typedef _sem* sem_t; // Pointer to the internal structure for a semaphore

struct _process_control_block; // Internal structure for a process
typedef _process_control_block* thread_t; // Pointer to the internal structure for a process

/*Syscall for allocating a fragment of memory of size bytes
 *Returns a pointer to the start of the allocated space
 *If the allocation failed returns a NULL*/
void *mem_alloc(size_t size);

/*Syscall for freeing a fragment of memory passed as the argument and previously allocated with mem_alloc
 *If the deallocation succeeded, returns 0
 *Otherwise the function returns the following errors:
 *-1 for a specific internal error
 *-2 for not being able to deallocate the chunk in which the fragment is located
 *-3 if the provided argument is invalid
 *-4 if the provided fragment is already deallocated
 *-5 if the fragment does not belong to the calling process
 *-6 if the fragment's metadata is corrupted
 *-7 if the chunk in which the fragment is located is corrupted
 *If an invalid argument was provided, but not detected, it is very likely to corrupt the allocation metadata*/
int mem_free(void *);

/*Syscall for creating a new thread, which will call the start_routine with the provided arg
 *If the creation succeeds, it will store a pointer to the thread in the handle and return 0
 *Otherwise the function returns the following errors:
 *-1 if one of the provided arguments is invalid
 *-2 if the process' metadata could not be allocated in the memory*/
int thread_create (thread_t* handle, void(*start_routine)(void*),void* arg);

/*Syscall for ceasing the currently running thread
 *If the function succeeds, it will return 0
 *Otherwise the function returns the following errors:
 *-1 if the internal metadata for the process has been corrupted
 *-2 for not being able to deallocate the chunk in which the thread metadata is located
 *-3 if the internal pointer to the currently running process has been corrupted*/
int thread_exit();

/*Syscall for changing the context to the next process in the queue for execution, which could also be the currently running process
 *The function never fails*/
void thread_dispatch();

/*Syscall for creating a semaphore with a value of init and storing a pointer to it in the provided handle
 *If the function succeeds, the pointer to the semaphore is stored in the handle and 0 is returned
 *Otherwise the function returns the following errors:
 *-1 if the provided argument is invalid
 *-2 if the kernel could not allocate space for the semaphore*/
int sem_open (sem_t* handle, unsigned init);

/*Syscall for deallocating the semaphore pointed to by the handle and unblocking all the processes it suspended
 *If the function succeeds, it returns 0
 *Otherwise the function returns the following errors:
 *-1 if the provided argument is invalid
 *the same error codes as mem_free*/
int sem_close (sem_t handle);

/*Syscall for locking the semaphore pointed to by the handle or being suspended by it if it's already locked
 *If the process locked the semaphore or was suspended and unblocked by a sem_signal, the function returns 0
 *If the process was suspended by the semaphore and the semaphore was closed with sem_close, the function returns -1
 *If an invalid argument is passed the function returns -3
 *If anything other than a pointer to a semaphore is provided, memory corruption is highly likely*/
int sem_wait (sem_t handle);

/*Syscall for incrementing the value of the semaphore if no process is suspended by it, otherwise for unblocking a suspended process
 *If the function succeeds, it returns 0
 *If the provided argument is invalid, the function returns -1
 *If anything other than a pointer to a semaphore is provided, memory corruption is highly likely*/
int sem_signal(sem_t handle);

/*Syscall for locking the semaphore pointed to by the handle or being suspended by it if it's already locked for timeout time periods of 100 ms
 *If the process locked the semaphore or was suspended and unblocked by a sem_signal, the function returns 0
 *If the process was suspended by the semaphore and the semaphore was closed with sem_close, the function returns -1
 *If the timeout period has passed, the process gets unblocked and the function returns -2
 *If an invalid argument is passed the function returns -3
 *If anything other than a pointer to a semaphore is provided, memory corruption is highly likely*/
int sem_timedwait(sem_t id, time_t timeout);

/*Syscall for locking the semaphore if it's not locked, otherwise the function does nothing
 *If the semaphore was locked, it returns 0
 *If the semaphore was not locked, it returns 1
 *If an invalid argument is passed the function returns -
 *If anything other than a pointer to a semaphore is provided, memory corruption is highly likely*/
int sem_trywait(sem_t id);

/*Syscall for suspending the currently running process for the provided number of time periods of 100 ms
 *The function always returns 0*/
int time_sleep (time_t);

const int EOF = -1;

/*Syscall for getting a character from tne console
 *If the function succeeds, it returns a positive number representing an ASCII character
 *If it fails, it returns EOF*/
char getc ();

/*Syscall for printing the provided character in the console
 *The function always succeeds*/
void putc (char);

#ifdef __cplusplus
}
#endif

#endif
