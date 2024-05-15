#include "../h/memory.h"
#include "../h/c_api.h"
#include "../h/process.h"
#include "../h/system.h"
#include "../h/thread.h"

_free_memory_chunk* _mem_head = nullptr;

void _init_memory() {
    size_t start = ((size_t) HEAP_START_ADDR + MEM_BLOCK_SIZE - 1) / MEM_BLOCK_SIZE; // Get address of the start of the heap aligned to MEM_BLOCK_SIZE
    size_t end = (size_t) HEAP_END_ADDR / MEM_BLOCK_SIZE; // Get address of the end of the heap aligned to MEM_BLOCK_SIZE

    // Initialize _free_memory_chunk structure at the start of the heap and set its size to the size of the whole heap
    _mem_head = (_free_memory_chunk*) (start * MEM_BLOCK_SIZE);
    _mem_head->_init_chunk(end - start);
}

// Remove the root of the free memory heap
void _remove_chunk() {
    if(!_mem_head) return; // root of the heap doesn't exist
    _mem_head = _mem_head->next;
    if(_mem_head) _mem_head->prev = nullptr;
}

// Removed specified mem_chunk from heap
void _remove_chunk(_free_memory_chunk* mem_chunk) {
    if(!mem_chunk) return; // Invalid argument

    if(mem_chunk->prev) mem_chunk->prev->next = mem_chunk->next;
    else _mem_head = mem_chunk->next;
    if(mem_chunk->next) mem_chunk->next->prev = mem_chunk->prev;
}

//Link the specified chunk into the free memory heap
void _add_chunk(_free_memory_chunk* mem_chunk) {
    if(!mem_chunk) return; //Invalid argument

    _free_memory_chunk *prev = nullptr;
    _free_memory_chunk *next = _mem_head;
    while(next && next->size > mem_chunk->size) prev = next, next = next->next;

    if(prev) prev->next = mem_chunk;
    else _mem_head = mem_chunk;
    if(next) next->prev = mem_chunk;

    mem_chunk->_init_chunk(mem_chunk->size, prev, next);
}

inline void _update_next_chunk(_free_memory_chunk* mem_chunk, void* value) {
    //If the next chunk is memory isn't free and the given chunk is free, the previous field of the next chunk will be set to the given chunk
    _internal_memory_chunk *next_chunk = (_internal_memory_chunk*)((char*) mem_chunk + mem_chunk->size * MEM_BLOCK_SIZE);
    if(next_chunk >= HEAP_END_ADDR) return;
    if(!next_chunk->free_flag) next_chunk->prev_chunk = value;
}

