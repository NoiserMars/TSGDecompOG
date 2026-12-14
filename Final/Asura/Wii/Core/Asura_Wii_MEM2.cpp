// Wii MEM2 allocation. First allocation makes all of MEM2 one expanded heap (32-byte aligned allocator). Failure
// panics with the file name and line.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Wii_MEM2.h"
#include "RVL_OS.h"
#include "RVL_MEM.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_MEM2_State Asura_Wii_MEM2::m_axPreviousStates[2];
static MEMAllocator s_xMem2Allocator;
bool Asura_Wii_MEM2::s_bInitialised;
unsigned int Asura_Wii_MEM2::s_uNumAllocations;
static MEMHeapHandle s_xHeapHandle;

void *Asura_Wii_MEM2::Allocate(unsigned long uSize, bool bOutOfMemoryIsFatal)
{
    if (!s_bInitialised) {
        unsigned long uArenaSize;
        void *pvArenaHi;
        void *pvArenaLo;
        pvArenaLo = OSGetMEM2ArenaLo();
        pvArenaHi = OSGetMEM2ArenaHi();
        uArenaSize = (unsigned long)pvArenaHi - (unsigned long)pvArenaLo;
        OSReport("Creating MEM2 heap: %u bytes\n", uArenaSize);
        s_xHeapHandle = MEMCreateExpHeapEx(pvArenaLo, uArenaSize, 0);
        if (!s_xHeapHandle) {
            OSPanic("Asura_Wii_MEM2.cpp", 51, "MEM2 heap allocation error.\n");
        } else {
            OSSetMEM2ArenaLo(pvArenaHi);
            MEMInitAllocatorForExpHeap(&s_xMem2Allocator, s_xHeapHandle, 32);
        }
        s_bInitialised = true;
        s_uNumAllocations = 0;
    }
    s_uNumAllocations++;
    return MEMAllocFromAllocator(&s_xMem2Allocator, uSize);
}

void Asura_Wii_MEM2::Free(void *pvData)
{
    s_uNumAllocations--;
    MEMFreeToAllocator(&s_xMem2Allocator, pvData);
}
