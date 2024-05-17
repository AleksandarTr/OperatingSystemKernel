#include "../h/process.h"
#include "../h/memory.h"
#include "../h/system.h"
#include "../h/syscall_c.hpp"

_process_queue _active_processes;
_process_queue _waiting_processes;

_process_control_block *_running_process = nullptr;
_process_control_block *_kernel_process = nullptr;
int _next_pid = 0;

void _zero_context(_process_control_block* pcb) {
    pcb->general_context.r1 = 0;
    pcb->general_context.r2 = 0;
    pcb->general_context.r3 = 0;
    pcb->general_context.r4 = 0;
    pcb->general_context.r5 = 0;
    pcb->general_context.r6 = 0;
    pcb->general_context.r7 = 0;
    pcb->general_context.r8 = 0;
    pcb->general_context.r9 = 0;
    pcb->general_context.r10 = 0;
    pcb->general_context.r11 = 0;
    pcb->general_context.r12 = 0;
    pcb->general_context.r13 = 0;
    pcb->general_context.r14 = 0;
    pcb->general_context.r15 = 0;
    pcb->general_context.r16 = 0;
    pcb->general_context.r17 = 0;
    pcb->general_context.r18 = 0;
    pcb->general_context.r19 = 0;
    pcb->general_context.r20 = 0;
    pcb->general_context.r21 = 0;
    pcb->general_context.r22 = 0;
    pcb->general_context.r23 = 0;
    pcb->general_context.r24 = 0;
    pcb->general_context.r25 = 0;
    pcb->general_context.r26 = 0;
    pcb->general_context.r27 = 0;
    pcb->general_context.r28 = 0;
    pcb->general_context.r29 = 0;
    pcb->general_context.r30 = 0;
    pcb->general_context.r31 = 0;
    pcb->general_context.pc = 0;
}

void _init_pcb(_process_control_block *pcb) {
    pcb->pid = _next_pid++;
    _zero_context(pcb);
    pcb->context.sp = (uint64) pcb - (uint64) pcb % 16;
    pcb->memory_header = nullptr;
    pcb->mode = 0;
    pcb->time_slice = DEFAULT_TIME_SLICE;
    pcb->wait_time = 0;
    pcb->blocked_queue = nullptr;
}

_process_control_block* _create_process() {
    _internal_memory_chunk *process_chunk = (_internal_memory_chunk*) _allocate_chunk((DEFAULT_STACK_SIZE + sizeof(_process_control_block) + (15 - sizeof(_process_control_block) % 16) + sizeof(_internal_memory_chunk) + sizeof(uint64) + MEM_BLOCK_SIZE - 1) / MEM_BLOCK_SIZE);
    if(!process_chunk) return nullptr;
    _process_control_block* new_process = (_process_control_block*) ((char*)process_chunk + process_chunk->size * MEM_BLOCK_SIZE - sizeof(_process_control_block));
    _init_pcb(new_process);
    new_process->pcb_memory_chunk = (void*) process_chunk;

    return new_process;
}

_process_control_block* _create_process_without_stack() {
    auto* process_chunk = (_internal_memory_chunk*) _allocate_chunk((sizeof(_process_control_block) + sizeof(_internal_memory_chunk) + MEM_BLOCK_SIZE - 1) / MEM_BLOCK_SIZE);
    if(!process_chunk) return nullptr;
    _process_control_block* pcb = (_process_control_block*) ((char*) process_chunk + sizeof(_internal_memory_chunk));
    pcb->pcb_memory_chunk = process_chunk;
    _init_pcb(pcb);
    return pcb;
}

void* _init_memory_header(_process_control_block* process) {
    void* memory_header = _allocate_chunk(sizeof(_internal_memory_chunk) + sizeof(_memory_header));
    if(!memory_header) {
        _free_chunk((_internal_memory_chunk*) process->pcb_memory_chunk);
        return nullptr;
    }
    process->memory_header = (_memory_header*) ((char*) memory_header + sizeof(_internal_memory_chunk));
    process->memory_header->memory = nullptr;
    process->memory_header->ref_count = 1;
    return memory_header;
}

