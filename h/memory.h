#ifndef PROJECT_MEMORY_H
#define PROJECT_MEMORY_H

#include "../lib/hw.h"
#include "../h/process.h"

#define ENABLE_CHUNK_EXPANSION
#define KILL_THREAD_ON_INVALID_FREE

//Metadata about an allocated chunk
struct _internal_memory_chunk {
    size_t free_flag : 1; // 1 if free, otherwise 0
    size_t size : (sizeof(size_t) * 8 - 1); // size of the memory chunk in memory blocks
    void* prev_chunk; // Chunk behind this one in memory, null if the previous chunk is allocated; used for merging free chunks into larger chunks
};

// Part of the assignable memory area of a memory chunk
struct _memory_fragment {
    size_t free_flag : 1; // 1 if free, otherwise 0
    size_t size : (sizeof(size_t) * 8 - 1); // size of the memory fragment in bytes, without the size of the MemoryFragment struct
};

// Part of the memory space made up of a whole number of memory blocks
struct _free_memory_chunk {
    size_t free_flag : 1; // 1 if free, otherwise 0
    size_t size : (sizeof(size_t) * 8 - 1); // size of the memory chunk in memory blocks
    // Free memory chunks are organized in a binary heap, and the following are pointers to their relatives:
    _free_memory_chunk* prev; //Previous and next chunk in the linked list of free memory chunks
    _free_memory_chunk* next;

    inline void _init_chunk(size_t sz, _free_memory_chunk *prv = nullptr, _free_memory_chunk *nxt = nullptr) {
        free_flag = 1;
        size = sz;
        prev = prv;
        next = nxt;
    }
};

constexpr uint8 MAX_FRAGMENT_COUNT_BITS = 6; //Number of bits used to store the number of fragments
constexpr uint8 MAX_FRAGMENT_COUNT = (1 << MAX_FRAGMENT_COUNT_BITS) - 1; //Maximum number of fragments a chunk can have
constexpr uint8 FRAGMENT_STARTING_COUNT = 0; //When a chunk is initially allocated, it gets this number as the number of fragments

//Struct used to store information about the fragments used in allocations with mem_alloc
struct _allocation_memory_chunk final : public _internal_memory_chunk {
    _allocation_memory_chunk *next_chunk = nullptr; // Next chunk in the linked list of allocated chunks of a PCB
    size_t fragment_count : MAX_FRAGMENT_COUNT_BITS; //Number of fragments in a chunk - 1 (0 means 1 fragment)
    size_t largest_free_fragment : (sizeof(size_t) * 8 - MAX_FRAGMENT_COUNT_BITS); // Largest free fragment in the memory chunk
};

extern _free_memory_chunk* _mem_head; // Head of the free memory linked list, the linked list is sorted non-ascendingly to enable a best-fit algorithm for chunk selection

void _init_memory(); // Initialize all memory structures to allow for memory allocation and deallocation

void* _mem_alloc(size_t, _process_control_block *pcb = _running_process); // Internal function called with the syscall for mem_alloc

int _mem_free(void *, _process_control_block *pcb = _running_process); // Internal function called with the syscall for mem_free

void* _allocate_chunk(size_t size); // Function for allocation a memory chunk, returns a pointer to _internal_memory_chunk of the allocated chunk

int _free_chunk(_internal_memory_chunk* memChunk); // Deallocate a memory chunk, the argument is the pointer to the _internal_memory_chunk

void _free_chunk_list(void*); // Deallocate all chunks in a memory header linked list

#endif
