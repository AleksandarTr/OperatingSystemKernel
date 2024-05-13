#include "../h/memory.h"
#include "../h/c_api.h"
#include "../h/process.h"
#include "../h/system.h"
#include "../h/thread.h"

_free_memory_chunk* _mem_root = nullptr;
_free_memory_chunk* _last_chunk = nullptr;

void _init_memory() {
    size_t start = ((size_t) HEAP_START_ADDR + MEM_BLOCK_SIZE - 1) / MEM_BLOCK_SIZE; // Get address of the start of the heap aligned to MEM_BLOCK_SIZE
    size_t end = (size_t) HEAP_END_ADDR / MEM_BLOCK_SIZE; // Get address of the end of the heap aligned to MEM_BLOCK_SIZE

    // Initialize _free_memory_chunk structure at the start of the heap and set its size to the size of the whole heap
    _mem_root = (_free_memory_chunk*) (start * MEM_BLOCK_SIZE);
    _mem_root->_init_chunk(end - start);
    _last_chunk = _mem_root;
}

// Swap parent and child in memory heap; order of arguments is important
void _heap_swap(_free_memory_chunk* child, _free_memory_chunk* parent) {
    _free_memory_chunk *t1 = child->left, *t2 = child->right;
    if(parent->left == child) {
        if(parent->right) parent->right->parent = child;
        child->left = parent;
    }
    else child->left = parent->left;

    if(parent->right == child) {
        child->right = parent;
        if(parent->left) parent->left->parent = child;
    }
    else child->right = parent->right;

    child->parent = parent->parent;
    parent->left = t1;
    parent->right = t2;

    if(parent->parent) {
        if(parent->parent->left == parent) parent->parent->left = child;
        else parent->parent->right = child;
    }
    parent->parent = child;
}

// Swap any two nodes in free memory heap; the order of arguments is not important
void _long_heap_swap(_free_memory_chunk* node1, _free_memory_chunk* node2) {
    if(node1->parent == node2) {
        _heap_swap(node1, node2);
        return;
    }
    else if(node2->parent == node1) {
        _heap_swap(node2, node1);
        return;
    }

    _free_memory_chunk *l = node1->left, *r = node1->right, *p = node1->parent;
    if(node1->left) node1->left->parent = node2;
    node1->left = node2->left;

    if(node1->right) node1->right->parent = node2;
    node1->right = node2->right;

    if(node1->parent) {
        if(node1->parent->left == node1) node1->parent->left = node2;
        else node1->parent->right = node2;
    }
    node1->parent = node2->parent;

    if(node2->left) node2->left->parent = node1;
    node2->left = l;

    if(node2->right) node2->right->parent = node1;
    node2->right = r;

    if(node2->parent) {
        if(node2->parent->left == node2) node2->parent->left = node1;
        else node2->parent->right = node1;
    }
    node2->parent = p;
}

// Remove the root of the free memory heap
void _remove_chunk() {
    if(!_mem_root) return; // root of the heap doesn't exist
    //Special case: Root doesn't have children, remove it and set all pointers to the heap to null
    if(!_mem_root->left && !_mem_root->right) {
        _mem_root = nullptr;
        _last_chunk = nullptr;
        return;
    }

    //Find second to last node, aka the most right node in the deepest level of the heap if the last node were not in the tree
    _free_memory_chunk* itr = _last_chunk;
    while(itr->parent && itr->parent->left == itr) itr = itr->parent;
    if(itr != _mem_root) itr = itr->parent->left;
    while(itr->right) itr = itr->right;

    //Swap places between last node and root and then remove all pointers to root from the heap
    _long_heap_swap(_last_chunk, _mem_root);
    if(_mem_root->parent->left == _mem_root) _mem_root->parent->left = nullptr;
    else _mem_root->parent->right = nullptr;

    //If any of the _last_chunk's children are bigger than it, the bigger one becomes the new Root, otherwise the _last_chunk becomes the new root node
    //If the children and bigger and of equal size, than the left child becomes the new root
    _free_memory_chunk* new_root = _last_chunk;
    if(_last_chunk->right && _last_chunk->left->size < _last_chunk->right->size && _last_chunk->right->size > _last_chunk->size) new_root = _last_chunk->right;
    else if(_last_chunk->left && _last_chunk->left->size > _last_chunk->size) new_root = _last_chunk->left;

    //Push new root down the heap until the heap condition is met
    while((_last_chunk->left && _last_chunk->size < _last_chunk->left->size) || (_last_chunk->right && _last_chunk->size < _last_chunk->right->size)) {
        if(_last_chunk->right && _last_chunk->left->size < _last_chunk->right->size) _heap_swap(_last_chunk->right, _last_chunk);
        else _heap_swap(_last_chunk->left, _last_chunk);
    }

    //If the second to last node hasn't been moved and if it wasn't the previous root, which was just removed, set it as the last node
    //If the second to last mode has been moved, it means last node moved it and is its child now, so stays as the last node
    //If the second to last node was the root, it means that the last node is now in the place of the second to last node, so nothing needs to be changed
    if(!itr->left && !itr->right && itr != _mem_root) _last_chunk = itr;
    _mem_root = new_root;
}

