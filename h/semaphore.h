#ifndef PROJECT_SEMAPHORE_H
#define PROJECT_SEMAPHORE_H

#include "../lib/hw.h"
#include "../h/process.h"

struct _sem {
    unsigned value;
    _process_queue blocked;
};

typedef _sem* sem_t;

const int SEM_DEAD = -1;
const int TIMEOUT = -2;

int _sem_open (sem_t* handle, unsigned init);

int _sem_close (sem_t handle);

void _sem_wait (sem_t handle);

int _sem_signal(sem_t handle);

void _sem_timedwait(sem_t id, time_t timeout);

int _sem_trywait(sem_t id);

#endif //PROJECT_SEMAPHORE_H
