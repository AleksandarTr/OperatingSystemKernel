#include "../h/thread.h"

int thread_create (thread_t* handle, void(*start_routine)(void*),void* arg) {
    if(!handle) return -1;
    *handle = createProcess();
    if(!*handle) return -2;
    (*handle)->context.pc = (uint64) start_routine;
    (*handle)->context.a0 = (uint64) arg;
    (*handle)->context.ra = (uint64) &thread_exit;
    (*handle)->memory = runningProcess->memory;
    activeProcesses.put(*handle);
    return 0;
}

int thread_create_ (thread_t* handle, void(*start_routine)(void*), void* arg, void* stack_space) {
    if(!handle) return -1;
    *handle = createProcessWithoutStack();
    if(!*handle) return -2;
    (*handle)->context.sp = (uint64) stack_space;
    (*handle)->context.pc = (uint64) start_routine;
    (*handle)->context.ra = (uint64) &thread_exit;
    (*handle)->context.a0 = (uint64) arg;
    (*handle)->memory = runningProcess->memory;
    activeProcesses.put(*handle);
    return 0;
}

void thread_dispatch() {
    asm volatile("li a0, 0x13\n"
                 "ecall");
}

int thread_exit() {
    register int exitCode asm("a0");
    asm volatile("li a0, 0x12\n"
                 "ecall");
    return exitCode;
}