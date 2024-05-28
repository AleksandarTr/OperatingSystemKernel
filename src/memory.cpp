#include "../inc/memory.h"
#include "../inc/syscall_c.h"
#include "../inc/system.h"
#include "../inc/thread.h"
#include "../inc/syscall_cpp.hpp"

_free_memory_chunk* _mem_head = nullptr;

void _init_memory() {
    size_t start = ((size_t) HEAP_START_ADDR + MEM_BLOCK_SIZE - 1) / MEM_BLOCK_SIZE; // Get address of the start of the heap aligned to MEM_BLOCK_SIZE
    size_t end = (size_t) HEAP_END_ADDR / MEM_BLOCK_SIZE; // Get address of the end of the heap aligned to MEM_BLOCK_SIZE

    // Initialize _free_memory_chunk structure at the start of the heap and set its size to the size of the whole heap
    _mem_head = (_free_memory_chunk*) (start * MEM_BLOCK_SIZE);
    _mem_head->_init_chunk(end - start);
}

// Remove the head element of the free memory list
void _remove_chunk() {
    if(!_mem_head) return; // root of the memory list doesn't exist
    _mem_head = _mem_head->next;
    if(_mem_head) _mem_head->prev = nullptr;
}

// Removed specified mem_chunk from free memory list
void _remove_chunk(_free_memory_chunk* mem_chunk) {
    if(!mem_chunk) return; // Invalid argument

    if(mem_chunk->prev) mem_chunk->prev->next = mem_chunk->next;
    else _mem_head = mem_chunk->next;
    if(mem_chunk->next) mem_chunk->next->prev = mem_chunk->prev;
}

//Link the specified chunk into the free memory heap
void _add_chunk(_free_memory_chunk* mem_chunk) {
    if(!mem_chunk) return; //Invalid argument

    //Find the elements which will follow and be behind the newly added element
    _free_memory_chunk *prev = nullptr;
    _free_memory_chunk *next = _mem_head;
    while(next && next->size > mem_chunk->size) prev = next, next = next->next;

    //Link the new chunk into the list
    if(prev) prev->next = mem_chunk;
    else _mem_head = mem_chunk;
    if(next) next->prev = mem_chunk;

    //Initialize the new chunk's metadata
    mem_chunk->_init_chunk(mem_chunk->size, prev, next);
}

//Set the prev_chunk field of the chunk in memory following mem_chunk to value
inline void _update_next_chunk(_free_memory_chunk* mem_chunk, void* value) {
    //If the next chunk is memory isn't free and the given chunk is free, the previous field of the next chunk will be set to the given chunk
    _internal_memory_chunk *next_chunk = (_internal_memory_chunk*)((char*) mem_chunk + mem_chunk->size * MEM_BLOCK_SIZE);
    if(next_chunk >= HEAP_END_ADDR) return; //If the chunk is outside the heap
    if(!next_chunk->free_flag) next_chunk->prev_chunk = value;
}

void* _allocate_chunk(size_t size) {
    if(size == 0) return nullptr; // Invalid argument
    //Check if the head of the memory can store the requested size
    _free_memory_chunk* allocated_chunk = _mem_head;
    if(!allocated_chunk || allocated_chunk->size < size) return nullptr;
    if(!allocated_chunk->free_flag) {
        _turn_off();
        return nullptr; //Fatal error: memory corruption (Non-free chunk in the free memory list)
    }

    //Remove memory chunk from heap
    _remove_chunk();
    if(size < allocated_chunk->size) {
        //If the chunk is too big, remove the excess and create new memory chunk
        _free_memory_chunk *new_chunk = (_free_memory_chunk*)(((char*)allocated_chunk) + size * MEM_BLOCK_SIZE);
        new_chunk->size = allocated_chunk->size - size;
        _add_chunk(new_chunk);
        //Signify to the formerly next chunk that the position of the previous free chunk has changed
        _update_next_chunk(new_chunk, (void*) new_chunk);
    }
    //If the chunk is just the right size, just signify to the next chunk, that its previous chunk is no longer free
    else _update_next_chunk(allocated_chunk, nullptr);

    //Set all the chunk's pointer to null to hide them from the user
    allocated_chunk->_init_chunk(size);
    allocated_chunk->free_flag = 0;
    //There can be no free chunk before this one, because if there were, it would be a part of this chunk
    ((_internal_memory_chunk*) allocated_chunk)->prev_chunk = nullptr;
    return (void*) allocated_chunk;
}

