#include "../h/process.h"
#include "../h/memory.h"
#include "../h/system.h"
#include "../h/thread.h"
#include "../h/c_api.h"

ProcessQueue activeProcesses;
ProcessQueue waitingProcesses;

PCB *runningProcess = nullptr;
PCB *kernelProcess = nullptr;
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
    pcb->memoryHeader = nullptr;
    pcb->mode = 0;
    pcb->timeSlice = DEFAULT_TIME_SLICE;
    pcb->waitTime = 0;
    pcb->blockedQueue = nullptr;
}

PCB* createProcess() {
    _internal_memory_chunk *processChunk = (_internal_memory_chunk*) _allocate_chunk((DEFAULT_STACK_SIZE + sizeof(PCB) + (15 - sizeof(PCB) % 16) + sizeof(_internal_memory_chunk) + MEM_BLOCK_SIZE - 1) / MEM_BLOCK_SIZE);
    if(!processChunk) return nullptr;
    PCB* newProcess = (PCB*) ((char*)processChunk + processChunk->size * MEM_BLOCK_SIZE - sizeof(PCB));
    initPCB(newProcess);
    newProcess->PCBMemoryChunk = (void*) processChunk;

    return newProcess;
}

PCB* createProcessWithoutStack() {
    auto* processChunk = (_internal_memory_chunk*) _allocate_chunk((sizeof(PCB) + sizeof(_internal_memory_chunk) + MEM_BLOCK_SIZE - 1) / MEM_BLOCK_SIZE);
    if(!processChunk) return nullptr;
    PCB* pcb = (PCB*) ((char*) processChunk + sizeof(_internal_memory_chunk));
    pcb->PCBMemoryChunk = processChunk;
    initPCB(pcb);
    return pcb;
}

void* initMemoryHeader(PCB* process) {
    void* memoryHeader = _allocate_chunk(sizeof(_internal_memory_chunk) + sizeof(MemoryHeader));
    if(!memoryHeader) {
        _free_chunk((_internal_memory_chunk*) process->PCBMemoryChunk);
        return nullptr;
    }
    process->memoryHeader = (MemoryHeader*) ((char*) memoryHeader + sizeof(_internal_memory_chunk));
    process->memoryHeader->memory = nullptr;
    process->memoryHeader->referenceCount = 1;
    return memoryHeader;
}

PCB* createHeavyProcess(void (*mainFun)()) {
    PCB* process = createProcess();
    if(!process) return nullptr;
    process->context.pc = (uint64) mainFun;
    process->context.ra = (uint64) &thread_exit;
    if(!initMemoryHeader(process)) return nullptr;
    activeProcesses.put(process);
    return process;
}

int killProcess(PCB* pcb) {
    if(!pcb) return -1;
    if(!pcb->PCBMemoryChunk) return -2;
    if(runningProcess != pcb) activeProcesses.remove(pcb);
    return _free_chunk((_internal_memory_chunk*) pcb->PCBMemoryChunk);
}

void _init_kernel_process() {
    kernelProcess = createProcessWithoutStack();
    if(!kernelProcess) _turn_off(); //Fatal error: Cannot allocate space for the kernel
    if(!initMemoryHeader(kernelProcess)) _turn_off(); //Fatal error: Cannot allocate space for the kernel
    kernelProcess->timeSlice = -1ll;
    runningProcess = kernelProcess;
}

void* kernelAlloc(size_t size) {
    PCB* temp = runningProcess;
    runningProcess = kernelProcess;
    void* result = _mem_alloc(size);
    runningProcess = temp;
    return result;
}

int kernelFree(void* mem) {
    PCB* temp = runningProcess;
    runningProcess = kernelProcess;
    int exitCode = _mem_free(mem);
    runningProcess = temp;
    return exitCode;
}

void ProcessQueue::put(PCB *val) {
    auto* node = (PCBNode*) kernelAlloc(sizeof(PCBNode));
    if(!node) _turn_off(); //Fatal error: cannot allocate memory for scheduling
    node->pcb = val;
    node->next = nullptr;

    if(rear) rear->next = node;
    else head = node;
    node->prev = rear;
    rear = node;
}

PCB *ProcessQueue::get() {
    PCBNode* oldNode = head;
    if(head) head = head->next;
    if(!head) rear = nullptr;
    else head->prev = nullptr;

    PCB* result = oldNode ? oldNode->pcb : nullptr;
    if(oldNode && kernelFree(oldNode)) _turn_off(); //Fatal error: Cannot deallocate kernel memory;
    return result;
}

void ProcessQueue::remove(PCB *pcb) {
    PCBNode *itr = head;
    while(itr && itr->pcb != pcb) itr = itr->next;
    if(!itr) return;

    if(itr->prev) itr->prev->next = itr->next;
    else head = itr->next;
    if(itr->next) itr->next->prev = itr->prev;
    else rear = itr->prev;
    kernelFree(itr);
}

bool ProcessQueue::empty() {
    return rear == head && head == nullptr;
}
