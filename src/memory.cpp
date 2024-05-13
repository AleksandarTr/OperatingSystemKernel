#include "../h/memory.h"
#include "../h/c_api.h"
#include "../h/process.h"
#include "../h/system.h"
#include "../h/thread.h"

struct MemoryFragment { // Part of the assignable memory area of a memory chunk
    size_t freeFlag : 1; // 1 if free, otherwise 0
    size_t size : (sizeof(size_t) * 8 - 1); // size of the memory fragment in bytes, without the size of the MemoryFragment struct
};

struct FreeMemoryChunk { // Part of the memory space made up of a whole number of memory blocks
    size_t freeFlag : 1; // 1 if free, otherwise 0
    size_t size : (sizeof(size_t) * 8 - 1); // size of the memory chunk in memory blocks
    // Free memory chunks are organized in a binary heap, and the following are pointers to their relatives:
    FreeMemoryChunk* left;
    FreeMemoryChunk* right;
    FreeMemoryChunk* parent;

    inline void initChunk(size_t sz, FreeMemoryChunk *lft = nullptr, FreeMemoryChunk *rgt = nullptr, FreeMemoryChunk *par = nullptr) {
        freeFlag = 1;
        size = sz;
        left = lft;
        right = rgt;
        parent = par;
    }
};

constexpr uint8 maxFragmentCountBits = 6;
constexpr uint8 maxFragmentCount = (1 << maxFragmentCountBits) - 1;
constexpr uint8 fragmentStartingCount = 0;

struct AllocationMemoryChunk final : public InternalMemoryChunk { // Same as FreeMemoryChunk
    AllocationMemoryChunk *nextChunk = nullptr; // Next chunk in the linked list of allocated chunks of a PCB
    size_t fragmentCount : maxFragmentCountBits; //Number of fragments in a chunk - 1 (0 means 1 fragment)
    size_t largestFreeFragment : (sizeof(size_t) * 8 - maxFragmentCountBits); // Largest free fragment in the memory chunk
};

FreeMemoryChunk* memRoot; // Root the free memory heap
FreeMemoryChunk* lastChunk; // The chunk most to the right at the deepest level of the free memory heap

void _init_memory() {
    size_t start = ((size_t) HEAP_START_ADDR + MEM_BLOCK_SIZE - 1) / MEM_BLOCK_SIZE; // Get address of the start of the heap aligned to MEM_BLOCK_SIZE
    size_t end = (size_t) HEAP_END_ADDR / MEM_BLOCK_SIZE; // Get address of the end of the heap aligned to MEM_BLOCK_SIZE

    // Initialize FreeMemoryChunk structure at the start of the heap and set its size to the size of the whole heap
    memRoot = (FreeMemoryChunk*) (start * MEM_BLOCK_SIZE);
    memRoot->initChunk(end - start);
    lastChunk = memRoot;
}