_process_control_block* _create_heavy_process(void (*mainFun)()) {
    _process_control_block* process = _create_process();
    if(!process) return nullptr;
    process->context.pc = (uint64) mainFun;
    process->context.ra = (uint64) &thread_exit;
    if(!_init_memory_header(process)) return nullptr;
    _active_processes.put(process);
    return process;
}

int _kill_process(_process_control_block* pcb) {
    if(!pcb) return -1;
    if(!pcb->pcb_memory_chunk) return -2;
    if(_running_process != pcb) _active_processes.remove(pcb);
    return _free_chunk((_internal_memory_chunk*) pcb->pcb_memory_chunk);
}

void _init_kernel_process() {
    _kernel_process = _create_process_without_stack();
    if(!_kernel_process) _turn_off(); //Fatal error: Cannot allocate space for the kernel
    if(!_init_memory_header(_kernel_process)) _turn_off(); //Fatal error: Cannot allocate space for the kernel
    _kernel_process->time_slice = -1ll;
    _running_process = _kernel_process;
}

void* _kernel_alloc(size_t size) {
    _process_control_block* temp = _running_process;
    _running_process = _kernel_process;
    void* result = _mem_alloc(size);
    _running_process = temp;
    return result;
}

int _kernel_free(void* mem) {
    _process_control_block* temp = _running_process;
    _running_process = _kernel_process;
    int exit_code = _mem_free(mem);
    _running_process = temp;
    return exit_code;
}

void _process_queue::put(_process_control_block *val) {
    auto* node = (_pcb_node*) _kernel_alloc(sizeof(_pcb_node));
    if(!node) _turn_off(); //Fatal error: cannot allocate memory for scheduling
    node->pcb = val;
    node->next = nullptr;

    if(rear) rear->next = node;
    else head = node;
    node->prev = rear;
    rear = node;
}

_process_control_block *_process_queue::get() {
    _pcb_node* old_node = head;
    if(head) head = head->next;
    if(!head) rear = nullptr;
    else head->prev = nullptr;

    _process_control_block* result = old_node ? old_node->pcb : nullptr;
    if(old_node && _kernel_free(old_node)) _turn_off(); //Fatal error: Cannot deallocate kernel memory;
    return result;
}

void _process_queue::remove(_process_control_block *pcb) {
    _pcb_node *itr = head;
    while(itr && itr->pcb != pcb) itr = itr->next;
    if(!itr) return;

    if(itr->prev) itr->prev->next = itr->next;
    else head = itr->next;
    if(itr->next) itr->next->prev = itr->prev;
    else rear = itr->prev;
    _kernel_free(itr);
}

bool _process_queue::empty() {
    return rear == head && head == nullptr;
}

_process_control_block *_process_queue::get_put(_process_control_block *pcb) {
    _pcb_node* old_node = head;
    if(head) head = head->next;
    if(!head) rear = nullptr;
    else head->prev = nullptr;
    if(!old_node) return pcb;

    _process_control_block* result = old_node->pcb;
    old_node->pcb = pcb;
    old_node->next = nullptr;

    if(rear) rear->next = old_node;
    else head = old_node;
    old_node->prev = rear;
    rear = old_node;
    return result;
}

_process_control_block *_process_queue::transfer(_process_queue *queue) {
    _pcb_node* old_node = head;
    if(head) head = head->next;
    if(!head) rear = nullptr;
    else head->prev = nullptr;
    if(!old_node) return nullptr;

    _process_control_block* result = old_node->pcb;
    old_node->pcb = result;
    old_node->next = nullptr;

    if(queue->rear) queue->rear->next = old_node;
    else queue->head = old_node;
    old_node->prev = queue->rear;
    queue->rear = old_node;
    return result;
}

void _process_queue::remove_transfer(_pcb_node *rem, _process_queue* queue) {
    if(rem->prev) rem->prev->next = rem->next;
    else head = rem->next;
    if(rem->next) rem->next->prev = rem->prev;
    else rear = rem->prev;

    rem->next = nullptr;
    if(queue->rear) queue->rear->next = rem;
    else queue->head = rem;
    rem->prev = queue->rear;
    queue->rear = rem;
}
