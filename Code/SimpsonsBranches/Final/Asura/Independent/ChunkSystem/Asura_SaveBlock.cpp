// Save blocks. Memory that save data gets appended to; starts with an "Asura" header, ends with a 16-byte zero
// terminator.
#include "Asura_ProtoSaveBlock.h"
#include "Asura_MemoryManagement_System.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

extern "C" void *memcpy(void *destination, const void *source, unsigned long size);
extern "C" void free(void *memory);
extern "C" void *memalign(unsigned long alignment, unsigned long size);
#include "Asura_Platform_MemoryManagement.h"

bool Asura_ProtoSaveBlock::AddAsuraTerminator()
{
    char *pcDest = static_cast<char *>(GetAccessPointer(16));
    if (!pcDest) return false;
    // NOTE: the count is compared unsigned, as in the original.
    for (int i = 0; i < 16U; ++i) pcDest[i] = 0;
    return true;
}

// Appends data; fails if it doesn't fit.
bool Asura_ProtoSaveBlock::AddData(const void *pvSrc, int iSize)
{
    if (iSize < 0) return false;
    void *pvDest = GetAccessPointer(iSize);
    if (!pvDest) return false;
    memcpy(pvDest, pvSrc, iSize);
    return true;
}

// Empties the block, optionally writing the header again.
void Asura_ProtoSaveBlock::Clear(bool writeHeader)
{
    m_pcCurrentPos = m_pcStart;
    m_uSpaceLeft = m_uSize;
    m_uSpaceUsed = 0;
    if (writeHeader) AddData("Asura   ", 8);
}

// Cuts the block back to the given size.
void Asura_ProtoSaveBlock::Truncate(unsigned int size)
{
    if (size > m_uSpaceUsed) return;
    unsigned int removed = m_uSpaceUsed - size;
    m_uSpaceUsed -= removed;
    m_uSpaceLeft += removed;
    m_pcCurrentPos -= removed;
}

// Save block owning a 16-byte aligned buffer.
Asura_StaticSaveBlock::Asura_StaticSaveBlock(int iBufferSize)
{
    m_pcStart = static_cast<char *>(memalign(16, iBufferSize));
    m_uSize = iBufferSize;
    Clear(true);
}

Asura_StaticSaveBlock::~Asura_StaticSaveBlock()
{
    free(m_pcStart);
    m_pcStart = 0;
}

// Reserves the next size bytes, returns their start; 0 if no room.
void *Asura_StaticSaveBlock::GetAccessPointer(int size)
{
    if (size < 0) return 0;
    if (size > m_uSpaceLeft) return 0;
    char *result = m_pcCurrentPos;
    m_uSpaceUsed += size;
    m_uSpaceLeft -= size;
    m_pcCurrentPos += size;
    return result;
}
