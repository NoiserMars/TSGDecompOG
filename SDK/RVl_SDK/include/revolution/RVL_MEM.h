#ifndef RVL_MEM_H
#define RVL_MEM_H

// Revolution SDK MEM: expanded heaps and the allocator interface over them.
struct MEMiHeapHead;
typedef MEMiHeapHead *MEMHeapHandle;

struct MEMAllocator {
    const void *pFunc;
    void *pHeap;
    unsigned long heapParam1;
    unsigned long heapParam2;
};

extern "C" {
MEMHeapHandle MEMCreateExpHeapEx(void *pvStart, unsigned long uSize, unsigned short usOptions);
void MEMInitAllocatorForExpHeap(MEMAllocator *pxAllocator, MEMHeapHandle xHeap, int iAlignment);
void *MEMAllocFromAllocator(MEMAllocator *pxAllocator, unsigned long uSize);
void MEMFreeToAllocator(MEMAllocator *pxAllocator, void *pvMemory);
}

typedef char MEMAllocatorSize[sizeof(MEMAllocator) == 16 ? 1 : -1];

#endif
