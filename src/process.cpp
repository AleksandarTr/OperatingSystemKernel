#include "../inc/process.h"
#include "../inc/memory.h"
#include "../inc/system.h"
#include "../inc/syscall_c.h"

_process_queue _active_processes;
_process_queue _waiting_processes;

_process_control_block *_running_process = nullptr;
_process_control_block *_kernel_process = nullptr;
int _next_pid = 0;

//Put a zero into each context register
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

//Initialize all the fields inside a pcb
void _init_pcb(_process_control_block *pcb, void* process_chunk) {
    pcb->pid = _next_pid++;
    _zero_context(pcb);
    pcb->context.sp = (uint64) pcb - (uint64) pcb % 16; // Align the stack pointer to 16 bytes
    pcb->memory_header = nullptr;
    pcb->mode = 0; // Set the privilege level to user
    pcb->time_slice = DEFAULT_TIME_SLICE;
    pcb->wait_time = 0;
    pcb->blocked_queue = nullptr;
    pcb->passed_time = 0;
    pcb->pcb_memory_chunk = process_chunk;
}

_process_control_block* _create_process() {
    _internal_memory_chunk *process_chunk = (_internal_memory_chunk*) _allocate_chunk((DEFAULT_STACK_SIZE + sizeof(_process_control_block) + (15 - sizeof(_process_control_block) % 16) + sizeof(_internal_memory_chunk) + sizeof(uint64) + MEM_BLOCK_SIZE - 1) / MEM_BLOCK_SIZE);
    if(!process_chunk) return nullptr; // Could not allocate space for a new process
    _process_control_block* new_process = (_process_control_block*) ((char*)process_chunk + process_chunk->size * MEM_BLOCK_SIZE - sizeof(_process_control_block));
    _init_pcb(new_process, process_chunk);

    return new_process;
}

_process_control_block* _create_process_without_stack() {
    auto* process_chunk = (_internal_memory_chunk*) _allocate_chunk((sizeof(_process_control_block) + sizeof(_internal_memory_chunk) + MEM_BLOCK_SIZE - 1) / MEM_BLOCK_SIZE);
    if(!process_chunk) return nullptr; // Could not allocate space for a new process
    _process_control_block* pcb = (_process_control_block*) ((char*) process_chunk + sizeof(_internal_memory_chunk));
    _init_pcb(pcb, process_chunk);

    return pcb;
}

void* _init_memory_header(_process_control_block* process) {
    void* memory_header = _allocate_chunk((sizeof(_internal_memory_chunk) + sizeof(_memory_header) + MEM_BLOCK_SIZE - 1) / MEM_BLOCK_SIZE);
    if(!memory_header) { // Could not allocate the space for a new process, so the process is freed
        _free_chunk((_internal_memory_chunk*) process->pcb_memory_chunk);
        return nullptr;
    }
    process->memory_header = (_memory_header*) ((char*) memory_header + sizeof(_internal_memory_chunk));
    process->memory_header->memory = nullptr;
    process->memory_header->ref_count = 1;
    return memory_header;
}

_process_control_block* _create_heavy_process(void (*mainFun)()) {
    if(!mainFun) return nullptr; //Invalid argument
    _process_control_block* process = _create_process();
    if(!process) return nullptr; // Could not allocate space for a new process
    process->context.pc = (uint64) mainFun; // Set the pc to point to the start of the main function
    process->context.ra = (uint64) &thread_exit; // Make the process call thread_exit when it finishes
    if(!_init_memory_header(process)) return nullptr; // Could not allocate the memory header
    _active_processes.put(process);
    return process;
}

int _kill_process(_process_control_block* pcb) {
    if(!pcb) return -3; //Invalid argument
    if(!pcb->pcb_memory_chunk) return -1; //Cannot deallocate the process
    if(_running_process != pcb) {
        if(pcb->wait_time) _waiting_processes.remove(pcb); // Check if the process is suspended for a period of time
        if(pcb->blocked_queue) pcb->blocked_queue->remove(pcb); // Check if the process is suspended at a semaphore
        _active_processes.remove(pcb); //Remove the process from active processes, has no effect if it's suspended
    }
    return _free_chunk((_internal_memory_chunk*) pcb->pcb_memory_chunk); //Deallocate the pcb
}

void _init_kernel_process() {
    _kernel_process = _create_process_without_stack(); //Allocate the pcb
    if(!_kernel_process) _turn_off(); //Fatal error: Cannot allocate space for the kernel
    if(!_init_memory_header(_kernel_process)) _turn_off(); //Fatal error: Cannot allocate space for the kernel
    _kernel_process->time_slice = -1ll; // Don't allow the kernel to be switched by the timer
    _running_process = _kernel_process;
}

void _process_queue::put(_process_control_block *val) {
    auto* node = (_pcb_node*) _mem_alloc(sizeof(_pcb_node), _kernel_process); // Nodes are allocated in the kernel's memory space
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
    if(old_node && _mem_free(old_node, _kernel_process)) _turn_off(); //Fatal error: Cannot deallocate kernel memory;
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
    if(_mem_free(itr, _kernel_process)) _turn_off(); //Fatal error: Cannot deallocate kernel memory
}

bool _process_queue::empty() {
    return head == nullptr;
}

_pcb_node *_process_queue::get_node() {
    _pcb_node* old_node = head;
    if(head) head = head->next;
    if(!head) rear = nullptr;
    else head->prev = nullptr;
    return old_node;
}

void _process_queue::put_node(_pcb_node *node) {
    node->next = nullptr;
    if(rear) rear->next = node;
    else head = node;
    node->prev = rear;
    rear = node;
}

void _process_queue::remove_node(_pcb_node *node) {
    if(node->prev) node->prev->next = node->next;
    else head = node->next;
    if(node->next) node->next->prev = node->prev;
    else rear = node->prev;
}
