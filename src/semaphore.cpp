#include "../inc/semaphore.h"
#include "../inc/process.h"
#include "../inc/memory.h"
#include "../inc/system.h"
#include "../inc/syscall_c.h"
#include "../inc/syscall_cpp.hpp"

int _sem_open (sem_t* handle, unsigned init) {
    if(!handle) return -1; // Invalid argument
    *handle = (sem_t) _mem_alloc(sizeof(_sem));
    if(!*handle) return -2; // Could not allocate space for the semaphore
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
    if(!handle) return -1; // Invalid argument
    _process_queue blocked_copy = handle->blocked; // Make a copy of the queue to unblock all processes inside it
    int result = _mem_free(handle);
    if(result) return result; // Could not deallocate the semaphore

    while(_pcb_node* blocked_node = blocked_copy.get_node()) {
        blocked_node->pcb->context.a0 = SEM_DEAD; // Set the return of the called waiting function to SEM_DEAD
        if(blocked_node->pcb->wait_time) _waiting_processes.remove(blocked_node->pcb);
        _active_processes.put_node(blocked_node);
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

//Block the currently running process and put it inside the blocked queue of the provided semaphore
inline void block_process(sem_t handle) {
    _running_process->blocked_queue = &handle->blocked;
    _pcb_node* node = _active_processes.get_node();
    _process_control_block* next_running = node->pcb;
    node->pcb = _running_process;
    handle->blocked.put_node(node);
    _running_process = next_running;
    _running_process->passed_time = 0;
}

void _sem_wait (sem_t handle) {
    //Invalid argument
    if(!handle) {
        _running_process->context.a0 = -3;
        return;
    }

    if(handle->value > 0) { // The process locks the semaphore and doesn't get suspended
        handle->value--;
        _running_process->context.a0 = 0;
    }
    else block_process(handle); // The process gets suspended
}

int sem_wait(sem_t) {
    register int exit_code asm("a0");
    asm volatile("mv a1, a0\n"
                 "mv a0, %0\n"
                 "ecall" :: "r" (SEM_WAIT));
    return exit_code;
}

int _sem_signal(sem_t handle) {
    if(!handle) return -1; // Invalid argument

    if(handle->blocked.empty()) handle->value++; // If there are no blocked processes, increment semaphore value
    else {
        //Otherwise unblock one process
        _pcb_node* blocked_node = handle->blocked.get_node();
        _active_processes.put_node(blocked_node);
        blocked_node->pcb->context.a0 = 0;
        blocked_node->pcb->blocked_queue = nullptr;

        //If the process was suspended with sem_timedwait, remove it from waiting processes
        if(blocked_node->pcb->wait_time) {
            _waiting_processes.remove(blocked_node->pcb);
            blocked_node->pcb->wait_time = 0;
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
    if(!handle) { // Invalid argument
        _running_process->context.a0 = -3;
        return;
    }

    if(handle->value > 0) { // The semaphore gets locked and the process doesn't get suspended
        handle->value--;
        _running_process->context.a0 = 0;
        return;
    }

    if(timeout == 0) { // The semaphore doesn't get locked, but the process doesn't get suspended because it immediately timed out
        _running_process->context.a0 = TIMEOUT;
        return;
    }

    //Process gets put into the semaphore and the timed suspended queue
    _running_process->blocked_queue = &handle->blocked;
    _running_process->wait_time = timeout;
    _waiting_processes.put(_running_process);
    _running_process->context.a0 = 0;
    block_process(handle);
}

int _sem_trywait(sem_t handle) {
    if(!handle) return -3; // invalid argument

    if(handle->value > 0) { // The semaphore gets locked
        handle->value--;
        return 0;
    }
    else return 1; // The semaphore doesn't get locked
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