//Merge the provided and the following chunk, if that's not possible the function has no effect
void _try_chunk_merge(_free_memory_chunk* mem_chunk, bool remove) {
    //Find the next chunk and check if it's free
    _free_memory_chunk* next_chunk = (_free_memory_chunk*) ((char*) mem_chunk + mem_chunk->size * MEM_BLOCK_SIZE);
    if(next_chunk >= HEAP_END_ADDR) return;
    if(!next_chunk->free_flag) {
        ((_internal_memory_chunk*) next_chunk)->prev_chunk = mem_chunk;
        return;
    }
    if(remove) _remove_chunk(next_chunk);
    //If it's free, it's removed from the heap and its size is added to the provided chunk
    mem_chunk->size += next_chunk->size;
    //Remove the chunks from the linked list and add the newly incremented chunk back to maintain the non-ascending order
    _update_next_chunk((_free_memory_chunk*) mem_chunk, (void*) mem_chunk);
}

int _free_chunk(_internal_memory_chunk* mem_chunk) {
    if(!mem_chunk) return -1; //Invalid argument
    if(mem_chunk->free_flag) return -2; //Error: Trying to free a free chunk
    mem_chunk->free_flag = 1;
    _free_memory_chunk* prev_chunk = (_free_memory_chunk*) mem_chunk->prev_chunk;

    //Merge with the next chunk
    _try_chunk_merge((_free_memory_chunk*) mem_chunk, true);
    //Merge with the previous chunk if it is free
    if(prev_chunk && prev_chunk->free_flag) {
        _try_chunk_merge(prev_chunk, false);
        //Remove and readd the previous chunk to maintain the non-ascending order
        _remove_chunk(prev_chunk);
        _add_chunk(prev_chunk);
    }
    else _add_chunk((_free_memory_chunk*) mem_chunk);
    return 0;
}

//Mark fragment as allocated and split it if it's too big for its content
inline void _allocate_fragment(_allocation_memory_chunk* chunk, _memory_fragment *frag, size_t size) {
    frag->free_flag = false;
    //If the remaining fragment is too small to fit the _memory_fragment structure, the whole fragment is allocated
    if(frag->size - size <= sizeof(_memory_fragment)) return;

    //Make new fragment from the excess size of the given fragment
    _memory_fragment *new_frag = (_memory_fragment*)((char*) frag + size + sizeof(_memory_fragment));
    new_frag->free_flag = true;
    new_frag->size = frag->size - size - sizeof(_memory_fragment);
    frag->size = size;
    chunk->fragment_count++;
}

//Initialize the fragment in a newly allocated chunk
inline void _init_fragment_in_chunk(_allocation_memory_chunk* mem_chunk, _process_control_block *pcb) {
    //Add chunk to the process' memory chunks
    mem_chunk->largest_free_fragment = mem_chunk->size * MEM_BLOCK_SIZE - sizeof(_memory_fragment) - sizeof(_allocation_memory_chunk);
    mem_chunk->next_chunk = (_allocation_memory_chunk*) pcb->memory_header->memory;
    mem_chunk->fragment_count = FRAGMENT_STARTING_COUNT;
    pcb->memory_header->memory = mem_chunk;

    //Make one fragment which occupies the whole free space of the memory chunk
    _memory_fragment* first_frag = (_memory_fragment*) ((char*) mem_chunk + sizeof(_allocation_memory_chunk));
    first_frag->size = mem_chunk->largest_free_fragment;
    first_frag->free_flag = true;
}

//Find the largest fragment in a chunk if the previously largest was just allocated
inline void _find_largest_fragment(_allocation_memory_chunk* mem_chunk) {
    mem_chunk->largest_free_fragment = 0;
    _memory_fragment *frag_itr = (_memory_fragment*)((char*) mem_chunk + sizeof(_allocation_memory_chunk));
    for(int i = 0; i <= mem_chunk->fragment_count; i++){
        if(frag_itr->free_flag && mem_chunk->largest_free_fragment < frag_itr->size) mem_chunk->largest_free_fragment = frag_itr->size;
        frag_itr = (_memory_fragment*)((char*) frag_itr + frag_itr->size + sizeof(_memory_fragment));
    }
}

