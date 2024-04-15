#include "../h/memory.h"
#include "../h/system.h"

void main() {
    initInterrupts();
    initMemory();

    int *a = (int*) mem_alloc(sizeof(int));
    *a = 5;
    int *b = (int*) mem_alloc(sizeof(int));
    *b = 2;
    int *c = (int*) mem_alloc_(3);
    c[3] = 5;

    mem_free(a);
    mem_free(c);
    mem_free(b);

    turnOff();
}