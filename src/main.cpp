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
    int *c = (int*) mem_alloc_(3);
    c[3] = 5;

    mem_free(a);
    mem_free(c);
    mem_free(d);
    mem_free(b);
}

void userMainCaller(void*) {
    userMain();
}

void main() {
    initMemory();
    initInterrupts();
    initKernelProcess();

    thread_t thread;
    size_t testValue = 5;
    thread_create(&thread, userMainCaller, (void*) testValue);
    thread_dispatch();

    while(activeProcesses.rear) thread_dispatch();
    turnOff();
}