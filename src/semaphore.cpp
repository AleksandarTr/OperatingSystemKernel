#include "../h/semaphore.h"
#include "../h/process.h"
#include "../h/memory.h"
#include "../h/system.h"
#include "../h/c_api.h"

struct _sem {
    unsigned value;
    ProcessQueue blocked;
};

int _sem_open (sem_t* handle, unsigned init) {
    if(!handle) return -1;
    *handle = (sem_t) _mem_alloc(sizeof(_sem));
    if(!*handle) return -2;
    (*handle)->value = init;
    (*handle)->blocked.head = nullptr;
    (*handle)->blocked.rear = nullptr;
    return 0;
}

int sem_open(sem_t* handle, unsigned init) {
    register int exitCode asm("a0");
    asm volatile("mv a2, a1\n"
                 "mv a1, a0\n"
                 "mv a0, %0\n"
                 "ecall" :: "r" (SEM_OPEN));
    return exitCode;
}

int _sem_close (sem_t handle) {
    ProcessQueue blockedCopy = handle->blocked;
    int result = _mem_free(handle);
    if(result) return result;

    while(PCB* blockedProcess = blockedCopy.get()) {
        activeProcesses.put(blockedProcess);
        blockedProcess->context.a0 = SEM_DEAD;
    }

    return 0;
}

int sem_close (sem_t) {
    register int exitCode asm("a0");
    asm volatile("mv a1, a0\n"
                 "mv a0, %0\n"
                 "ecall" :: "r" (SEM_CLOSE));
    return exitCode;
}

inline void blockProcess(sem_t handle) {
    handle->blocked.put(runningProcess);
    runningProcess = activeProcesses.get();
    runningProcess->passedTime = 0;
}

void _sem_wait (sem_t handle) {
    if(handle->value > 0) {
        handle->value--;
        runningProcess->context.a0 = 0;
    }
    else blockProcess(handle);
}

int sem_wait(sem_t) {
    register int exitCode asm("a0");
    asm volatile("mv a1, a0\n"
                 "mv a0, %0\n"
                 "ecall" :: "r" (SEM_WAIT));
    return exitCode;
}

int _sem_signal(sem_t handle) {
    if(handle->blocked.empty()) handle->value++;
    else {
        PCB* unblockedProcess = handle->blocked.get();
        activeProcesses.put(unblockedProcess);
    }
    return 0;
}

int sem_signal(sem_t) {
    register int exitCode asm("a0");
    asm volatile("mv a1, a0\n"
                 "mv a0, %0\n"
                 "ecall" :: "r" (SEM_SIGNAL));
    return exitCode;
}

int _sem_timedwait(sem_t handle, time_t timeout) {
    if(timeout == 0) return TIMEOUT;
    if(handle->value > 0) {
        handle->value--;
        return 0;
    }

    runningProcess->blockedQueue = &handle->blocked;
    runningProcess->waitTime = timeout;
    waitingProcesses.put(runningProcess);
    handle->blocked.put(runningProcess);
    return 0;
}
