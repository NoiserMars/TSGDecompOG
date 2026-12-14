#ifndef ASURA_RESOURCE_ALLOCATOR_H
#define ASURA_RESOURCE_ALLOCATOR_H

extern "C" void *memalign(unsigned long alignment, unsigned long size);
extern "C" void free(void *memory);

// Resource type a block is allocated for. Loaders push it while allocating.
enum ASURA_RESOURCE_TYPE {
    ASURA_RESOURCE_UNSPECIFIED = 0,
    ASURA_RESOURCE_AABB_TREE = 1,
    ASURA_RESOURCE_ANIMATION = 2,
    ASURA_RESOURCE_COLLISION_MESH = 3,
    ASURA_RESOURCE_CUTSCENE = 4,
    ASURA_RESOURCE_ENVIRONMENT_MESH = 5,
    ASURA_RESOURCE_FRAGMENT = 6,
    ASURA_RESOURCE_GAMESCENE = 7,
    ASURA_RESOURCE_GLOBAL_ILLUMATION = 8,
    ASURA_RESOURCE_META_MUSIC = 9,
    ASURA_RESOURCE_MODULE = 10,
    ASURA_RESOURCE_MODULE_REVERB = 11,
    ASURA_RESOURCE_OBJECT_MESH = 12,
    ASURA_RESOURCE_OBJECT_HIERARCHY_MESH = 13,
    ASURA_RESOURCE_PFX = 14,
    ASURA_RESOURCE_SKINNED_MESH = 15,
    ASURA_RESOURCE_SOUND_SAMPLE = 16,
    ASURA_RESOURCE_STATIC_CORONA = 17,
    ASURA_RESOURCE_STATIC_MESSAGE = 18,
    ASURA_RESOURCE_STREAMING_BACKGROUND_SOUND = 19,
    ASURA_RESOURCE_TEXTURE = 20,
    ASURA_RESOURCE_TEXTURE_ANIMATION = 21,
    ASURA_RESOURCE_WAYPOINT = 22,
    ASURA_RESOURCE_ATTRACTORS = 23,
    ASURA_RESOURCE_BOTANICAL_MESH = 24,
    ASURA_RESOURCE_TEMPORARY = 25,
    ASURA_MAX_RESOURCE_TYPES = 26
};

// Allocation alignment in bytes.
enum ASURA_ALIGN_ID {
    ASURA_ALIGN_4_BYTE = 4,
    ASURA_ALIGN_32_BIT = 4,
    ASURA_ALIGN_WORD = 4,
    ASURA_ALIGN_32_BYTE = 32
};

//-----------------------------------------------------------------------------
// Purpose: Resource allocator. Aligned blocks plus a stack of the resource types being allocated for.
//-----------------------------------------------------------------------------
class Asura_ResourceAllocator {
public:
    static bool AllocateMemoryBlock(void *&rpvData, const unsigned int uSize, const unsigned int uCount,
                                    const ASURA_ALIGN_ID eAlignment);
    static bool DeallocateMemoryBlock(void *&rpvData);
    // Typed wrappers that pass the pointer through a void * temporary.
    template <class T> static bool AllocateMemoryBlock(T *&rpxData, const unsigned int uSize, const unsigned int uCount,
                                                       const ASURA_ALIGN_ID eAlignment)
    {
        void *pvData = 0;
        bool bResult = AllocateMemoryBlock(pvData, uSize, uCount, eAlignment);
        rpxData = (T *)pvData;
        return bResult;
    }
    template <class T> static bool DeallocateMemoryBlock(T *&rpxData)
    {
        void *pvData = rpxData;
        bool bResult = DeallocateMemoryBlock(pvData);
        rpxData = (T *)pvData;
        return bResult;
    }
    static void PushResource(const ASURA_RESOURCE_TYPE eType);
    static ASURA_RESOURCE_TYPE PopResource();

private:
    static ASURA_RESOURCE_TYPE s_aeResourceStack[16];
    static int s_iResourceStackIndex;
};

// Start / stop marking what the following allocations are for.
inline void Asura_ResourcePushType(const ASURA_RESOURCE_TYPE eType)
{
    Asura_ResourceAllocator::PushResource(eType);
}
inline void Asura_ResourcePopType()
{
    Asura_ResourceAllocator::PopResource();
}

// Allocates uNumEntries elements; with none, clears the pointer.
template <class T>
inline bool Asura_ResourceAllocateArray(T *&rpxData, const unsigned int uNumEntries)
{
    if (uNumEntries == 0)
        rpxData = 0;
    else
        rpxData = new T[uNumEntries];
    return true;
}

#endif
