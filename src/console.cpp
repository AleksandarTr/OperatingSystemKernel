#include "../inc/console.h"
#include "../inc/memory.h"
#include "../inc/system.h"
#include "../inc/syscall_c.h"
#include "../inc/process.h"
#include "../inc/syscall_cpp.hpp"

_console_buffer *_input_buffer = nullptr;
_console_buffer *_output_buffer = nullptr;
sem_t _input_available = nullptr;

//Allocate the console buffer and assign it the proper values
void _init_buffer(_console_buffer** buffer) {
    //Allocate space for the console
    *buffer = (_console_buffer*) _allocate_chunk((sizeof(_console_buffer) + sizeof(_internal_memory_chunk) + MEM_BLOCK_SIZE - 1) / MEM_BLOCK_SIZE);
    if(!*buffer) _turn_off(); //Fatal error: cannot allocate space for the console buffer
    *buffer = (_console_buffer*) ((char*) *buffer + sizeof(_internal_memory_chunk));
    (*buffer)->front = 0;
    (*buffer)->rear = 0;
}

void _init_console() {
    //Initialize input and output buffer and the input semaphore
    _init_buffer(&_input_buffer);
    _init_buffer(&_output_buffer);
    if(_sem_open(&_input_available, 0)) _turn_off();
}

char _console_buffer::remove() {
    if(rear == front) return EOF; // The buffer is empty
    char result = buffer[front];
    front = (front + 1) % CONSOLE_BUFFER_SIZE; //Move the pointer to the next character
    return result;
}

void _console_buffer::insert(char ch) {
    uint32 new_rear = (rear + 1) % CONSOLE_BUFFER_SIZE;
    if(new_rear == front) return; //The buffer is full
    buffer[rear] = ch;
    rear = new_rear; // Move the pointer to the next character
}

void _getc() {
    _process_control_block *prev_running = _running_process;
    _sem_wait(_input_available); //Wait until there is a character available
    //If the semaphore didn't block the process, remove a character from the buffer and pass it to the process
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