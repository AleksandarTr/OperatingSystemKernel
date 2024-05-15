#ifndef PROJECT_PROCESS_H
#define PROJECT_PROCESS_H

#include "../lib/hw.h"

#ifdef __cplusplus
extern "C" {
#endif

struct _process_context {
    uint64 ra, sp, gp, tp, t0, t1, t2, s0, s1, a0, a1, a2, a3, a4, a5, a6, a7, s2, s3, s4, s5, s6, s7, s8, s9, s10, s11, t3, t4, t5, t6;
    uint64 pc;
};

struct _general_process_context {
    uint64 r1, r2, r3, r4, r5, r6, r7, r8, r9, r10, r11, r12, r13, r14, r15, r16, r17, r18, r19, r20, r21, r22, r23, r24, r25, r26, r27, r28, r29, r30, r31;
    uint64 pc;
};

struct _process_control_block;

struct _pcb_node {
    _process_control_block* pcb;
    _pcb_node* next;
    _pcb_node* prev;
};

struct _process_queue {
    _pcb_node *head = nullptr;
    _pcb_node *rear = nullptr;

    void put(_process_control_block* val);

    void remove(_process_control_block* pcb);

    bool empty();

    _process_control_block* get();

    _process_control_block* get_put(_process_control_block *pcb);

    _process_control_block* transfer(_process_queue* queue);

    void remove_transfer(_pcb_node *rem, _process_queue* queue);
};

struct _memory_header {
    uint64 ref_count;
    void* memory;
};

struct _process_control_block {
    union {
        _process_context context;
        _general_process_context general_context;
    };
    uint64 mode : 1;
    uint64 pid : (sizeof(size_t) * 8 - 1);
    _memory_header *memory_header;
    void *pcb_memory_chunk;

    time_t wait_time = 0;
    _process_queue* blocked_queue = nullptr;

    time_t time_slice;
    time_t passed_time;
};

extern _process_queue _active_processes;

extern _process_queue _waiting_processes;

extern _process_control_block *_running_process;

extern _process_control_block* _kernel_process;

_process_control_block* _create_process();

_process_control_block* _create_process_without_stack();

_process_control_block* _create_heavy_process(void (*)());

int _kill_process(_process_control_block*);

void* _kernel_alloc(size_t size);

int _kernel_free(void*);

void _init_kernel_process();

#ifdef __cplusplus
}
#endif

#endif
