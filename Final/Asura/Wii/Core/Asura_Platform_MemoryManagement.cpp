// Wii platform memory. First positive heap request takes the whole current OS heap (page-aligned); later ones fail
// with -1; a zero request returns the end of main memory. g_xAllocationMutex is constructed at startup, but nothing
// in this file locks it.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_WiiThreadTypes.h"
#include "RVL_OS.h"

extern "C" {
extern int __OSCurrHeap;
void *OSGetArenaLo(void);
void *OSGetArenaHi(void);
void OSSetArenaLo(void *pvNewLo);
void *OSInitAlloc(void *pvArenaStart, void *pvArenaEnd, int iMaxHeaps);
int OSCreateHeap(void *pvStart, void *pvEnd);
int OSSetCurrentHeap(int iHeap);
void *OSAllocFromHeap(int iHeap, unsigned long uSize);
void *Asura_Wii_GetHeapMem(int iSize);
void Asura_Wii_OutOfMem(void);
}

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

static unsigned int g_uHeapSize;
static unsigned int g_uEndOfMainMem;
static Asura_Mutex g_xAllocationMutex;

void *Asura_Wii_GetHeapMem(int iSize)
{
    static bool bFirstTime = true;
    if (bFirstTime && iSize > 0) {
        bFirstTime = false;
        unsigned int uMem = (unsigned int)OSAllocFromHeap(__OSCurrHeap, g_uHeapSize);
        g_uEndOfMainMem = uMem + g_uHeapSize;
        if (uMem)
            return (void *)((uMem + 4095) & ~4095);
    }
    return iSize == 0 ? (void *)g_uEndOfMainMem : (void *)-1;
}

void Asura_Wii_OutOfMem(void)
// DOES_NOTHING: the out-of-memory report is compiled out of the release build.
{
}

void Asura_MemoryManagement_System::Platform_Initialise()
{
    int xTheHeap;
    void *pvArenaLow;
    void *pvArenaHigh;
    pvArenaLow = OSGetArenaLo();
    pvArenaHigh = OSGetArenaHi();
    pvArenaLow = OSInitAlloc(pvArenaLow, pvArenaHigh, 1);
    OSSetArenaLo(pvArenaLow);
    xTheHeap = OSCreateHeap((void *)(((unsigned int)pvArenaLow + 31) & ~31), (void *)((unsigned int)pvArenaHigh & ~31));
    OSSetCurrentHeap(xTheHeap);
    g_uHeapSize = ((unsigned int)pvArenaHigh & ~31) - (((unsigned int)pvArenaLow + 31) & ~31);
    if (g_uHeapSize > 24000000)
        OSReport("Detected 48Mb. Executable takes %u bytes.\n", 0x3000000 - g_uHeapSize);
    else
        OSReport("Detected 24Mb. Executable takes %u bytes.\n", 0x1800000 - g_uHeapSize);
    OSReport("Reserving %u bytes for OS.\n", 5000);
    g_uHeapSize = (g_uHeapSize - 5000) & ~31;
    OSReport("Initial heap size: %i\n", g_uHeapSize);
    OSSetArenaLo(pvArenaHigh);
}

void Asura_MemoryManagement_System::Platform_Shutdown()
{
}