void* _allocate_chunk(size_t size) {
    //Only the kernel can execute this function
    //if(size == 0 || !isPrivileged()) return nullptr;
    _free_memory_chunk* allocated_chunk = _mem_head;
    if(!allocated_chunk || allocated_chunk->size < size) return nullptr;
    if(!allocated_chunk->free_flag) {
        _turn_off();
        return nullptr; //Fatal error: memory corruption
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

void _try_chunk_merge(_free_memory_chunk* mem_chunk) {
    //Find the next chunk and check if it's free
    _free_memory_chunk* next_chunk = (_free_memory_chunk*) ((char*) mem_chunk + mem_chunk->size * MEM_BLOCK_SIZE);
    if(!next_chunk->free_flag) return;

    //If it's free, it's removed from the heap and its size is added to the provided chunk
    mem_chunk->size += next_chunk->size;
    _remove_chunk(next_chunk);
    _remove_chunk(mem_chunk);
    _add_chunk(mem_chunk);
}

int _free_chunk(_internal_memory_chunk* mem_chunk) {
    if(!mem_chunk) return -1; //Invalid argument
    if(mem_chunk->free_flag) return -2; //Error: Trying to free a free chunk
    mem_chunk->free_flag = 1;
    _free_memory_chunk* prev_chunk = (_free_memory_chunk*) mem_chunk->prev_chunk;

    //Add the chunk to the heap and try to merge it with the next and previous chunk
    _add_chunk((_free_memory_chunk*) mem_chunk);
    _try_chunk_merge((_free_memory_chunk*) mem_chunk);
    if(prev_chunk) _try_chunk_merge(prev_chunk);
    _update_next_chunk((_free_memory_chunk*) mem_chunk, (void*) mem_chunk);
    return 0;
}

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

inline void _init_fragments_in_chunk(_allocation_memory_chunk* mem_chunk, _process_control_block *pcb) {
    //Add chunk to the process' memory chunks
    mem_chunk->largest_free_fragment = MEM_BLOCK_SIZE - 2 * sizeof(_memory_fragment) - sizeof(_allocation_memory_chunk);
    mem_chunk->next_chunk = (_allocation_memory_chunk*) pcb->memory_header->memory;
    mem_chunk->fragment_count = FRAGMENT_STARTING_COUNT + 1;
    pcb->memory_header->memory = mem_chunk;

    //Make one fragment which occupies the whole free space of the memory chunk
    _memory_fragment* first_frag = (_memory_fragment*) ((char*) mem_chunk + sizeof(_allocation_memory_chunk));
    first_frag->size = mem_chunk->largest_free_fragment;
    first_frag->free_flag = true;

    _memory_fragment* second_frag = (_memory_fragment*) ((char*) mem_chunk + MEM_BLOCK_SIZE - sizeof(_memory_fragment));
    second_frag->size = (mem_chunk->size - 1) * MEM_BLOCK_SIZE;
    second_frag->free_flag = false;
}

inline void _find_largest_fragment(_allocation_memory_chunk* mem_chunk) {
    //Find the largest free fragment in the given chunk
    mem_chunk->largest_free_fragment = 0;
    _memory_fragment *frag_itr = (_memory_fragment*)((char*) mem_chunk + sizeof(_allocation_memory_chunk));
    for(int i = 0; i <= mem_chunk->fragment_count; i++){
        if(frag_itr->free_flag && mem_chunk->largest_free_fragment < frag_itr->size) mem_chunk->largest_free_fragment = frag_itr->size;
        frag_itr = (_memory_fragment*)((char*) frag_itr + frag_itr->size + sizeof(_memory_fragment));
    }
}

bool _try_expanding_chunk(_allocation_memory_chunk* mem_chunk, size_t size) {
    size_t blockSize = (size + MEM_BLOCK_SIZE - 1) / MEM_BLOCK_SIZE;
    _free_memory_chunk* next_chunk = (_free_memory_chunk*)((char*) mem_chunk + mem_chunk->size * MEM_BLOCK_SIZE);
    if(!next_chunk->free_flag) return false;
    if(next_chunk->size < blockSize) return false;

    _remove_chunk(next_chunk);
    if(next_chunk->size > blockSize) {
        _free_memory_chunk* new_chunk = (_free_memory_chunk*)((char*) next_chunk + blockSize * MEM_BLOCK_SIZE);
        new_chunk->size = next_chunk->size - blockSize;
        _add_chunk(new_chunk);
        _update_next_chunk(new_chunk, new_chunk);
    }
    else _update_next_chunk(_mem_head, nullptr);

    mem_chunk->size += blockSize;
    return true;
}

void* _mem_alloc_(size_t size) {
    _process_control_block *pcb = _running_process;

    _allocation_memory_chunk *itr = (_allocation_memory_chunk*) pcb->memory_header->memory;
    _memory_fragment* res;
    while(itr) {
        if(itr->largest_free_fragment < size * MEM_BLOCK_SIZE) {
            itr = itr->next_chunk;
            continue;
        }
        res = (_memory_fragment*)((char*) itr + sizeof(_allocation_memory_chunk));

        for(int i = 0; i <= itr->fragment_count; i++) {
            if(((size_t) res + sizeof(_memory_fragment)) % MEM_BLOCK_SIZE == 0 && res->size >= size * MEM_BLOCK_SIZE) {
                _allocate_fragment(itr, res, size * MEM_BLOCK_SIZE);
                return (char*) res + sizeof(_memory_fragment);
            }
            res = (_memory_fragment*)((char*) res + sizeof(_memory_fragment) + res->size);
        }
        itr = itr->next_chunk;
    }

    //TODO: Add chunk expansion

    itr = (_allocation_memory_chunk*) _allocate_chunk(size + 1);
    if(!itr) return nullptr;
    res = (_memory_fragment*) ((char*)itr + MEM_BLOCK_SIZE - sizeof(_memory_fragment));
    _init_fragments_in_chunk(itr, pcb);
    return (char*) res + sizeof(_memory_fragment);
}

void *mem_alloc(size_t) {
    register void* result asm("a0");
    asm volatile("mv a1, a0\n"
                 "mv a0, %0\n"
                 "ecall" :: "r" (REGULAR_MEM_ALLOC));
    return result;
}

void *_mem_alloc(size_t size) {
    _process_control_block *pcb = _running_process;
    size_t blockSize = (size + sizeof(_allocation_memory_chunk) + sizeof(_memory_fragment) + MEM_BLOCK_SIZE - 1) / MEM_BLOCK_SIZE;

    //Find a chunk, which has enough space to allocate the requested size
    _allocation_memory_chunk *itr = (_allocation_memory_chunk*) pcb->memory_header->memory;
    while(itr && itr->largest_free_fragment < size) itr = itr->next_chunk;

    if(!itr) {
        itr = (_allocation_memory_chunk*) pcb->memory_header->memory;
        while(itr) {
            if(itr->fragment_count < MAX_FRAGMENT_COUNT) {
                _free_memory_chunk *next_chunk = (_free_memory_chunk *) ((char *) itr + itr->size * MEM_BLOCK_SIZE);
                if(next_chunk->free_flag && next_chunk->size >= blockSize) break;
            }
            itr = itr->next_chunk;
        }

        if(itr) {
            _memory_fragment *frag_itr = (_memory_fragment*) ((char*) itr + sizeof(_allocation_memory_chunk));
            for(int i = 0; i < itr->fragment_count; i++)
                frag_itr = (_memory_fragment*) ((char*) frag_itr + sizeof(_memory_fragment) + frag_itr->size);

            if(frag_itr->free_flag) {
                if(frag_itr->size >= size) {
                    _thread_exit();
                    return nullptr; //Memory chunk corruption
                }
                if(_try_expanding_chunk(itr, size - frag_itr->size)) {
                    frag_itr->size += (size - frag_itr->size + MEM_BLOCK_SIZE - 1) / MEM_BLOCK_SIZE * MEM_BLOCK_SIZE;
                    itr->largest_free_fragment = frag_itr->size;
                }
                else itr = nullptr;
            }
            else {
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

    return nullptr;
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
    //Update largest_free_fragment if necessary
    if(mem_chunk->largest_free_fragment < mem_frag->size) mem_chunk->largest_free_fragment = mem_frag->size;
}

int _mem_free(void *fragment) {
    _process_control_block *pcb = _running_process;
    _allocation_memory_chunk* itr = (_allocation_memory_chunk*) pcb->memory_header->memory;
    _memory_fragment *mem_frag = (_memory_fragment*) ((char*) fragment - sizeof(_memory_fragment));
    if(mem_frag->free_flag) {
        _thread_exit();
        return -3; //Trying to deallocate a free fragment
    }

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
        _thread_exit();
        return -4; //Trying to deallocate a fragment, which does not belong the process
    }
    if(mem_frag->size > itr->size * MEM_BLOCK_SIZE) {
        _thread_exit();
        return -5; //Fatal Error: Fragment corrupted
    }

    //Find the previous fragment
    _memory_fragment *prev_frag = nullptr;
    _memory_fragment *frag_itr = (_memory_fragment*) ((char*) itr + sizeof(_allocation_memory_chunk));
    for(int i = 0; i < itr->fragment_count && frag_itr != mem_frag; i++) {
        prev_frag = frag_itr;
        frag_itr = (_memory_fragment*) ((char*) frag_itr + frag_itr->size + sizeof(_memory_fragment));
    }
    if(mem_frag != frag_itr) {
        _thread_exit();
        return -6; //Memory chunk is corrupted
    }

    //Try merging the newly freed fragment with the next and the previous fragment
    mem_frag->free_flag = true;
    _try_fragment_merge(mem_frag, itr);
    if(prev_frag && prev_frag->free_flag) _try_fragment_merge(prev_frag, itr);

    //If there are no more assigned fragments left in the chunk, free the chunk
    if(itr->largest_free_fragment == itr->size * MEM_BLOCK_SIZE - sizeof(_allocation_memory_chunk) - sizeof(_memory_fragment)) {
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