#ifndef PROJECT_MEMORY_H
#define PROJECT_MEMORY_H

#include "../lib/hw.h"

#ifdef __cplusplus
extern "C" {
#endif

void initMemory();

void *mem_alloc(size_t size);

int mem_free(void *);

#ifdef __cplusplus
}
#endif

#endif
