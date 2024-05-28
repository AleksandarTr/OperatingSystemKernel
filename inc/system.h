#ifndef PROJECT_SYSTEM_H
#define PROJECT_SYSTEM_H

#include "../lib/hw.h"

const uint64 MEM_ALLOC = 0x1;
const uint64 MEM_FREE = 0x2;
const uint64 REGULAR_MEM_ALLOC = 0x3;
const uint64 ALLOC_CHUNK = 0x4;
const uint64 REGULAR_THREAD_CREATE = 0x10;
const uint64 THREAD_CREATE = 0x11;
const uint64 THREAD_EXIT = 0x12;
const uint64 THREAD_DISPATCH = 0x13;
const uint64 SEM_OPEN = 0x21;
const uint64 SEM_CLOSE = 0x22;
const uint64 SEM_WAIT = 0x23;
const uint64 SEM_SIGNAL = 0x24;
const uint64 SEM_TIMED_WAIT = 0x25;
const uint64 SEM_TRY_WAIT = 0x26;
const uint64 TIME_SLEEP = 0x31;
const uint64 GET_CHAR = 0x41;
const uint64 PUT_CHAR = 0x42;

extern time_t _global_timer;

void _init_interrupts();

extern "C" void _turn_off();

#endif //PROJECT_SYSTEM_H
