#include "../h/semaphore.h"
#include "../h/process.h"
#include "../h/memory.h"
#include "../h/system.h"
#include "../h/c_api.h"

struct _sem {
    unsigned value;
    _process_queue blocked;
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
    register int exit_code asm("a0");
    asm volatile("mv a2, a1\n"
                 "mv a1, a0\n"
                 "mv a0, %0\n"
                 "ecall" :: "r" (SEM_OPEN));
    return exit_code;
}

int _sem_close (sem_t handle) {
    _process_queue blocked_copy = handle->blocked;
    int result = _mem_free(handle);
    if(result) return result;

    while(_process_control_block* blockedProcess = blocked_copy.get()) {
        _active_processes.put(blockedProcess);
        blockedProcess->context.a0 = SEM_DEAD;
    }

    return 0;
}

int sem_close (sem_t) {
    register int exit_code asm("a0");
    asm volatile("mv a1, a0\n"
                 "mv a0, %0\n"
                 "ecall" :: "r" (SEM_CLOSE));
    return exit_code;
}

inline void blockProcess(sem_t handle) {
    handle->blocked.put(_running_process);
    _running_process = _active_processes.get();
    _running_process->passed_time = 0;
}

void _sem_wait (sem_t handle) {
    if(handle->value > 0) {
        handle->value--;
        _running_process->context.a0 = 0;
    }
    else blockProcess(handle);
}

int sem_wait(sem_t) {
    register int exit_code asm("a0");
    asm volatile("mv a1, a0\n"
                 "mv a0, %0\n"
                 "ecall" :: "r" (SEM_WAIT));
    return exit_code;
}

int _sem_signal(sem_t handle) {
    if(handle->blocked.empty()) handle->value++;
    else {
        _process_control_block* unblocked_process = handle->blocked.get();
        _active_processes.put(unblocked_process);
    }
    return 0;
}

int sem_signal(sem_t) {
    register int exit_code asm("a0");
    asm volatile("mv a1, a0\n"
                 "mv a0, %0\n"
                 "ecall" :: "r" (SEM_SIGNAL));
    return exit_code;
}

int _sem_timedwait(sem_t handle, time_t timeout) {
    if(timeout == 0) return TIMEOUT;
    if(handle->value > 0) {
        handle->value--;
        return 0;
    }

    _running_process->blocked_queue = &handle->blocked;
    _running_process->wait_time = timeout;
    _waiting_processes.put(_running_process);
    handle->blocked.put(_running_process);
    return 0;
}
