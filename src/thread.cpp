#include "../h/thread.h"
#include "../h/system.h"
#include "../h/memory.h"
#include "../h/syscall_c.h"
#include "../h/syscall_cpp.hpp"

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
    if(!handle) return -1;
    *handle = _create_process();
    if(!*handle) return -2;
    (*handle)->context.pc = (uint64) start_routine;
    (*handle)->context.a0 = (uint64) arg;
    (*handle)->context.ra = (uint64) &thread_exit;
    (*handle)->memory_header = _running_process->memory_header;
    _running_process->memory_header->ref_count++;
    _active_processes.put(*handle);
    return 0;
}

int _thread_create_ (thread_t* handle, void(*start_routine)(void*), void* arg, void* stack_space) {
    if(!handle) return -1;
    *handle = _create_process_without_stack();
    if(!*handle) return -2;
    (*handle)->context.sp = (uint64) stack_space;
    (*handle)->context.pc = (uint64) start_routine;
    (*handle)->context.ra = (uint64) &thread_exit;
    (*handle)->context.a0 = (uint64) arg;
    (*handle)->memory_header = _running_process->memory_header;
    _running_process->memory_header->ref_count++;
    _active_processes.put(*handle);
    return 0;
}

void thread_dispatch() {
    asm volatile("mv a0, %0\n"
                 "ecall" :: "r" (THREAD_DISPATCH));
}

void _thread_dispatch() {
    _pcb_node *node = _active_processes.get_node();
    if(node) {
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
    _memory_header *memory = _running_process->memory_header;
    int result = _kill_process(_running_process);
    if (result) {
        _running_process->context.a0 = result;
        return result;
    }

    if(--memory->ref_count == 0) {
        _free_chunk_list(memory->memory);
        _free_chunk((_internal_memory_chunk*) ((char*) memory - sizeof(_internal_memory_chunk)));
    }

    _running_process = _active_processes.get();
    _running_process->passed_time = 0;
    return 0;
}

void _time_sleep (time_t time) {
    _running_process->wait_time = time;
    _running_process->context.a0 = 0;
    if(time == 0) return;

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

Thread::Thread(void (*body)(void *), void *arg) : body(body), arg(arg) {}

Thread::Thread() : body(nullptr), arg(nullptr) {}

void Thread::_run(void *arg) {
    Thread *thread = (Thread*) arg;
    if(thread->body) thread->body(thread->arg);
    else thread->run();
}

int Thread::start() {
    if(started) return -3;
    started = true;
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
    while(!terminated) {
        time_t start_time = _global_timer;
        periodicActivation();
        time_t end_time = _global_timer;
        time_t elapsed_time = end_time - start_time;
        if(elapsed_time < period && !terminated) time_sleep(period - elapsed_time);
    }
}

void PeriodicThread::terminate() {
    terminated = true;
}