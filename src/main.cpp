#include "../h/memory.h"
#include "../h/process.h"
#include "../h/system.h"
#include "../h/thread.h"
#include "../h/c_api.h"

struct Arg {
    int num;
    sem_t sem;
    volatile int done;
};

void adder(void* arg){
    auto par = (Arg*) arg;
    while(par->num < 100) {
        sem_wait(par->sem);
        for(long long i = 0; i < 100000000; i++);
        if(par->num < 100) par->num++;
        sem_signal(par->sem);
    }
    par->done++;
}

void userMain() {
    int *a = (int*) mem_alloc(sizeof(int));
    *a = 5;
    int *b = (int*) mem_alloc(sizeof(int));
    *b = 2;
    int *d = (int*) mem_alloc((uint64) 20);
    *d = 5;
    int *c = (int*) mem_alloc(3 * MEM_BLOCK_SIZE);
    c[3] = 5;

    sem_t mutex;
    sem_open(&mutex, 1);
    Arg par;
    par.num = 0;
    par.done = 0;
    par.sem = mutex;
    for(int i = 0; i < 5; i++) {
        thread_t handle;
        thread_create(&handle, adder, &par);
    }

    while(par.done < 5) thread_dispatch();

    mem_free(a);
    mem_free(c);
    mem_free(d);
    mem_free(b);
}

void main() {
    _init_memory();
    _init_interrupts();
    _init_kernel_process();

    createHeavyProcess(userMain);
    while(!activeProcesses.empty()) thread_dispatch();
    _turn_off();
}