#include "../inc/thread.h"
#include "../inc/system.h"
#include "../inc/memory.h"
#include "../inc/syscall_c.h"
#include "../inc/syscall_cpp.hpp"

int thread_create (thread_t* handle, void(*start_routine)(void*),void* arg) {
    register int exit_code asm("a0");
    asm volatile("mv a3, a2\n"
                 "mv a2, a1\n"
                 "mv a1, a0\n"
                 "mv a0, %0\n"
                 "ecall" :: "r" (REGULAR_THREAD_CREATE));
    return exit_code;
};

int _thread_create (thread_t* handle, void(*start_routine)(void*),void* arg) {
    if(!handle) return -1; // Invalid argument
    if(!start_routine) return -1;
    *handle = _create_process();
    if(!*handle) return -2; // Could not allocate pcb for the thread
    (*handle)->context.pc = (uint64) start_routine; // Set the pc to the start of the start_routine
    (*handle)->context.a0 = (uint64) arg; // Set the first passed parameter to arg
    (*handle)->context.ra = (uint64) &thread_exit; // Make the thread call thread_exit when it finishes
    (*handle)->memory_header = _running_process->memory_header; // Make the thread's memory space the same as that of the running process
    _running_process->memory_header->ref_count++;
    _active_processes.put(*handle);
    return 0;
}

int _thread_create_ (thread_t* handle, void(*start_routine)(void*), void* arg, void* stack_space) {
    if(!handle) return -1; // Invalid argument
    if(!start_routine) return -1;
    *handle = _create_process_without_stack();
    if(!*handle) return -2; // Could not allocate pcb for the thread
    (*handle)->context.sp = (uint64) stack_space; // Set the stack pointer to the provided stack space
    (*handle)->context.pc = (uint64) start_routine; // Set the pc to the start of the start_routine
    (*handle)->context.ra = (uint64) &thread_exit; // Make the thread call thread_exit when it finishes
    (*handle)->context.a0 = (uint64) arg; // Set the first passed parameter to arg
    (*handle)->memory_header = _running_process->memory_header; // Make the thread's memory space the same as that of the running process
    _running_process->memory_header->ref_count++;
    _active_processes.put(*handle);
    return 0;
}

void thread_dispatch() {
    asm volatile("mv a0, %0\n"
                 "ecall" :: "r" (THREAD_DISPATCH));
}

void _thread_dispatch() {
    _pcb_node *node = _active_processes.get_node(); //Remove a node from the active processes
    if(node) { // If there is only one active process, there will be no nodes in hte _active_processes
        //If there are other active processes, set it as the running process and put the previous running process into the queue
        _process_control_block *next_running = node->pcb;
        node->pcb = _running_process;
        _active_processes.put_node(node);
        _running_process = next_running;
    }
    _running_process->passed_time = 0;
}

int thread_exit() {
    register int exit_code asm("a0");
    asm volatile("mv a0, %0\n"
                 "ecall" :: "r" (THREAD_EXIT));
    return exit_code;
}

int _thread_exit() {
    if(--_running_process->memory_header->ref_count == 0) { // If no process points to the memory header, clear all its chunks and deallocate it
        _free_chunk_list(_running_process->memory_header->memory);
        _free_chunk((_internal_memory_chunk*) ((char*) _running_process->memory_header - sizeof(_internal_memory_chunk)));
    }

    int result = _kill_process(_running_process);
    if (result) _running_process->context.a0 = result;  // If for some reason the kernel could not kill the process

    //Change the running process
    _running_process = _active_processes.get();
    _running_process->passed_time = 0;
    return 0;
}

void _time_sleep (time_t time) {
    _running_process->wait_time = time;
    _running_process->context.a0 = 0;
    if(time == 0) return; // If the time is 0 don't suspend the process

    //Suspend the process
    _pcb_node *node = _active_processes.get_node();
    _process_control_block* next_running = node->pcb;
    node->pcb = _running_process;
    _waiting_processes.put_node(node);
    _running_process = next_running;
    _running_process->passed_time = 0;
}

int time_sleep (time_t) {
    register int exit_code asm("a0");
    asm volatile("mv a1, a0\n"
                 "mv a0, %0\n"
                 "ecall" :: "r" (TIME_SLEEP));
    return exit_code;
}

Thread::Thread(void (*body)(void *), void *arg) : myHandle(nullptr), body(body), arg(arg) {}

Thread::Thread() : myHandle(nullptr), body(nullptr), arg(nullptr) {}

void Thread::_run(void *arg) { //Stub function to polymorphicly call the appropriate run
    Thread *thread = (Thread*) arg;
    if(thread->body) thread->body(thread->arg);
    else thread->run();
}

int Thread::start() {
    if(myHandle) return -3; // Don't allow the thread to be started multiple times
    return thread_create(&myHandle, Thread::_run, this);
}

void Thread::dispatch() {
    thread_dispatch();
}

int Thread::sleep(time_t time) {
    return time_sleep(time);
}

Thread::~Thread() {}

PeriodicThread::PeriodicThread(time_t period) : Thread(), period(period) {}

void PeriodicThread::run() {
    while(true) {
        time_t start_time = _global_timer;
        periodicActivation();
        time_t end_time = _global_timer;
        time_t elapsed_time = end_time - start_time; // Make the thread sleep if the elapsed time is smaller than the period, otherwise don't wait
        if(elapsed_time < period) time_sleep(period - elapsed_time);
    }
}

void PeriodicThread::terminate() {
    thread_t *id = (thread_t*) this;
    if(!id || !*++id) return;
    if(*id == _running_process) thread_exit();
    else (*id)->context.pc = (uint64) &thread_exit;
}