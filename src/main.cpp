#include "../h/memory.h"
#include "../h/system.h"

void main() {
    initInterrupts();
    initMemory();

    int *a = (int*) mem_alloc(sizeof(int));
    *a = 5;
    int *b = (int*) mem_alloc(sizeof(int));
    *b = 2;
    int *d = (int*) mem_alloc(20);
    *d = 5;
    int *c = (int*) mem_alloc_(3);
    c[3] = 5;

    mem_free(a);
    mem_free(c);
    mem_free(d);
    mem_free(b);

    turnOff();
}