// Removed specified mem_chunk from heap
void _remove_chunk(_free_memory_chunk* mem_chunk) {
    if(!mem_chunk) return; // Invalid argument
    if(mem_chunk == _mem_root) {
        _remove_chunk();
        return;
    }

    //Find the second to last node in the free memory heap
    _free_memory_chunk* itr = _last_chunk;
    while(itr->parent && itr->parent->left == itr) itr = itr->parent;
    if(itr != _mem_root) itr = itr->parent->left;
    while(itr->right) itr = itr->right;

    //If the last node is the specified chunk, the pointer to the last node is just removed
    if(_last_chunk == mem_chunk) {
        if(_last_chunk->parent->left == _last_chunk) _last_chunk->parent->left = nullptr;
        else _last_chunk->parent->right = nullptr;
        _last_chunk = itr;
        return;
    }

    //Swap specified chunk and last chunk and remove any pointers to the specified chunk in the heap
    _long_heap_swap(_last_chunk, mem_chunk);
    if(mem_chunk->parent->left == mem_chunk) mem_chunk->parent->left = nullptr;
    else mem_chunk->parent->right = nullptr;

    //Last chunk could now be anywhere in the heap
    //First the chunk is moved down until it satisfies the heap condition
    while((_last_chunk->left && _last_chunk->size < _last_chunk->left->size) || (_last_chunk->right && _last_chunk->size < _last_chunk->right->size)) {
        if(_last_chunk->right && (!_last_chunk->left || _last_chunk->left->size < _last_chunk->right->size)) _heap_swap(_last_chunk->right, _last_chunk);
        else _heap_swap(_last_chunk->left, _last_chunk);
    }
    //Second the chunk is moved up until it satisfied the heap condition
    //Only one of these operations will actually happen (or none if the chunk is in the appropriate position)
    while(_last_chunk->parent && _last_chunk->parent->size < _last_chunk->size) _heap_swap(_last_chunk, _last_chunk->parent);

    //If the last chunk has been moved to the position of the root, it becomes the new root
    if(!_last_chunk->parent) _mem_root = _last_chunk;
    //If the second to last node hasn't been moved and if it wasn't the previous root, which was just removed, set it as the last node
    //If the second to last mode has been moved, it means last node moved it and is its child now, so stays as the last node
    //If the second to last node was the root, it means that the last node is now in the place of the second to last node, so nothing needs to be changed
    if(!itr->left && !itr->right && itr != mem_chunk) _last_chunk = itr;
}