//If there is enough space after the chunk, increase its size
bool _try_expanding_chunk(_allocation_memory_chunk* mem_chunk, size_t size) {
    //Check if the next chunk is free and big enough
    size_t blockSize = (size + MEM_BLOCK_SIZE - 1) / MEM_BLOCK_SIZE;
    _free_memory_chunk* next_chunk = (_free_memory_chunk*)((char*) mem_chunk + mem_chunk->size * MEM_BLOCK_SIZE);
    if(!next_chunk->free_flag) return false;
    if(next_chunk->size < blockSize) return false;

    //Remove the next chunk and update the provided chunk's size
    _remove_chunk(next_chunk);
    mem_chunk->size += blockSize;
    if(next_chunk->size > blockSize) {
        //If the chunk is bigger than requested, make a new chunk
        _free_memory_chunk* new_chunk = (_free_memory_chunk*)((char*) next_chunk + blockSize * MEM_BLOCK_SIZE);
        new_chunk->size = next_chunk->size - blockSize;
        _add_chunk(new_chunk);
        _update_next_chunk(new_chunk, new_chunk);
    }
    else _update_next_chunk((_free_memory_chunk*) mem_chunk, nullptr);

    return true;
}

void *mem_alloc(size_t) {
    register void* result asm("a0");
    asm volatile("mv a1, a0\n"
                 "mv a0, %0\n"
                 "ecall" :: "r" (REGULAR_MEM_ALLOC));
    return result;
}

void *_mem_alloc(size_t size, _process_control_block *pcb) {
    if(size == 0) return nullptr; //Invalid argument
    if(!pcb) return nullptr; //Invalid argument
    size_t blockSize = (size + sizeof(_allocation_memory_chunk) + sizeof(_memory_fragment) + MEM_BLOCK_SIZE - 1) / MEM_BLOCK_SIZE;

    //Find a chunk, which has enough space to allocate the requested size
    _allocation_memory_chunk *itr = (_allocation_memory_chunk*) pcb->memory_header->memory;
    while(itr && itr->largest_free_fragment < size) itr = itr->next_chunk;

#ifdef ENABLE_CHUNK_EXPANSION
    //Try to expand a chunk
    if(!itr) {
        //Find a chunk that can be expanded
        itr = (_allocation_memory_chunk*) pcb->memory_header->memory;
        while(itr) {
            if(itr->fragment_count < MAX_FRAGMENT_COUNT) {
                _free_memory_chunk *next_chunk = (_free_memory_chunk *) ((char *) itr + itr->size * MEM_BLOCK_SIZE);
                if(next_chunk->free_flag && next_chunk->size >= blockSize) break;
            }
            itr = itr->next_chunk;
        }

        //A chunk which can be expanded was found
        if(itr) {
            //Find the last fragment
            _memory_fragment *frag_itr = (_memory_fragment*) ((char*) itr + sizeof(_allocation_memory_chunk));
            for(int i = 0; i < itr->fragment_count; i++)
                frag_itr = (_memory_fragment*) ((char*) frag_itr + sizeof(_memory_fragment) + frag_itr->size);

            //If the last fragment is free, the size by which the chunk needs to be expanded is lower
            if(frag_itr->free_flag) {
                //If the chunk can fit the requested space, it means the largest_free_fragment information is inaccurate
                if(frag_itr->size >= size) {
                    _thread_exit();
                    return nullptr; //Memory chunk corruption
                }
                //If the expansion succeeds increase the fragment size, otherwise request chunk allocation
                if(_try_expanding_chunk(itr, size - frag_itr->size)) {
                    frag_itr->size += (size - frag_itr->size + MEM_BLOCK_SIZE - 1) / MEM_BLOCK_SIZE * MEM_BLOCK_SIZE;
                    itr->largest_free_fragment = frag_itr->size;
                }
                else itr = nullptr;
            }
            else {
                //If the last fragment is not free, expand the chunk and make a new fragment
                if(_try_expanding_chunk(itr, size + sizeof(_memory_fragment))) {
                    _memory_fragment* new_frag = (_memory_fragment*)((char*) frag_itr + frag_itr->size + sizeof(_memory_fragment));
                    new_frag->free_flag = true;
                    new_frag->size = (size + sizeof(_memory_fragment) + MEM_BLOCK_SIZE - 1) / MEM_BLOCK_SIZE * MEM_BLOCK_SIZE - sizeof(_memory_fragment);
                    itr->largest_free_fragment = new_frag->size;
                    itr->fragment_count++;
                }
                else itr = nullptr;
            }
        }
    }
#endif

    //If no chunk is found, try to allocate a new chunk for the process
    if(!itr) {
        itr = (_allocation_memory_chunk*) _allocate_chunk(blockSize);
        if(!itr) return nullptr;
        _init_fragment_in_chunk(itr, pcb);
    }

    //Find the fragment which can hold the requested size
    _memory_fragment *frag_itr = (_memory_fragment*)((char*) itr + sizeof(_allocation_memory_chunk));
    for(int i = 0; i <= itr->fragment_count; i++) {
        if(frag_itr->free_flag && frag_itr->size >= size) {
            //The fragment is found, allocated and returned
            size_t frag_size = frag_itr->size;
            _allocate_fragment(itr, frag_itr, size);
            if(itr->largest_free_fragment == frag_size) _find_largest_fragment(itr); //Update largest_free_fragment if needed
            return (char*) frag_itr + sizeof(_memory_fragment);
        }
        frag_itr = (_memory_fragment*)((char*) frag_itr + frag_itr->size + sizeof(_memory_fragment));
    }

    return nullptr; //No fragment can hold the requested size, this return should never be reached
}

