#ifndef PROJECT_SEMAPHORE_H
#define PROJECT_SEMAPHORE_H

#include "../lib/hw.h"
#include "../h/process.h"

struct _sem {
    unsigned value;
    _process_queue blocked; // Queue of all processes blocked at this semaphore
};

typedef _sem* sem_t;

const int SEM_DEAD = -1;
const int TIMEOUT = -2;

int _sem_open (sem_t* handle, unsigned init); // Internal function called with the syscall for sem_open

int _sem_close (sem_t handle); // Internal function called with the syscall for sem_close

void _sem_wait (sem_t handle); // Internal function called with the syscall for sem_wait

int _sem_signal(sem_t handle); // Internal function called with the syscall for sem_signal

void _sem_timedwait(sem_t id, time_t timeout); // Internal function called with the syscall for sem_timedwait

int _sem_trywait(sem_t id); // Internal function called with the syscall for sem_trywait

#endif //PROJECT_SEMAPHORE_H
