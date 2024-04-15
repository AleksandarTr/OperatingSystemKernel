#ifndef PROJECT_SYSTEM_H
#define PROJECT_SYSTEM_H

#ifdef __cplusplus
extern "C" {
#endif

int isPrivileged();

void initInterrupts();

void turnOff();

#ifdef __cplusplus
};
#endif

#endif //PROJECT_SYSTEM_H