// Swap parent and child in memory heap; order of arguments is important
void heapSwap(FreeMemoryChunk* child, FreeMemoryChunk* parent) {
    FreeMemoryChunk *t1 = child->left, *t2 = child->right;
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
void longHeapSwap(FreeMemoryChunk* node1, FreeMemoryChunk* node2) {
    if(node1->parent == node2) {
        heapSwap(node1, node2);
        return;
    }
    else if(node2->parent == node1) {
        heapSwap(node2, node1);
        return;
    }

    FreeMemoryChunk *l = node1->left, *r = node1->right, *p = node1->parent;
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
void removeChunk() {
    if(!memRoot) return; // root of the heap doesn't exist
    //Special case: Root doesn't have children, remove it and set all pointers to the heap to null
    if(!memRoot->left && !memRoot->right) {
        memRoot = nullptr;
        lastChunk = nullptr;
        return;
    }

    //Find second to last node, aka the most right node in the deepest level of the heap if the last node were not in the tree
    FreeMemoryChunk* itr = lastChunk;
    while(itr->parent && itr->parent->left == itr) itr = itr->parent;
    if(itr != memRoot) itr = itr->parent->left;
    while(itr->right) itr = itr->right;

    //Swap places between last node and root and then remove all pointers to root from the heap
    longHeapSwap(lastChunk, memRoot);
    if(memRoot->parent->left == memRoot) memRoot->parent->left = nullptr;
    else memRoot->parent->right = nullptr;

    //If any of the lastChunk's children are bigger than it, the bigger one becomes the new Root, otherwise the lastChunk becomes the new root node
    //If the children and bigger and of equal size, than the left child becomes the new root
    FreeMemoryChunk* newRoot = lastChunk;
    if(lastChunk->right && lastChunk->left->size < lastChunk->right->size && lastChunk->right->size > lastChunk->size) newRoot = lastChunk->right;
    else if(lastChunk->left && lastChunk->left->size > lastChunk->size) newRoot = lastChunk->left;

    //Push new root down the heap until the heap condition is met
    while((lastChunk->left && lastChunk->size < lastChunk->left->size) || (lastChunk->right && lastChunk->size < lastChunk->right->size)) {
        if(lastChunk->right && lastChunk->left->size < lastChunk->right->size) heapSwap(lastChunk->right, lastChunk);
        else heapSwap(lastChunk->left, lastChunk);
    }

    //If the second to last node hasn't been moved and if it wasn't the previous root, which was just removed, set it as the last node
    //If the second to last mode has been moved, it means last node moved it and is its child now, so stays as the last node
    //If the second to last node was the root, it means that the last node is now in the place of the second to last node, so nothing needs to be changed
    if(!itr->left && !itr->right && itr != memRoot) lastChunk = itr;
    memRoot = newRoot;
}

// Removed specified memChunk from heap
void removeChunk(FreeMemoryChunk* memChunk) {
    if(!memChunk) return; // Invalid argument
    if(memChunk == memRoot) {
        removeChunk();
        return;
    }

    //Find the second to last node in the free memory heap
    FreeMemoryChunk* itr = lastChunk;
    while(itr->parent && itr->parent->left == itr) itr = itr->parent;
    if(itr != memRoot) itr = itr->parent->left;
    while(itr->right) itr = itr->right;

    //If the last node is the specified chunk, the pointer to the last node is just removed
    if(lastChunk == memChunk) {
        if(lastChunk->parent->left == lastChunk) lastChunk->parent->left = nullptr;
        else lastChunk->parent->right = nullptr;
        lastChunk = itr;
        return;
    }

    //Swap specified chunk and last chunk and remove any pointers to the specified chunk in the heap
    longHeapSwap(lastChunk, memChunk);
    if(memChunk->parent->left == memChunk) memChunk->parent->left = nullptr;
    else memChunk->parent->right = nullptr;

    //Last chunk could now be anywhere in the heap
    //First the chunk is moved down until it satisfies the heap condition
    while((lastChunk->left && lastChunk->size < lastChunk->left->size) || (lastChunk->right && lastChunk->size < lastChunk->right->size)) {
        if(lastChunk->right && (!lastChunk->left || lastChunk->left->size < lastChunk->right->size)) heapSwap(lastChunk->right, lastChunk);
        else heapSwap(lastChunk->left, lastChunk);
    }
    //Second the chunk is moved up until it satisfied the heap condition
    //Only one of these operations will actually happen (or none if the chunk is in the appropriate position)
    while(lastChunk->parent && lastChunk->parent->size < lastChunk->size) heapSwap(lastChunk, lastChunk->parent);

    //If the last chunk has been moved to the position of the root, it becomes the new root
    if(!lastChunk->parent) memRoot = lastChunk;
    //If the second to last node hasn't been moved and if it wasn't the previous root, which was just removed, set it as the last node
    //If the second to last mode has been moved, it means last node moved it and is its child now, so stays as the last node
    //If the second to last node was the root, it means that the last node is now in the place of the second to last node, so nothing needs to be changed
    if(!itr->left && !itr->right && itr != memChunk) lastChunk = itr;
}

//Link the specified chunk into the free memory heap
void addChunk(FreeMemoryChunk* memChunk) {
    if(!memChunk) return; //Invalid argument

    //If the heap doesn't exist, the memChunk becomes the whole heap
    if(!memRoot) {
        memRoot = memChunk;
        lastChunk = memChunk;
        memChunk->initChunk(memChunk->size);
        return;
    }

    //Find the parent of the node, whose child will be the specified node
    FreeMemoryChunk* newLastChunk;
    if(lastChunk->parent && lastChunk->parent->left == lastChunk) {
        //If the last node is the left child of its parent, the new node will be the last node's right sibling
        lastChunk->parent->right = memChunk;
        newLastChunk = lastChunk->parent;
        memChunk->initChunk(memChunk->size, nullptr, nullptr, lastChunk->parent);
    }
    else {
        //Otherwise, we have to find the left most node in the second-deepest level of the heap
        FreeMemoryChunk *itr = lastChunk;
        while (itr->parent && itr->parent->right == itr) itr = itr->parent;
        if (itr->parent) itr = itr->parent->right;
        while (itr->left) itr = itr->left;

        //The new chunk then becomes the found node's left child
        itr->left = memChunk;
        newLastChunk = itr;
        memChunk->initChunk(memChunk->size, nullptr, nullptr, itr);
    }

    //Now the new node is moved up the heap, until the heap condition is met
    while(memChunk->parent && memChunk->parent->size < memChunk->size) heapSwap(memChunk, memChunk->parent);
    //If memChunk doesn't have children, it means that it wasn't moved and is the new last node
    if(!memChunk->left && !memChunk->right) lastChunk = memChunk;
    //Otherwise memChunk and its initial parent swapped places and the initial parent is the new last node
    else lastChunk = newLastChunk;
    //If the new chunk reached the top it becomes the new root
    if(!memChunk->parent) memRoot = memChunk;
}

inline void updateNextChunk(FreeMemoryChunk* memChunk, void* value) {
    //If the next chunk is memory isn't free and the given chunk is free, the previous field of the next chunk will be set to the given chunk
    InternalMemoryChunk *nextChunk = (InternalMemoryChunk*)((char*) memChunk + memChunk->size * MEM_BLOCK_SIZE);
    if(nextChunk >= HEAP_END_ADDR) return;
    if(!nextChunk->freeFlag) nextChunk->previousChunk = value;
}

void* _allocate_chunk(size_t size) {
    //Only the kernel can execute this function
    //if(size == 0 || !isPrivileged()) return nullptr;
    FreeMemoryChunk* allocatedChunk = memRoot;
    if(!allocatedChunk || allocatedChunk->size < size) return nullptr;
    if(!allocatedChunk->freeFlag) {
        _turn_off();
        return nullptr; //Fatal error: memory corruption
    }

    //Remove memory chunk from heap
    removeChunk();
    if(size < allocatedChunk->size) {
        //If the chunk is too big, remove the excess and create new memory chunk
        FreeMemoryChunk *newChunk = (FreeMemoryChunk*)(((char*)allocatedChunk) + size * MEM_BLOCK_SIZE);
        newChunk->size = allocatedChunk->size - size;
        addChunk(newChunk);
        //Signify to the formerly next chunk that the position of the previous free chunk has changed
        updateNextChunk(newChunk, (void*) newChunk);
    }
    //If the chunk is just the right size, just signify to the next chunk, that its previous chunk is no longer free
    else updateNextChunk(allocatedChunk, nullptr);

    //Set all the chunk's pointer to null to hide them from the user
    allocatedChunk->initChunk(size);
    allocatedChunk->freeFlag = 0;
    //There can be no free chunk before this one, because if there were, it would be a part of this chunk
    ((InternalMemoryChunk*) allocatedChunk)->previousChunk = nullptr;
    return (void*) allocatedChunk;
}

void tryChunkMerge(FreeMemoryChunk* memChunk) {
    //Find the next chunk and check if it's free
    FreeMemoryChunk* nextChunk = (FreeMemoryChunk*) ((char*) memChunk + memChunk->size * MEM_BLOCK_SIZE);
    if(!nextChunk->freeFlag) return;

    //If it's free, it's removed from the heap and its size is added to the provided chunk
    memChunk->size += nextChunk->size;
    removeChunk(nextChunk);
}

int _free_chunk(InternalMemoryChunk* memChunk) {
    if(!memChunk) return -1; //Invalid argument
    if(memChunk->freeFlag) return -2; //Error: Trying to free a free chunk
    memChunk->freeFlag = 1;
    FreeMemoryChunk* prevChunk = (FreeMemoryChunk*) memChunk->previousChunk;

    //Add the chunk to the heap and try to merge it with the next and previous chunk
    addChunk((FreeMemoryChunk*) memChunk);
    tryChunkMerge((FreeMemoryChunk*) memChunk);
    if(prevChunk) tryChunkMerge(prevChunk);
    updateNextChunk((FreeMemoryChunk*) memChunk, (void*) memChunk);
    return 0;
}

inline void allocateFragment(AllocationMemoryChunk* chunk, MemoryFragment *frag, size_t size) {
    frag->freeFlag = false;
    //If the remaining fragment is too small to fit the MemoryFragment structure, the whole fragment is allocated
    if(frag->size - size <= sizeof(MemoryFragment)) return;

    //Make new fragment from the excess size of the given fragment
    MemoryFragment *newFrag = (MemoryFragment*)((char*) frag + size + sizeof(MemoryFragment));
    newFrag->freeFlag = true;
    newFrag->size = frag->size - size - sizeof(MemoryFragment);
    frag->size = size;
    chunk->fragmentCount++;
}

inline void initFragmentInChunk(AllocationMemoryChunk* memChunk, PCB *pcb) {
    //Add chunk to the process' memory chunks
    memChunk->largestFreeFragment = memChunk->size * MEM_BLOCK_SIZE - sizeof(MemoryFragment) - sizeof(AllocationMemoryChunk);
    memChunk->nextChunk = (AllocationMemoryChunk*) pcb->memoryHeader->memory;
    memChunk->fragmentCount = fragmentStartingCount;
    pcb->memoryHeader->memory = memChunk;

    //Make one fragment which occupies the whole free space of the memory chunk
    MemoryFragment* firstFrag = (MemoryFragment*) ((char*) memChunk + sizeof(AllocationMemoryChunk));
    firstFrag->size = memChunk->largestFreeFragment;
    firstFrag->freeFlag = true;
}

inline void initFragmentsInChunk(AllocationMemoryChunk* memChunk, PCB *pcb) {
    //Add chunk to the process' memory chunks
    memChunk->largestFreeFragment = MEM_BLOCK_SIZE - 2 * sizeof(MemoryFragment) - sizeof(AllocationMemoryChunk);
    memChunk->nextChunk = (AllocationMemoryChunk*) pcb->memoryHeader->memory;
    memChunk->fragmentCount = fragmentStartingCount + 1;
    pcb->memoryHeader->memory = memChunk;

    //Make one fragment which occupies the whole free space of the memory chunk
    MemoryFragment* firstFrag = (MemoryFragment*) ((char*) memChunk + sizeof(AllocationMemoryChunk));
    firstFrag->size = memChunk->largestFreeFragment;
    firstFrag->freeFlag = true;

    MemoryFragment* secondFrag = (MemoryFragment*) ((char*) memChunk + MEM_BLOCK_SIZE - sizeof(MemoryFragment));
    secondFrag->size = (memChunk->size - 1) * MEM_BLOCK_SIZE;
    secondFrag->freeFlag = false;
}

inline void findLargestFragment(AllocationMemoryChunk* memChunk) {
    //Find the largest free fragment in the given chunk
    memChunk->largestFreeFragment = 0;
    size_t chunkSize = memChunk->size * MEM_BLOCK_SIZE - sizeof(AllocationMemoryChunk);
    MemoryFragment *fragItr = (MemoryFragment*)((char*) memChunk + sizeof(AllocationMemoryChunk));
    while(chunkSize > 0) {
        if(fragItr->freeFlag && memChunk->largestFreeFragment < fragItr->size) memChunk->largestFreeFragment = fragItr->size;
        chunkSize -= fragItr->size + sizeof(MemoryFragment);
        fragItr = (MemoryFragment*)((char*) fragItr + fragItr->size + sizeof(MemoryFragment));
    }
}

bool tryExpandingChunk(AllocationMemoryChunk* memChunk, size_t size) {
    size_t blockSize = (size + MEM_BLOCK_SIZE - 1) / MEM_BLOCK_SIZE;
    FreeMemoryChunk* nextChunk = (FreeMemoryChunk*)((char*) memChunk + memChunk->size * MEM_BLOCK_SIZE);
    if(!nextChunk->freeFlag) return false;
    if(nextChunk->size < blockSize) return false;

    removeChunk(nextChunk);
    if(nextChunk->size > blockSize) {
        FreeMemoryChunk* newChunk = (FreeMemoryChunk*)((char*) nextChunk + blockSize * MEM_BLOCK_SIZE);
        newChunk->size = nextChunk->size - blockSize;
        addChunk(newChunk);
        updateNextChunk(newChunk, newChunk);
    }
    else updateNextChunk(memRoot, nullptr);

    memChunk->size += blockSize;
    return true;
}

void* _mem_alloc_(size_t size) {
    PCB *pcb = runningProcess;

    AllocationMemoryChunk *itr = (AllocationMemoryChunk*) pcb->memoryHeader->memory;
    MemoryFragment* res;
    while(itr) {
        if(itr->largestFreeFragment < size * MEM_BLOCK_SIZE) {
            itr = itr->nextChunk;
            continue;
        }
        res = (MemoryFragment*)((char*) itr + sizeof(AllocationMemoryChunk));
        size_t chunkSize = itr->size * MEM_BLOCK_SIZE - sizeof(AllocationMemoryChunk);

        while(chunkSize > 0) {
            if(((size_t) res + sizeof(MemoryFragment)) % MEM_BLOCK_SIZE == 0 && res->size >= size * MEM_BLOCK_SIZE) {
                allocateFragment(itr, res, size * MEM_BLOCK_SIZE);
                return (char*) res + sizeof(MemoryFragment);
            }

            chunkSize -= res->size + sizeof(MemoryFragment);
            res = (MemoryFragment*)((char*) res + sizeof(MemoryFragment) + res->size);
        }
        itr = itr->nextChunk;
    }

    //TODO: Add chunk expansion

    itr = (AllocationMemoryChunk*) _allocate_chunk(size + 1);
    if(!itr) return nullptr;
    res = (MemoryFragment*) ((char*)itr + MEM_BLOCK_SIZE - sizeof(MemoryFragment));
    initFragmentsInChunk(itr, pcb);
    return (char*) res + sizeof(MemoryFragment);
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
    size_t blockSize = (size + sizeof(AllocationMemoryChunk) + sizeof(MemoryFragment) + MEM_BLOCK_SIZE - 1) / MEM_BLOCK_SIZE;

    //Find a chunk, which has enough space to allocate the requested size
    AllocationMemoryChunk *itr = (AllocationMemoryChunk*) pcb->memoryHeader->memory;
    while(itr && itr->largestFreeFragment < size) itr = itr->nextChunk;

    if(!itr) {
        itr = (AllocationMemoryChunk*) pcb->memoryHeader->memory;
        while(itr) {
            if(itr->fragmentCount < maxFragmentCount) {
                FreeMemoryChunk *nextChunk = (FreeMemoryChunk *) ((char *) itr + itr->size * MEM_BLOCK_SIZE);
                if(nextChunk->freeFlag && nextChunk->size >= blockSize) break;
            }
            itr = itr->nextChunk;
        }

        if(itr) {
            MemoryFragment *fragItr = (MemoryFragment*) ((char*) itr + sizeof(AllocationMemoryChunk));
            size_t chunkSize = itr->size * MEM_BLOCK_SIZE - sizeof(AllocationMemoryChunk) - sizeof(MemoryFragment) - fragItr->size;
            while(chunkSize > 0) {
                fragItr = (MemoryFragment*) ((char*) fragItr + sizeof(MemoryFragment) + fragItr->size);
                chunkSize -= fragItr->size + sizeof(MemoryFragment);
            }

            if(fragItr->freeFlag) {
                if(fragItr->size >= size) {
                    _thread_exit();
                    return nullptr; //Memory chunk corruption
                }
                if(tryExpandingChunk(itr, size - fragItr->size)) {
                    fragItr->size += (size - fragItr->size + MEM_BLOCK_SIZE - 1) / MEM_BLOCK_SIZE * MEM_BLOCK_SIZE;
                    itr->largestFreeFragment = fragItr->size;
                }
                else itr = nullptr;
            }
            else {
                if(tryExpandingChunk(itr, size + sizeof(MemoryFragment))) {
                    MemoryFragment* newFrag = (MemoryFragment*)((char*) fragItr + fragItr->size + sizeof(MemoryFragment));
                    newFrag->freeFlag = true;
                    newFrag->size = (size + sizeof(MemoryFragment) + MEM_BLOCK_SIZE - 1) / MEM_BLOCK_SIZE * MEM_BLOCK_SIZE - sizeof(MemoryFragment);
                    itr->largestFreeFragment = newFrag->size;
                    itr->fragmentCount++;
                }
                else itr = nullptr;
            }
        }
    }

    //If no chunk is found, try to allocate a new chunk for the process
    if(!itr) {
        itr = (AllocationMemoryChunk*) _allocate_chunk(blockSize);
        if(!itr) return nullptr;
        initFragmentInChunk(itr, pcb);
    }

    //Find the fragment which can hold the requested size
    size_t chunkSize = itr->size * MEM_BLOCK_SIZE - sizeof(AllocationMemoryChunk);
    MemoryFragment *fragItr = (MemoryFragment*)((char*) itr + sizeof(AllocationMemoryChunk));
    while(chunkSize > 0) {
        if(fragItr->freeFlag && fragItr->size >= size) {
            //The fragment is found, allocated and returned
            size_t fragSize = fragItr->size;
            allocateFragment(itr, fragItr, size);
            if(itr->largestFreeFragment == fragSize) findLargestFragment(itr); //Update largestFreeFragment if needed
            return (char*) fragItr + sizeof(MemoryFragment);
        }

        chunkSize -= fragItr->size + sizeof(MemoryFragment);
        fragItr = (MemoryFragment*)((char*) fragItr + fragItr->size + sizeof(MemoryFragment));
    }

    _thread_exit();
    return nullptr;
}

inline void tryFragmentMerge(MemoryFragment* memFrag, AllocationMemoryChunk* memChunk) {
    //Get next fragment and check if it's free
    MemoryFragment* nextFrag = (MemoryFragment*) ((char*) memFrag + memFrag->size + sizeof(MemoryFragment));
    if((char*) nextFrag >= (char*) memChunk + memChunk->size * MEM_BLOCK_SIZE) return;
    //If the next fragment is free, add it's size to the current fragment's
    if(nextFrag->freeFlag) memFrag->size += nextFrag->size + sizeof(MemoryFragment);
    //Update largestFreeFragment if necessary
    if(memChunk->largestFreeFragment < memFrag->size) memChunk->largestFreeFragment = memFrag->size;
    memChunk->fragmentCount--;
}

int _mem_free(void *fragment) {
    PCB *pcb = runningProcess;
    AllocationMemoryChunk* itr = (AllocationMemoryChunk*) pcb->memoryHeader->memory;
    MemoryFragment *memFrag = (MemoryFragment*) ((char*) fragment - sizeof(MemoryFragment));
    if(memFrag->freeFlag) {
        _thread_exit();
        return -3; //Trying to deallocate a free fragment
    }

    //Find the memory chunk to which the fragment belongs
    bool found = false;
    AllocationMemoryChunk* prev = nullptr;
    while(itr) {
        if (itr < fragment && (char *) itr + itr->size * MEM_BLOCK_SIZE > fragment) {
            found = true;
            break;
        }
        prev = itr;
        itr = itr->nextChunk;
    }
    if(!found) {
        _thread_exit();
        return -4; //Trying to deallocate a fragment, which does not belong the process
    }
    if(memFrag->size > itr->size * MEM_BLOCK_SIZE) {
        _thread_exit();
        return -5; //Fatal Error: Fragment corrupted
    }

    //Find the previous fragment
    MemoryFragment *prevFrag = nullptr;
    MemoryFragment *fragItr = (MemoryFragment*) ((char*) itr + sizeof(AllocationMemoryChunk));
    size_t chunkSize = itr->size * MEM_BLOCK_SIZE - sizeof(AllocationMemoryChunk);
    while(chunkSize > 0 && fragItr != memFrag) {
        prevFrag = fragItr;
        chunkSize -= fragItr->size + sizeof(MemoryFragment);
        fragItr = (MemoryFragment*) ((char*) fragItr + fragItr->size + sizeof(MemoryFragment));
    }
    if(memFrag != fragItr) {
        _thread_exit();
        return -6; //Memory chunk is corrupted
    }

    //Try merging the newly freed fragment with the next and the previous fragment
    memFrag->freeFlag = true;
    tryFragmentMerge(memFrag, itr);
    if(prevFrag && prevFrag->freeFlag) tryFragmentMerge(prevFrag, itr);

    //If there are no more assigned fragments left in the chunk, free the chunk
    if(itr->largestFreeFragment == itr->size * MEM_BLOCK_SIZE - sizeof(AllocationMemoryChunk) - sizeof(MemoryFragment)) {
        if(prev) prev->nextChunk = itr->nextChunk;
        else pcb->memoryHeader->memory = itr->nextChunk;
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
    auto *itr = (AllocationMemoryChunk*) list;
    while(itr) {
        AllocationMemoryChunk* prev = itr;
        itr = itr->nextChunk;
        _free_chunk(prev);
    }
}