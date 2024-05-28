#include "../h/memory.h"
#include "../h/system.h"
#include "../h/syscall_c.h"
#include "../h/console.h"

extern void userMain();

int main() {
    _init_memory();
    _init_interrupts();
    _init_kernel_process();
    _init_console();

    _create_heavy_process(userMain);
    while(!_active_processes.empty() || _input_available->blocked.head || !_waiting_processes.empty()) thread_dispatch();
    return 0;
}