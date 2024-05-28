#ifndef PROJECT_PROCESS_H
#define PROJECT_PROCESS_H

#include "../lib/hw.h"

//All user available registers
struct _process_context {
    uint64 ra, sp, gp, tp, t0, t1, t2, s0, s1, a0, a1, a2, a3, a4, a5, a6, a7, s2, s3, s4, s5, s6, s7, s8, s9, s10, s11, t3, t4, t5, t6;
    uint64 pc;
};

//All user available registers with their general rx name
struct _general_process_context {
    uint64 r1, r2, r3, r4, r5, r6, r7, r8, r9, r10, r11, r12, r13, r14, r15, r16, r17, r18, r19, r20, r21, r22, r23, r24, r25, r26, r27, r28, r29, r30, r31;
    uint64 pc;
};

struct _process_control_block;

//Node for holding the pcb in the process queue
struct _pcb_node {
    _process_control_block* pcb;
    _pcb_node* next;
    _pcb_node* prev;
};

//Queue for holding the active and suspended processes
struct _process_queue {
    _pcb_node *head = nullptr;
    _pcb_node *rear = nullptr;

    //Allocates a new node and inserts it into the queue
    void put(_process_control_block* val);

    //Finds and removes a node out of order and deallocates it; if the pcb is not inside the queue, has no effect
    void remove(_process_control_block* pcb);

    bool empty();

    //Deallocates the front node and returns the pcb inside it
    _process_control_block* get();

    //Returns the front node without deallocating it
    _pcb_node* get_node();

    //Puts a node at the back of the queue without allocating a new one
    void put_node(_pcb_node*);

    //Removes an out-of-order node without deallocating it
    void remove_node(_pcb_node*);
};

struct _allocation_memory_chunk;

//Header of the allocatable memory to which all threads inside a heavy process point to
struct _memory_header {
    uint64 ref_count; //The number of threads which point to the header
    _allocation_memory_chunk* memory; // The pointer to the first chunk in the allocated memory linked list
};

//Metadata about a process (regardless if it's heavy or light)
struct _process_control_block {
    union {
        _process_context context;
        _general_process_context general_context;
    }; //Process context
    uint64 mode : 1; // Process privilege mode (0 - user process, 1 - privileged process)
    uint64 pid : (sizeof(size_t) * 8 - 1); // Process identification; unused in this iteration of the kernel
    _memory_header *memory_header;
    void *pcb_memory_chunk; // Pointer to the memory chunk in which the pcb is

    time_t wait_time; // The time during which the process is suspended
    _process_queue* blocked_queue; // The semaphore queue inside which the process is blocked

    time_t time_slice; // The max time which the process may run before its asynchronously changed
    time_t passed_time; // The time which passed since the kernel switched to its context
};

extern _process_queue _active_processes; // Queue of all the processes ready to run

extern _process_queue _waiting_processes; // Queue of all the processes which were suspended for a period of time

extern _process_control_block *_running_process; // Pointer to the currently running process

extern _process_control_block *_kernel_process; // Pointer to the kernel process

_process_control_block* _create_process(); // Create a process with a stack and without a memory space without putting it into any queue

_process_control_block* _create_process_without_stack(); // Create a process without a stack  and without a memory space without putting it into any queue

_process_control_block* _create_heavy_process(void (*)()); // Create a process with its memory space and put it into the active processes queue

int _kill_process(_process_control_block*); // Remove a processes from all queues and deallocate it

void _init_kernel_process();

#endif
