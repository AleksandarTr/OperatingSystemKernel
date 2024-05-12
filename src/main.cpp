#include "../h/memory.h"
#include "../h/process.h"
#include "../h/system.h"
#include "../h/thread.h"

void userMain() {
    int *a = (int*) mem_alloc(sizeof(int));
    *a = 5;
    int *b = (int*) mem_alloc(sizeof(int));
    *b = 2;
    int *d = (int*) mem_alloc((uint64) 20);
    *d = 5;
    int *c = (int*) mem_alloc(3 * MEM_BLOCK_SIZE);
    c[3] = 5;

    mem_free(a);
    mem_free(c);
    mem_free(d);
    mem_free(b);
}

void main() {
    _init_memory();
    _init_interrupts();
    _init_kernel_process();

    size_t testValue = 5;
    createHeavyProcess(userMain);
    thread_dispatch();

    while(activeProcesses.empty()) thread_dispatch();
    _turn_off();
}