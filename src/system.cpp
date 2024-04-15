#include "../lib/hw.h"
#include "../h/system.h"
#include "../h/memory.h"

inline void handleSysCall() {
    const uint64 MEM_ALLOC = 1;
    const uint64 MEM_FREE = 2;
    const uint64 PRIVILEGE_CHECK = 3;
    const uint64 ALLOC_CHUNK = 4;

    register uint64 syscall asm ("a0");

    asm("add sp, sp, -16\n"
        "sd ra, 8(sp)");

    switch (syscall) {
        case MEM_ALLOC:
            asm volatile("mv a0, a1\n"
                         "call _mem_alloc");
            break;
        case MEM_FREE:
            asm volatile("mv a0, a1\n"
                         "call _mem_free");
            break;
        case PRIVILEGE_CHECK:
            asm volatile("csrr a0, sstatus\n"
                       "andi a0, a0, 0b100000000\n"
                       "srli a0, a0, 8");
            break;
        case ALLOC_CHUNK:
            asm volatile("mv a0, a1\n"
                         "call allocateChunk");
            break;
    }

    asm volatile("csrr t0, sepc\n"
               "add t0, t0, 4\n"
               "csrw sepc, t0\n"
               "ld ra, 8(sp)\n"
               "add sp, sp, 16\n"
               "mv sp, s0\n"
               "ld s0, -8(sp)");
}

inline void handleExternalInterrupt(uint64 cause) {
//    const uint64 TIMER = 1;
//    const uint64 HARDWARE_INTERRUPT = 9;

    cause &= (uint64) -1 >> 1;
    switch (cause) {

    }
}

inline void handleInternalInterrupt(uint64 cause) {
//    const uint64 ILLEGAL_INSTRUCTION = 2;
//    const uint64 READ_ACCESS_VIOLATION = 5;
//    const uint64 WRITE_ACCESS_VIOLATION = 7;
    const uint64 USER_SYSCALL = 8;
    const uint64 PRIVILEGED_SYSCALL = 9;

    switch(cause) {
        case USER_SYSCALL:
        case PRIVILEGED_SYSCALL:
            handleSysCall();
            break;
    }
}

void handleInterrupt() {
    uint64 cause;
    asm volatile("csrr %0, scause" : "=r" (cause));
    
    if(cause >> 63) handleExternalInterrupt(cause);
    else handleInternalInterrupt(cause);
    asm volatile("sret");
}

void initInterrupts() {
    const uint8 modeBits = 2;
    uint64 stvecVal = (uint64) &handleInterrupt;
    stvecVal &= ((uint32) -1 << modeBits);
    asm volatile("csrw stvec, %0" : : "r" (stvecVal));
}