#ifndef PROJECT_MEMORY_H
#define PROJECT_MEMORY_H

#include "../lib/hw.h"

#ifdef __cplusplus
extern "C" {
#endif

struct _internal_memory_chunk {
    size_t free_flag : 1; // 1 if free, otherwise 0
    size_t size : (sizeof(size_t) * 8 - 1); // size of the memory chunk in memory blocks
    void* prev_chunk; // Chunk behind this one in memory, null if the previous chunk is allocated; used for merging free chunks into larger chunks
};

struct _memory_fragment { // Part of the assignable memory area of a memory chunk
    size_t free_flag : 1; // 1 if free, otherwise 0
    size_t size : (sizeof(size_t) * 8 - 1); // size of the memory fragment in bytes, without the size of the MemoryFragment struct
};

struct _free_memory_chunk { // Part of the memory space made up of a whole number of memory blocks
    size_t free_flag : 1; // 1 if free, otherwise 0
    size_t size : (sizeof(size_t) * 8 - 1); // size of the memory chunk in memory blocks
    // Free memory chunks are organized in a binary heap, and the following are pointers to their relatives:
    _free_memory_chunk* left;
    _free_memory_chunk* right;
    _free_memory_chunk* parent;

    inline void _init_chunk(size_t sz, _free_memory_chunk *lft = nullptr, _free_memory_chunk *rgt = nullptr, _free_memory_chunk *par = nullptr) {
        free_flag = 1;
        size = sz;
        left = lft;
        right = rgt;
        parent = par;
    }
};

constexpr uint8 MAX_FRAGMENT_COUNT_BITS = 6;
constexpr uint8 MAX_FRAGMENT_COUNT = (1 << MAX_FRAGMENT_COUNT_BITS) - 1;
constexpr uint8 FRAGMENT_STARTING_COUNT = 0;

struct _allocation_memory_chunk final : public _internal_memory_chunk { // Same as FreeMemoryChunk
    _allocation_memory_chunk *next_chunk = nullptr; // Next chunk in the linked list of allocated chunks of a PCB
    size_t fragment_count : MAX_FRAGMENT_COUNT_BITS; //Number of fragments in a chunk - 1 (0 means 1 fragment)
    size_t largest_free_fragment : (sizeof(size_t) * 8 - MAX_FRAGMENT_COUNT_BITS); // Largest free fragment in the memory chunk
};

extern _free_memory_chunk* _mem_root; // Root the free memory heap
extern _free_memory_chunk* _last_chunk; // The chunk most to the right at the deepest level of the free memory heap

void _init_memory();

void *_mem_alloc_(size_t);

void* _mem_alloc(size_t);

int _mem_free(void *);

void* _allocate_chunk(size_t size);

int _free_chunk(_internal_memory_chunk* memChunk);

void _free_chunk_list(void*);

#ifdef __cplusplus
}
#endif

#endif
