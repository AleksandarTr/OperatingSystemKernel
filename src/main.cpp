#include "../h/memory.h"
#include "../h/process.h"
#include "../h/system.h"
#include "../h/thread.h"
#include "../h/syscall_c.h"
#include "../h/console.h"

//struct Arg {
//    volatile int *num;
//    sem_t in;
//    sem_t out;
//};
//
//void adder(void* arg){
//    auto par = (Arg*) arg;
//    sem_wait(par->in);
//    for(long long i = 0; i < 1000000000; i++);
//    (*par->num)++;
//    sem_signal(par->out);
//}
//
//void print_string(const char *str) {
//    while(*str) putc(*(str++));
//}
//
//void userMain() {
//    print_string("User thread started.\n");
//    int *a = (int*) mem_alloc(sizeof(int));
//    *a = 5;
//    int *b = (int*) mem_alloc(sizeof(int));
//    *b = 2;
//    int *d = (int*) mem_alloc((uint64) 20);
//    *d = 5;
//    int *c = (int*) mem_alloc(3 * MEM_BLOCK_SIZE);
//    c[3] = 5;
//
//    Arg par[11];
//    volatile int num = 0;
//    if(sem_open(&par[0].in, 1))
//        thread_exit();
//    par[10].out = nullptr;
//    for(int i = 1; i <= 10; i++) {
//        if(sem_open(&par[i-1].out, 0))
//            thread_exit();
//        par[i].in = par[i-1].out;
//        par[i-1].num = &num;
//
//        thread_t handle;
//        thread_create(&handle, adder, &par[i-1]);
//    }
//
//    sem_timedwait(par[10].in, 1);
//    //for(int i = 0; i < 10; i++) sem_close(par[i].in);
//
//    print_string("Please enter your name:\n");
//    char ch = 0;
//    int index = 0;
//    char buffer[50];
//    while(ch != '\r') {
//        ch = getc();
//        buffer[index++] = ch;
//    }
//    buffer[index] = 0;
//    print_string("Hello ");
//    print_string(buffer);
//    print_string("\nNice to meet you!");
//
//    mem_free(a);
//    mem_free(c);
//    mem_free(d);
//    mem_free(b);
//    while(num < 10) thread_dispatch();
//    num = 12;
//}

extern void userMain();

void main() {
    _init_memory();
    _init_interrupts();
    _init_kernel_process();
    _init_console();

    _create_heavy_process(userMain);
    while(!_active_processes.empty() || _input_available->blocked.head || !_waiting_processes.empty()) thread_dispatch();
}