//Link the specified chunk into the free memory heap
void _add_chunk(_free_memory_chunk* mem_chunk) {
    if(!mem_chunk) return; //Invalid argument

    //If the heap doesn't exist, the mem_chunk becomes the whole heap
    if(!_mem_root) {
        _mem_root = mem_chunk;
        _last_chunk = mem_chunk;
        mem_chunk->_init_chunk(mem_chunk->size);
        return;
    }

    //Find the parent of the node, whose child will be the specified node
    _free_memory_chunk* new_last_chunk;
    if(_last_chunk->parent && _last_chunk->parent->left == _last_chunk) {
        //If the last node is the left child of its parent, the new node will be the last node's right sibling
        _last_chunk->parent->right = mem_chunk;
        new_last_chunk = _last_chunk->parent;
        mem_chunk->_init_chunk(mem_chunk->size, nullptr, nullptr, _last_chunk->parent);
    }
    else {
        //Otherwise, we have to find the left most node in the second-deepest level of the heap
        _free_memory_chunk *itr = _last_chunk;
        while (itr->parent && itr->parent->right == itr) itr = itr->parent;
        if (itr->parent) itr = itr->parent->right;
        while (itr->left) itr = itr->left;

        //The new chunk then becomes the found node's left child
        itr->left = mem_chunk;
        new_last_chunk = itr;
        mem_chunk->_init_chunk(mem_chunk->size, nullptr, nullptr, itr);
    }

    //Now the new node is moved up the heap, until the heap condition is met
    while(mem_chunk->parent && mem_chunk->parent->size < mem_chunk->size) _heap_swap(mem_chunk, mem_chunk->parent);
    //If mem_chunk doesn't have children, it means that it wasn't moved and is the new last node
    if(!mem_chunk->left && !mem_chunk->right) _last_chunk = mem_chunk;
    //Otherwise mem_chunk and its initial parent swapped places and the initial parent is the new last node
    else _last_chunk = new_last_chunk;
    //If the new chunk reached the top it becomes the new root
    if(!mem_chunk->parent) _mem_root = mem_chunk;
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
    _free_memory_chunk* allocated_chunk = _mem_root;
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

inline void _init_fragment_in_chunk(_allocation_memory_chunk* mem_chunk, PCB *pcb) {
    //Add chunk to the process' memory chunks
    mem_chunk->largest_free_fragment = mem_chunk->size * MEM_BLOCK_SIZE - sizeof(_memory_fragment) - sizeof(_allocation_memory_chunk);
    mem_chunk->next_chunk = (_allocation_memory_chunk*) pcb->memoryHeader->memory;
    mem_chunk->fragment_count = FRAGMENT_STARTING_COUNT;
    pcb->memoryHeader->memory = mem_chunk;

    //Make one fragment which occupies the whole free space of the memory chunk
    _memory_fragment* first_frag = (_memory_fragment*) ((char*) mem_chunk + sizeof(_allocation_memory_chunk));
    first_frag->size = mem_chunk->largest_free_fragment;
    first_frag->free_flag = true;
}

inline void _init_fragments_in_chunk(_allocation_memory_chunk* mem_chunk, PCB *pcb) {
    //Add chunk to the process' memory chunks
    mem_chunk->largest_free_fragment = MEM_BLOCK_SIZE - 2 * sizeof(_memory_fragment) - sizeof(_allocation_memory_chunk);
    mem_chunk->next_chunk = (_allocation_memory_chunk*) pcb->memoryHeader->memory;
    mem_chunk->fragment_count = FRAGMENT_STARTING_COUNT + 1;
    pcb->memoryHeader->memory = mem_chunk;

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
    size_t chunk_size = mem_chunk->size * MEM_BLOCK_SIZE - sizeof(_allocation_memory_chunk);
    _memory_fragment *frag_itr = (_memory_fragment*)((char*) mem_chunk + sizeof(_allocation_memory_chunk));
    while(chunk_size > 0) {
        if(frag_itr->free_flag && mem_chunk->largest_free_fragment < frag_itr->size) mem_chunk->largest_free_fragment = frag_itr->size;
        chunk_size -= frag_itr->size + sizeof(_memory_fragment);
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
    else _update_next_chunk(_mem_root, nullptr);

    mem_chunk->size += blockSize;
    return true;
}

void* _mem_alloc_(size_t size) {
    PCB *pcb = runningProcess;

    _allocation_memory_chunk *itr = (_allocation_memory_chunk*) pcb->memoryHeader->memory;
    _memory_fragment* res;
    while(itr) {
        if(itr->largest_free_fragment < size * MEM_BLOCK_SIZE) {
            itr = itr->next_chunk;
            continue;
        }
        res = (_memory_fragment*)((char*) itr + sizeof(_allocation_memory_chunk));
        size_t chunk_size = itr->size * MEM_BLOCK_SIZE - sizeof(_allocation_memory_chunk);

        while(chunk_size > 0) {
            if(((size_t) res + sizeof(_memory_fragment)) % MEM_BLOCK_SIZE == 0 && res->size >= size * MEM_BLOCK_SIZE) {
                _allocate_fragment(itr, res, size * MEM_BLOCK_SIZE);
                return (char*) res + sizeof(_memory_fragment);
            }

            chunk_size -= res->size + sizeof(_memory_fragment);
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
    PCB *pcb = runningProcess;
    size_t blockSize = (size + sizeof(_allocation_memory_chunk) + sizeof(_memory_fragment) + MEM_BLOCK_SIZE - 1) / MEM_BLOCK_SIZE;

    //Find a chunk, which has enough space to allocate the requested size
    _allocation_memory_chunk *itr = (_allocation_memory_chunk*) pcb->memoryHeader->memory;
    while(itr && itr->largest_free_fragment < size) itr = itr->next_chunk;

    if(!itr) {
        itr = (_allocation_memory_chunk*) pcb->memoryHeader->memory;
        while(itr) {
            if(itr->fragment_count < MAX_FRAGMENT_COUNT) {
                _free_memory_chunk *next_chunk = (_free_memory_chunk *) ((char *) itr + itr->size * MEM_BLOCK_SIZE);
                if(next_chunk->free_flag && next_chunk->size >= blockSize) break;
            }
            itr = itr->next_chunk;
        }

        if(itr) {
            _memory_fragment *frag_itr = (_memory_fragment*) ((char*) itr + sizeof(_allocation_memory_chunk));
            size_t chunk_size = itr->size * MEM_BLOCK_SIZE - sizeof(_allocation_memory_chunk) - sizeof(_memory_fragment) - frag_itr->size;
            while(chunk_size > 0) {
                frag_itr = (_memory_fragment*) ((char*) frag_itr + sizeof(_memory_fragment) + frag_itr->size);
                chunk_size -= frag_itr->size + sizeof(_memory_fragment);
            }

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
    size_t chunk_size = itr->size * MEM_BLOCK_SIZE - sizeof(_allocation_memory_chunk);
    _memory_fragment *frag_itr = (_memory_fragment*)((char*) itr + sizeof(_allocation_memory_chunk));
    while(chunk_size > 0) {
        if(frag_itr->free_flag && frag_itr->size >= size) {
            //The fragment is found, allocated and returned
            size_t frag_size = frag_itr->size;
            _allocate_fragment(itr, frag_itr, size);
            if(itr->largest_free_fragment == frag_size) _find_largest_fragment(itr); //Update largest_free_fragment if needed
            return (char*) frag_itr + sizeof(_memory_fragment);
        }

        chunk_size -= frag_itr->size + sizeof(_memory_fragment);
        frag_itr = (_memory_fragment*)((char*) frag_itr + frag_itr->size + sizeof(_memory_fragment));
    }

    _thread_exit();
    return nullptr;
}

inline void _try_fragment_merge(_memory_fragment* mem_frag, _allocation_memory_chunk* mem_chunk) {
    //Get next fragment and check if it's free
    _memory_fragment* next_frag = (_memory_fragment*) ((char*) mem_frag + mem_frag->size + sizeof(_memory_fragment));
    if((char*) next_frag >= (char*) mem_chunk + mem_chunk->size * MEM_BLOCK_SIZE) return;
    //If the next fragment is free, add it's size to the current fragment's
    if(next_frag->free_flag) mem_frag->size += next_frag->size + sizeof(_memory_fragment);
    //Update largest_free_fragment if necessary
    if(mem_chunk->largest_free_fragment < mem_frag->size) mem_chunk->largest_free_fragment = mem_frag->size;
    mem_chunk->fragment_count--;
}

int _mem_free(void *fragment) {
    PCB *pcb = runningProcess;
    _allocation_memory_chunk* itr = (_allocation_memory_chunk*) pcb->memoryHeader->memory;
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
    size_t chunk_size = itr->size * MEM_BLOCK_SIZE - sizeof(_allocation_memory_chunk);
    while(chunk_size > 0 && frag_itr != mem_frag) {
        prev_frag = frag_itr;
        chunk_size -= frag_itr->size + sizeof(_memory_fragment);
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
        else pcb->memoryHeader->memory = itr->next_chunk;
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