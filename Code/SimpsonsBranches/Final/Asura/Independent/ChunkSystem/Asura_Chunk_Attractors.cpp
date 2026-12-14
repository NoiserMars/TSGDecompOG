// Attractor chunks. The level's attractor chunk (links, compiled and entity-relative attractors, their tree) and the
// in-game chunk that saves / restores each attractor's flags.
extern "C" void *malloc(unsigned long size);
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Chunk_Attractors.h"
#include "Asura_Chunk_Loaders.h"
#include "Asura_MemoryManagement_System.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Asura_ResourceAllocator.h"

// Allocates an array, or sets it to 0 for a count of 0.
template <class T> inline void AllocateAttractorArray(T *&array, const unsigned int &count)
{
    if (!count) array = 0;
    else array = new T[count];
}

template <class T> inline void AllocateAttractorArray(T *&array, int count)
{
    if (!count) array = 0;
    else array = new T[count];
}

// Loads the level's attractors (version 3 and later). Shared link table, compiled attractors, entity-relative ones
// (version 4), their normals (version 5) and flags (version 6), then the tree.
bool Asura_Chunk_Attractors::Process(int xFileHandle) const
{
    if (Version < 3) return false;
    Asura_Chunk_File_Stream xStream(xFileHandle);
    Asura_Attractor_Handler *pxAttractorHandler = &Asura_Attractor_System::s_pxInstance->m_xHandler;
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_ATTRACTORS);
    xStream >> pxAttractorHandler->m_uNumLinks;
    if (pxAttractorHandler->m_uNumLinks) {
        AllocateAttractorArray(pxAttractorHandler->m_puLinks, pxAttractorHandler->m_uNumLinks);
        unsigned int count = pxAttractorHandler->m_uNumLinks;
        unsigned int i = 0;
        unsigned int *link = pxAttractorHandler->m_puLinks;
        for (; i < count; ++i) { xStream >> *link; ++link; }
    }
    xStream >> pxAttractorHandler->m_iNumCompiledAttractors;
    AllocateAttractorArray(pxAttractorHandler->m_pxCompiledAttractors, pxAttractorHandler->m_iNumCompiledAttractors);
    for (int i = 0; i < pxAttractorHandler->m_iNumCompiledAttractors; ++i) {
        unsigned int type;
        xStream >> type;
        float radius;
        xStream >> radius;
        Asura_Vector_3 pos0, pos1;
        xStream >> pos0;
        xStream >> pos1;
        Asura_Attractor_Compiled *attractor = &pxAttractorHandler->m_pxCompiledAttractors[i];
        attractor->m_xType = type;
        attractor->m_fRadius = radius;
        attractor->m_axNodes[0].SetPosition(pos0);
        attractor->m_axNodes[1].SetPosition(pos1);
        attractor->m_uNumLinks = 0;
        attractor->m_puLinks = 0;
        xStream >> attractor->m_uID;
        pxAttractorHandler->m_xAttractorList.AddToList(attractor);
        xStream >> attractor->m_uNumLinks;
        if (attractor->m_uNumLinks) {
            unsigned int first;
            xStream >> first;
            attractor->m_puLinks = &pxAttractorHandler->m_puLinks[first];
        }
        if (Version >= 5) xStream >> attractor->m_xNormal;
        if (Version >= 6) xStream >> attractor->m_uFlags;
    }
    if (Version >= 4) {
        xStream >> pxAttractorHandler->m_iNumRelativeAttractors;
        pxAttractorHandler->AllocateRelativeAttractors();
        for (int i = 0; i < pxAttractorHandler->m_iNumRelativeAttractors; ++i) {
            unsigned int type;
            xStream >> type;
            float radius;
            xStream >> radius;
            Asura_Vector_3 pos0, pos1;
            xStream >> pos0;
            xStream >> pos1;
            Asura_Attractor_EntityRelative *attractor = &pxAttractorHandler->m_pxRelativeAttractors[i];
            attractor->m_xType = type;
            attractor->m_fRadius = radius;
            attractor->m_axNodes[0].SetPosition(pos0);
            attractor->m_axNodes[1].SetPosition(pos1);
            attractor->m_uNumLinks = 0;
            attractor->m_puLinks = 0;
            xStream >> attractor->m_uID;
            pxAttractorHandler->m_xAttractorList.AddToList(attractor);
            xStream >> attractor->m_uNumLinks;
            if (attractor->m_uNumLinks) {
                unsigned int first;
                xStream >> first;
                attractor->m_puLinks = &pxAttractorHandler->m_puLinks[first];
            }
            xStream >> attractor->m_uParentGuid;
            xStream >> attractor->m_axRelativePosition[0];
            xStream >> attractor->m_axRelativePosition[1];
            if (Version >= 5) xStream >> attractor->m_xNormal;
            if (Version >= 6) xStream >> attractor->m_uFlags;
        }
    }
    pxAttractorHandler->m_xAttractorTree.ReadTreeAndNodesFromChunkStream(xStream);
    Asura_ResourceAllocator::PopResource();
    return true;
}

// Restores every attractor's flags from a saved game; fails if the counts don't match the level.
bool Asura_Chunk_Attractors_InGame::Process(Asura_Chunk_Stream &stream) const
{
    Asura_Attractor_Handler *handler = &Asura_Attractor_System::s_pxInstance->m_xHandler;
    if (Version > 0) return false;
    {
        int count;
        stream >> count;
        if (count != handler->m_iNumCompiledAttractors) return false;
        Asura_Attractor_Compiled *attractor = handler->m_pxCompiledAttractors;
        for (int i = 0; i < handler->m_iNumCompiledAttractors; ++i, ++attractor) {
            unsigned int flags;
            stream >> flags;
            attractor->m_uFlags = flags;
        }
    }
    {
        int count;
        stream >> count;
        if (count != handler->m_iNumRelativeAttractors) return false;
        Asura_Attractor_EntityRelative *attractor = handler->m_pxRelativeAttractors;
        for (int i = 0; i < handler->m_iNumRelativeAttractors; ++i, ++attractor) {
            unsigned int flags;
            stream >> flags;
            attractor->m_uFlags = flags;
        }
    }
    return true;
}

bool Asura_Chunk_Attractors_InGame::Process(const char *buffer) const
{
    Asura_Chunk_ChunkBuffer_Stream stream(buffer);
    return Process(stream);
}

// Writes every attractor's flags for a saved game.
void Asura_Chunk_Attractors_InGame::Create(Asura_Chunk_Stream &xStream)
{
    Asura_Attractor_Handler *handler = &Asura_Attractor_System::s_pxInstance->m_xHandler;
    xStream.WriteChunk_Start(ASURA_CHUNK_ATTRACTORS_INGAME, 0, 0);
    xStream << handler->m_iNumCompiledAttractors;
    {
        Asura_Attractor_Compiled *attractor = handler->m_pxCompiledAttractors;
        for (int i = 0; i < handler->m_iNumCompiledAttractors; ++i, ++attractor)
            xStream << attractor->m_uFlags;
    }
    xStream << handler->m_iNumRelativeAttractors;
    {
        Asura_Attractor_EntityRelative *attractor = handler->m_pxRelativeAttractors;
        for (int i = 0; i < handler->m_iNumRelativeAttractors; ++i, ++attractor)
            xStream << attractor->m_uFlags;
    }
    xStream.WriteChunk_End();
}

void Asura_Chunk_Attractors_InGame::Create(Asura_ProtoSaveBlock *saveBlock)
{
    Asura_Chunk_SaveBlock_Stream stream(saveBlock);
    Create(stream);
}
