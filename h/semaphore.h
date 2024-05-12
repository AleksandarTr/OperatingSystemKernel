#ifndef PROJECT_SEMAPHORE_H
#define PROJECT_SEMAPHORE_H

#include "../lib/hw.h"

#ifdef __cplusplus
extern "C" {
#endif

struct _sem;
typedef _sem* sem_t;

const int SEM_DEAD = -1;
const int TIMEOUT = -2;

int sem_open (sem_t* handle, unsigned init);
int _sem_open (sem_t* handle, unsigned init);

int sem_close (sem_t handle);
int _sem_close (sem_t handle);

int sem_wait (sem_t handle);
int _sem_wait (sem_t handle);

int sem_signal(sem_t handle);
int _sem_signal(sem_t handle);

int sem_timedwait(sem_t id, time_t timeout);
int _sem_timedwait(sem_t id, time_t timeout);

#ifdef __cplusplus
}
#endif

#endif //PROJECT_SEMAPHORE_H
