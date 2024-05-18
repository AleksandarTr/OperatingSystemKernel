#include "../h/console.h"
#include "../h/memory.h"
#include "../h/system.h"
#include "../h/syscall_c.h"
#include "../h/process.h"
#include "../h/syscall_cpp.hpp"

_console_buffer *_input_buffer = nullptr;
_console_buffer *_output_buffer = nullptr;
sem_t _input_available = nullptr;

void _init_buffer(_console_buffer** buffer) {
    *buffer = (_console_buffer*) _allocate_chunk((sizeof(_console_buffer) + sizeof(_internal_memory_chunk) + MEM_BLOCK_SIZE - 1) / MEM_BLOCK_SIZE);
    if(!*buffer) _turn_off();
    *buffer = (_console_buffer*) ((char*) *buffer + sizeof(_internal_memory_chunk));
    (*buffer)->front = 0;
    (*buffer)->rear = 0;
}

void _init_console() {
    _init_buffer(&_input_buffer);
    _init_buffer(&_output_buffer);
    if(_sem_open(&_input_available, 0)) _turn_off();
}

char _console_buffer::remove() {
    if(rear == front) return EOF;
    char result = buffer[front];
    front = (front + 1) % CONSOLE_BUFFER_SIZE;
    return result;
}

void _console_buffer::insert(char ch) {
    uint32 new_rear = (rear + 1) % CONSOLE_BUFFER_SIZE;
    if(new_rear == front) return;
    buffer[rear] = ch;
    rear = new_rear;
}

void _getc() {
    _process_control_block *prev_running = _running_process;
    _sem_wait(_input_available);
    if(prev_running == _running_process) _running_process->context.a0 = _input_buffer->remove();
}

void _putc(char ch) {
    _output_buffer->insert(ch);
}

void putc(char) {
    asm volatile("mv a1, a0\n"
                 "mv a0, %0\n"
                 "ecall" :: "r" (PUT_CHAR));
}

char getc() {
    register char result asm("a0");
    asm volatile("mv a0, %0\n"
                 "ecall" :: "r" (GET_CHAR));
    return result;
}

void Console::putc(char ch) {
    ::putc(ch);
}

char Console::getc() {
    return ::getc();
}