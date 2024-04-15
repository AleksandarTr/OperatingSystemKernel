#ifndef PROJECT_PROCESS_H
#define PROJECT_PROCESS_H

#include "../lib/hw.h"

struct PCB {
    size_t pid = 1;
    void* memory = nullptr;
};

PCB* getRunningProcess();

#endif //PROJECT_PROCESS_H
