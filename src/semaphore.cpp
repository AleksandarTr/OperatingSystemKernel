#include "../h/semaphore.h"
#include "../h/process.h"
#include "../h/memory.h"
#include "../h/system.h"
#include "../h/syscall_c.hpp"
#include "../h/syscall_cpp.hpp"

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

    while(_process_control_block* blockedProcess = blocked_copy.transfer(&_active_processes))
        blockedProcess->context.a0 = SEM_DEAD;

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
        _process_control_block* pcb = handle->blocked.transfer(&_active_processes);
        pcb->context.a0 = 0;
        if(pcb->blocked_queue) {
            pcb->blocked_queue = nullptr;
            pcb->wait_time = 0;
            _waiting_processes.remove(pcb);
        }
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

void _sem_timedwait(sem_t handle, time_t timeout) {
    if(handle->value > 0) {
        handle->value--;
        _running_process->context.a0 = 0;
        return;
    }
    if(timeout == 0) {
        _running_process->context.a0 = TIMEOUT;
        return;
    }

    _running_process->blocked_queue = &handle->blocked;
    _running_process->wait_time = timeout;
    _waiting_processes.put(_running_process);
    blockProcess(handle);
    _running_process->context.a0 = 0;
}

int _sem_trywait(sem_t handle) {
    if(handle->value > 0) {
        handle->value--;
        return 0;
    }
    else return 1;
}

int sem_timedwait(sem_t id, time_t timeout) {
    register int exit_code asm("a0");
    asm volatile("mv a2, a1\n"
                 "mv a1, a0\n"
                 "mv a0, %0\n"
                 "ecall" :: "r" (SEM_TIMED_WAIT));
    return exit_code;
}

int sem_trywait(sem_t id) {
    register int exit_code asm("a0");
    asm volatile("mv a1, a0\n"
                 "mv a0, %0\n"
                 "ecall" :: "r" (SEM_TRY_WAIT));
    return exit_code;
}

Semaphore::Semaphore(unsigned int init) {
    sem_open(&myHandle, init);
}

Semaphore::~Semaphore() {
    sem_close(myHandle);
}

int Semaphore::wait() {
    return sem_wait(myHandle);
}

int Semaphore::signal() {
    return sem_signal(myHandle);
}

int Semaphore::timedWait(time_t time) {
    return sem_timedwait(myHandle, time);
}

int Semaphore::tryWait() {
    return sem_trywait(myHandle);
}