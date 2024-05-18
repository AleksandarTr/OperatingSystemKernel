#include "../lib/hw.h"
#include "../h/system.h"
#include "../h/process.h"
#include "../h/thread.h"
#include "../h/memory.h"
#include "../h/semaphore.h"
#include "../h/console.h"
#include "../h/syscall_c.h"

const uint8 SOFTWARE_INTERRUPT_BIT = 1;
const uint8 HARDWARE_INTERRUPT_BIT = 9;
const uint8 PSW_I = 5;
const uint8 MODE = 8;

bool _write_ready = false;
bool _read_ready = false;

time_t _global_timer = 0;

inline void _handle_syscall(void *syscall, void* arg0, void* arg1, void* arg2, void* arg3) {
    _running_process->context.pc += 4;

    switch ((uint64) syscall) {
        case MEM_ALLOC:
            _running_process->context.a0 = (uint64) _mem_alloc((uint64) arg0 * MEM_BLOCK_SIZE);
            break;
        case MEM_FREE:
            _running_process->context.a0 = (uint64) _mem_free(arg0);
            break;
        case REGULAR_MEM_ALLOC:
            _running_process->context.a0 = (uint64) _mem_alloc((uint64) arg0);
            break;
        case ALLOC_CHUNK:
            _running_process->context.a0 = (uint64) _allocate_chunk((uint64) arg0);
            break;
        case REGULAR_THREAD_CREATE:
            _running_process->context.a0 = (uint64) _thread_create((thread_t*) arg0, (void (*)(void*)) arg1, (void*) arg2);
            break;
        case THREAD_CREATE:
            _running_process->context.a0 = (uint64) _thread_create_((thread_t*) arg0, (void (*)(void*)) arg1, (void*) arg2, (void*) arg3);
            break;
        case THREAD_EXIT:
            _thread_exit();
            break;
        case THREAD_DISPATCH:
            _thread_dispatch();
            break;
        case SEM_OPEN:
            _running_process->context.a0 = (uint64) _sem_open((sem_t*) arg0, (uint64) arg1);
            break;
        case SEM_CLOSE:
            _running_process->context.a0 = (uint64) _sem_close((sem_t) arg0);
            break;
        case SEM_WAIT:
            _sem_wait((sem_t) arg0);
            break;
        case SEM_SIGNAL:
            _running_process->context.a0 = (uint64) _sem_signal((sem_t) arg0);
            break;
        case SEM_TIMED_WAIT:
            _sem_timedwait((sem_t) arg0, (time_t) arg1);
            break;
        case SEM_TRY_WAIT:
            _running_process->context.a0 = (uint64) _sem_trywait((sem_t) arg0);
            break;
        case TIME_SLEEP:
            _time_sleep((time_t) arg0);
            break;
        case GET_CHAR:
            _getc();
            break;
        case PUT_CHAR:
            _putc((char) (uint64) arg0);
            break;
    }
}

inline void _handle_timer() {
    _pcb_node *itr = _waiting_processes.head;
    while(itr) {
        _pcb_node *pcb_node = itr;
        itr = itr->next;
        if(--pcb_node->pcb->wait_time == 0) {
            _waiting_processes.remove_node(pcb_node);
            _active_processes.put_node(pcb_node);
            if(pcb_node->pcb->blocked_queue) {
                pcb_node->pcb->blocked_queue->remove(pcb_node->pcb);
                pcb_node->pcb->context.a0 = TIMEOUT;
                pcb_node->pcb->blocked_queue = nullptr;
            }
        }
    }

    _running_process->passed_time++;
    if(_running_process->passed_time >= _running_process->time_slice) {
        _pcb_node* node = _active_processes.get_node();
        if(node) {
            _process_control_block *next_running = node->pcb;
            node->pcb = _running_process;
            _active_processes.put_node(node);
            _running_process = next_running;
        }
        _running_process->passed_time = 0;
    }

    _global_timer++;
}

