#include "../h/process.h"
#include "../h/memory.h"
#include "../h/system.h"

ProcessQueue activeProcesses;

PCB *runningProcess = nullptr;
int nextPid = 0;

PCB* getRunningProcess() {
    return runningProcess;
}

void zeroContext(PCB* pcb) {
    pcb->generalContext.r1 = 0;
    pcb->generalContext.r2 = 0;
    pcb->generalContext.r3 = 0;
    pcb->generalContext.r4 = 0;
    pcb->generalContext.r5 = 0;
    pcb->generalContext.r6 = 0;
    pcb->generalContext.r7 = 0;
    pcb->generalContext.r8 = 0;
    pcb->generalContext.r9 = 0;
    pcb->generalContext.r10 = 0;
    pcb->generalContext.r11 = 0;
    pcb->generalContext.r12 = 0;
    pcb->generalContext.r13 = 0;
    pcb->generalContext.r14 = 0;
    pcb->generalContext.r15 = 0;
    pcb->generalContext.r16 = 0;
    pcb->generalContext.r17 = 0;
    pcb->generalContext.r18 = 0;
    pcb->generalContext.r19 = 0;
    pcb->generalContext.r20 = 0;
    pcb->generalContext.r21 = 0;
    pcb->generalContext.r22 = 0;
    pcb->generalContext.r23 = 0;
    pcb->generalContext.r24 = 0;
    pcb->generalContext.r25 = 0;
    pcb->generalContext.r26 = 0;
    pcb->generalContext.r27 = 0;
    pcb->generalContext.r28 = 0;
    pcb->generalContext.r29 = 0;
    pcb->generalContext.r30 = 0;
    pcb->generalContext.r31 = 0;
    pcb->generalContext.pc = 0;
}

void initPCB(PCB *pcb) {
    pcb->pid = nextPid++;
    zeroContext(pcb);
    pcb->context.sp = (uint64) pcb - (uint64) pcb % 16;
    pcb->memory = nullptr;
    pcb->next = nullptr;
    pcb->prev = nullptr;
    pcb->mode = 0;
    pcb->timeSlice = DEFAULT_TIME_SLICE;
}

PCB* createProcess() {
    InternalMemoryChunk *processChunk = (InternalMemoryChunk*) allocateChunk((DEFAULT_STACK_SIZE + sizeof(PCB) + (15 - sizeof(PCB) % 16) + sizeof(InternalMemoryChunk) + MEM_BLOCK_SIZE - 1) / MEM_BLOCK_SIZE);
    if(!processChunk) return nullptr;
    PCB* newProcess = (PCB*) ((char*)processChunk + processChunk->size * MEM_BLOCK_SIZE - sizeof(PCB));
    initPCB(newProcess);
    newProcess->PCBMemoryChunk = (void*) processChunk;

    return newProcess;
}

PCB* createProcessWithoutStack() {
    InternalMemoryChunk* processChunk = (InternalMemoryChunk*) allocateChunk((sizeof(PCB) + sizeof(InternalMemoryChunk) + MEM_BLOCK_SIZE - 1) / MEM_BLOCK_SIZE);
    PCB* pcb = (PCB*) ((char*) processChunk + sizeof(InternalMemoryChunk));
    pcb->PCBMemoryChunk = processChunk;
    initPCB(pcb);
    return pcb;
}

int killProcess(PCB* pcb) {
    if(!pcb) return -1;
    if(!pcb->PCBMemoryChunk) return -2;
    ProcessQueue::remove(pcb);
    return freeChunk((InternalMemoryChunk*) pcb->PCBMemoryChunk);
}

void initKernelProcess() {
    kernelProcess = createProcessWithoutStack();
    kernelProcess->timeSlice = -1ll;
    runningProcess = kernelProcess;
}

void ProcessQueue::put(PCB *val) {
    if(rear) rear->next = val;
    else head = val;
    val->prev = rear;
    rear = val;
}

PCB *ProcessQueue::get() {
    PCB* result = head;
    if(head) head = head->next;
    if(!head) rear = nullptr;
    else head->prev = nullptr;
    return result;
}

void ProcessQueue::remove(PCB *pcb) {
    if(pcb->prev) pcb->prev->next = pcb->next;
    if(pcb->next) pcb->next->prev = pcb->prev;
}