inline void _try_fragment_merge(_memory_fragment* mem_frag, _allocation_memory_chunk* mem_chunk) {
    //Get next fragment and check if it's free
    _memory_fragment* next_frag = (_memory_fragment*) ((char*) mem_frag + mem_frag->size + sizeof(_memory_fragment));
    if((char*) next_frag >= (char*) mem_chunk + mem_chunk->size * MEM_BLOCK_SIZE) return;
    //If the next fragment is free, add it's size to the current fragment's
    if(next_frag->free_flag) {
        mem_frag->size += next_frag->size + sizeof(_memory_fragment);
        mem_chunk->fragment_count--;
    }
}

int _mem_free(void *fragment, _process_control_block *pcb) {
    if(!fragment) return -3; //Invalid argument
    if(!pcb) return -3; //Invalid argument
    _allocation_memory_chunk* itr = (_allocation_memory_chunk*) pcb->memory_header->memory;
    _memory_fragment *mem_frag = (_memory_fragment*) ((char*) fragment - sizeof(_memory_fragment));
    if(mem_frag->free_flag) return -4; //Trying to deallocate a free fragment

    //Find the memory chunk to which the fragment belongs
    bool found = false;
    _allocation_memory_chunk* prev = nullptr;
    while(itr) {
        if (itr < fragment && (char *) itr + itr->size * MEM_BLOCK_SIZE > fragment) {
            found = true;
            break;
        }
        prev = itr;
        itr = itr->next_chunk;
    }
    if(!found) {
#ifdef KILL_THREAD_ON_INVALID_FREE
        _thread_exit();
#endif
        return -5; //Memory access violation: trying to deallocate a fragment, which does not belong the process
    }
    if(mem_frag->size > itr->size * MEM_BLOCK_SIZE) {
#ifdef KILL_THREAD_ON_INVALID_FREE
        _thread_exit();
#endif
        return -6; //Fatal Error: Fragment corrupted
    }

    //Find the previous fragment
    _memory_fragment *prev_frag = nullptr;
    _memory_fragment *frag_itr = (_memory_fragment*) ((char*) itr + sizeof(_allocation_memory_chunk));
    for(int i = 0; i < itr->fragment_count && frag_itr != mem_frag; i++) {
        prev_frag = frag_itr;
        frag_itr = (_memory_fragment*) ((char*) frag_itr + frag_itr->size + sizeof(_memory_fragment));
    }
    if(mem_frag != frag_itr) {
#ifdef KILL_THREAD_ON_INVALID_FREE
        _thread_exit();
#endif
        return -7; //Memory chunk is corrupted
    }

    //Try merging the newly freed fragment with the next and the previous fragment
    mem_frag->free_flag = true;
    _try_fragment_merge(mem_frag, itr);
    if(prev_frag && prev_frag->free_flag) {
        _try_fragment_merge(prev_frag, itr);
        if(itr->largest_free_fragment < prev_frag->size) itr->largest_free_fragment = prev_frag->size;
    }
    else if(itr->largest_free_fragment < mem_frag->size) itr->largest_free_fragment = mem_frag->size;

    //If there are no more assigned fragments left in the chunk, free the chunk
    if(itr->fragment_count == FRAGMENT_STARTING_COUNT) {
        if(prev) prev->next_chunk = itr->next_chunk;
        else pcb->memory_header->memory = itr->next_chunk;
        return _free_chunk(itr);
    }
    return 0;
}

int mem_free(void*) {
    register int exitCode asm("a0");
    asm volatile("mv a1, a0\n"
                 "mv a0, %0\n"
                 "ecall" :: "r" (MEM_FREE));
    return exitCode;
}

void _free_chunk_list(void* list) {
    auto *itr = (_allocation_memory_chunk*) list;
    while(itr) {
        _allocation_memory_chunk* prev = itr;
        itr = itr->next_chunk;
        _free_chunk(prev);
    }
}

void* operator new (size_t size) {
    return mem_alloc(size);
}

void operator delete (void* mem) {
    if(!mem) return;
    if(mem_free(mem)) thread_exit();
}