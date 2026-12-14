// GX display lists read straight from the level file, and the display-list blocks allocated in MEM2.
#include "Asura_MemoryManagement_System.h"
#include "Asura_FileAccess.h"
#include "Asura_Wii_MEM2.h"
#include "Asura_GX_DisplayList.h"

extern "C" void *memset(void *pvDestination, int iValue, unsigned long uSize);

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

void Asura_GX_DisplayList::Iterator::ReadFromFile(int iFileHandle, unsigned int uSize)
{
    Asura_FileAccess::ReadData(iFileHandle, m_pucCurrent, uSize, false);
    m_pucCurrent += uSize;
}

// Pads the list with zeros to the next 32-byte boundary (a full 32 bytes when it is already aligned).
void Asura_GX_DisplayList::Iterator::Finalize(Asura_GX_DisplayList &xList, bool bPadTo32)
{
    if (bPadTo32) {
        unsigned int uPad = 32 - ((m_pucCurrent - xList.m_pucData) & 31);
        memset(m_pucCurrent, 0, uPad);
        m_pucCurrent += uPad;
    }
}

// Allocates a block in MEM2, padded the same way when asked.
void Asura_GX_DisplayListBlock::Initialise(unsigned int uSize, bool bPadTo32)
{
    Release();
    unsigned int uAllocSize = uSize + (bPadTo32 ? 32 - (uSize & 31) : 0);
    void *pvData = Asura_Wii_MEM2::Allocate(uAllocSize, true);
    m_uSize = uAllocSize;
    m_pucData = (unsigned char *)pvData;
}

void Asura_GX_DisplayListBlock::Release()
{
    if (m_pucData) {
        Asura_Wii_MEM2::Free(m_pucData);
        m_uSize = 0;
        m_pucData = 0;
    }
}

// DOES_NOTHING: a block iterator needs no finishing.
void Asura_GX_DisplayListBlock::Iterator::Finalize(Asura_GX_DisplayListBlock &xBlock)
{
}
