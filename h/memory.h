#ifndef PROJECT_MEMORY_H
#define PROJECT_MEMORY_H

#include "../lib/hw.h"

#ifdef __cplusplus
extern "C" {
#endif

struct InternalMemoryChunk {
    size_t freeFlag : 1; // 1 if free, otherwise 0
    size_t size : (sizeof(size_t) * 8 - 1); // size of the memory chunk in memory blocks
    void* previousChunk; // Chunk behind this one in memory, null if the previous chunk is allocated; used for merging free chunks into larger chunks
};

void _init_memory();

void *_mem_alloc_(size_t);

void* _mem_alloc(size_t);

int _mem_free(void *);

void* _allocate_chunk(size_t size);

int _free_chunk(InternalMemoryChunk* memChunk);

void _free_chunk_list(void*);

#ifdef __cplusplus
}
#endif

#endif