inline void _handle_console() {
    while(CONSOLE_TX_STATUS_BIT & *((char*)CONSOLE_STATUS)) {
        char ch = _output_buffer->remove();
        if(ch == (char) EOF) break;
        *((char*) CONSOLE_TX_DATA) = ch;
    }
    _write_ready = CONSOLE_TX_STATUS_BIT & *((char*)CONSOLE_STATUS);

    while(CONSOLE_RX_STATUS_BIT & *((char*)CONSOLE_STATUS)) {
        char ch = *((char*) CONSOLE_RX_DATA);
        if(ch == 0) return;
        _process_control_block* blocked_process = nullptr;
        if(_input_available->blocked.head) blocked_process = _input_available->blocked.head->pcb;
        else _input_buffer->insert(ch);
        _sem_signal(_input_available);
        if(blocked_process) blocked_process->context.a0 = ch;
    }
    _read_ready = CONSOLE_RX_STATUS_BIT & *((char*)CONSOLE_STATUS);
}

inline void _handle_external_interrupt(uint64 cause) {
    const uint64 TIMER = 1;
    const uint64 HARDWARE_INTERRUPT = 9;

    uint64 interrupt_memory;
    asm volatile("csrr %0, sip" : "=r" (interrupt_memory));

    cause &= (uint64) -1 >> 1;
    switch (cause) {
        case TIMER:
            _handle_timer();
            interrupt_memory &= ~(1ull << SOFTWARE_INTERRUPT_BIT);
            break;
        case HARDWARE_INTERRUPT: {
            int device_id = plic_claim();
            if(device_id == CONSOLE_IRQ) {
                _read_ready = true;
                _write_ready = true;
            }
            plic_complete(device_id);
            interrupt_memory &= ~(1ull << HARDWARE_INTERRUPT_BIT);
            break;
        }
    }

    asm volatile("csrw sip, %0" :: "r" (interrupt_memory));
}

inline void _handle_internal_interrupt(void *syscall, void* arg0, void* arg1, void* arg2, void* arg3, uint64 cause) {
    const uint64 ILLEGAL_INSTRUCTION = 2;
    const uint64 READ_ACCESS_VIOLATION = 5;
    const uint64 WRITE_ACCESS_VIOLATION = 7;
    const uint64 USER_SYSCALL = 8;
    const uint64 PRIVILEGED_SYSCALL = 9;

    switch(cause) {
        case ILLEGAL_INSTRUCTION:
        case READ_ACCESS_VIOLATION:
        case WRITE_ACCESS_VIOLATION:
            if(!_kill_process(_running_process)) _running_process = _active_processes.get();
            else _turn_off(); //Fatal error: cannot kill rogue process
            break;
        case USER_SYSCALL:
        case PRIVILEGED_SYSCALL:
            _handle_syscall(syscall, arg0, arg1, arg2, arg3);
            break;
    }

    uint64 interrupt_memory;
    asm volatile("csrr %0, sip" : "=r" (interrupt_memory));
    interrupt_memory &= ~(1ull << SOFTWARE_INTERRUPT_BIT);
    asm volatile("csrw sip, %0" :: "r" (interrupt_memory));
}

extern "C" void _handle_interrupt(void *syscall, void* arg0, void* arg1, void* arg2, void* arg3) {
    uint64 cause;
    asm volatile("csrr %0, scause" : "=r" (cause));
    
    if(cause >> 63) _handle_external_interrupt(cause);
    else _handle_internal_interrupt(syscall, arg0, arg1, arg2, arg3, cause);
    if(_read_ready || _write_ready) _handle_console();

    uint64 sstatus;
    asm volatile("csrr %0, sstatus" : "=r" (sstatus));
    if(_running_process->mode) sstatus |= 1ull << MODE;
    else sstatus &= ~(1ull << MODE);
    sstatus |= 1ull << PSW_I;
    asm volatile("csrw sstatus, %0" :: "r" (sstatus));
}

extern "C" void _interrupt_context_change();

void _init_interrupts() {
    const uint8 mode_bits = 2;
    uint64 stvecVal = (uint64) &_interrupt_context_change;
    stvecVal &= ((uint32) -1 << mode_bits);
    asm volatile("csrw stvec, %0" : : "r" (stvecVal));
}