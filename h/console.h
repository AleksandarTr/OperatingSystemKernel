#ifndef PROJECT_CONSOLE_H
#define PROJECT_CONSOLE_H

#include "../lib/hw.h"
#include "../h/semaphore.h"

const uint32 CONSOLE_BUFFER_SIZE = 0x2000;

struct _console_buffer {
    //Pointers to the ends of the buffer queue
    uint32 front;
    uint32 rear;
    char buffer[CONSOLE_BUFFER_SIZE];

    char remove();

    void insert(char);
};

extern _console_buffer *_input_buffer;
extern sem_t _input_available;
extern _console_buffer *_output_buffer;

//Initialize everything to enable consoles to work
void _init_console();

void _getc(); // Internal function called with the syscall for getc

void _putc (char); // Internal function called with the syscall for putc

#endif
