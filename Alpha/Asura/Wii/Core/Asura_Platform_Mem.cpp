// Wii memory helpers; copy and set forward to the C library.
#include "Asura_Mem_Prototype.h"
#include "Asura_MemoryManagement_System.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

void *Asura_Mem::Platform_Copy(void *pvDestination, const void *pvSource, unsigned long uSize)
{
    return memcpy(pvDestination, pvSource, uSize);
}

void *Asura_Mem::Platform_Set(void *pvDestination, int iValue, unsigned long uSize)
{
    return memset(pvDestination, iValue, uSize);
}
