#ifndef PROJECT_PROCESS_H
#define PROJECT_PROCESS_H

#include "../lib/hw.h"

#ifdef __cplusplus
extern "C" {
#endif

struct ProcessContext {
    uint64 ra, sp, gp, tp, t0, t1, t2, s0, s1, a0, a1, a2, a3, a4, a5, a6, a7, s2, s3, s4, s5, s6, s7, s8, s9, s10, s11, t3, t4, t5, t6;
    uint64 pc;
};

struct GeneralProcessContext {
    uint64 r1, r2, r3, r4, r5, r6, r7, r8, r9, r10, r11, r12, r13, r14, r15, r16, r17, r18, r19, r20, r21, r22, r23, r24, r25, r26, r27, r28, r29, r30, r31;
    uint64 pc;
};

struct PCB;

struct PCBNode {
    PCB* pcb;
    PCBNode* next;
    PCBNode* prev;
};

struct ProcessQueue {
    PCBNode *head = nullptr;
    PCBNode *rear = nullptr;

    void put(PCB* val);

    void remove(PCB* pcb);

    bool empty();

    PCB* get();
};

struct MemoryHeader {
    uint64 referenceCount;
    void* memory;
};

struct PCB {
    union {
        ProcessContext context;
        GeneralProcessContext generalContext;
    };
    uint64 mode : 1;
    uint64 pid : (sizeof(size_t) * 8 - 1);
    MemoryHeader *memoryHeader;
    void *PCBMemoryChunk;

    uint64 waitTime = 0;
    ProcessQueue* blockedQueue = nullptr;

    uint64 timeSlice;
    uint64 passedTime;
};

extern ProcessQueue activeProcesses;

extern ProcessQueue waitingProcesses;

extern PCB *runningProcess;

extern PCB* kernelProcess;

PCB* createProcess();

PCB* createProcessWithoutStack();

PCB* createHeavyProcess(void (*)());

int killProcess(PCB*);

void* kernelAlloc(size_t size);

int kernelFree(void*);

void _init_kernel_process();

#ifdef __cplusplus
}
#endif

#endif
