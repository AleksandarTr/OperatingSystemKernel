#include "../h/process.h"
#include "../h/system.h"

PCB running;

PCB* getRunningProcess() {
    //if(!isPrivileged()) return nullptr;
    return &running;
}