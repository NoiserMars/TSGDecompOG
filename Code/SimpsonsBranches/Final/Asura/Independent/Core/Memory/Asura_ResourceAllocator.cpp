// Resource allocator: allocates / frees memory blocks for the current resource type; keeps a stack of at most 16
// resource scopes.
#include "Asura_MemoryManagement_System.h"
#include "Asura_ResourceAllocator.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

ASURA_RESOURCE_TYPE Asura_ResourceAllocator::s_aeResourceStack[16];
int Asura_ResourceAllocator::s_iResourceStackIndex = -1;

bool Asura_ResourceAllocator::AllocateMemoryBlock(void *&rpvData, const unsigned int uSize, const unsigned int uCount,
                                                  const ASURA_ALIGN_ID eAlignment)
{
    unsigned int uNumBytes = uSize * uCount;
    if (uNumBytes == 0) {
        rpvData = 0;
        return true;
    }
    rpvData = memalign(eAlignment, uNumBytes);
    return true;
}

bool Asura_ResourceAllocator::DeallocateMemoryBlock(void *&rpvData)
{
    if (!rpvData)
        return false;
    free(rpvData);
    rpvData = 0;
    return true;
}

void Asura_ResourceAllocator::PushResource(const ASURA_RESOURCE_TYPE eType)
{
    if (s_iResourceStackIndex < 15)
        s_aeResourceStack[++s_iResourceStackIndex] = eType;
}

ASURA_RESOURCE_TYPE Asura_ResourceAllocator::PopResource()
{
    if (s_iResourceStackIndex >= 0)
        return s_aeResourceStack[s_iResourceStackIndex--];
    return ASURA_RESOURCE_UNSPECIFIED;
}
