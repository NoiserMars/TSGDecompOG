// Fragment chunk. Fragment type named by hash (refused if it already exists); header flag bit 0 marks it animated;
// each fragment record is shape hash, position, flags and quantity.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Chunk_Fragment.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_ResourceAllocator.h"
#include "Asura_Fragment_System.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Allocates the type's fragments (none for count 0).
static inline void AllocateFragments(Asura_FragmentType *pxFragmentType, int iNumberOfFragments)
{
    if (!iNumberOfFragments)
        pxFragmentType->m_pxFragments = 0;
    else
        pxFragmentType->m_pxFragments = new Asura_Fragment[iNumberOfFragments];
}

bool Asura_Chunk_Fragment::Process(Asura_Chunk_Stream &xStream) const
{
    Asura_FragmentType *pxFragmentType = 0;
    unsigned int uHash;
    xStream >> uHash;
    if (!Asura_Fragment_System::NewFragmentType(uHash, pxFragmentType))
        return false;
    if (Flags & 1)
        pxFragmentType->m_bAnimatedFragment = true;
    xStream >> pxFragmentType->m_iNumberOfFragments;
    if (pxFragmentType->m_iNumberOfFragments) {
        Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_FRAGMENT);
        AllocateFragments(pxFragmentType, pxFragmentType->m_iNumberOfFragments);
        for (int i = 0; i < pxFragmentType->m_iNumberOfFragments; i++) {
            Asura_Fragment *pxFragment = &pxFragmentType->m_pxFragments[i];
            xStream >> pxFragment->m_uShapeHash;
            xStream >> pxFragment->m_xPosition;
            xStream >> pxFragment->m_uFlags;
            xStream >> pxFragment->m_iQuantity;
        }
        Asura_ResourceAllocator::PopResource();
    }
    return true;
}

bool Asura_Chunk_Fragment::Process(int fileHandle) const
{
    Asura_Chunk_File_Stream xStream(fileHandle);
    return Process(xStream);
}
