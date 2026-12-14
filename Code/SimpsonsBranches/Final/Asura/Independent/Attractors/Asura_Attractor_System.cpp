// Attractor system. The handler owns the level's compiled and entity-relative attractors, their links and the lookup
// tree; plus the message that changes attractor flags.
extern "C" void *malloc(unsigned long size);
extern "C" void free(void *memory);
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Chunk_Attractors.h"
#include "Asura_MemoryManagement_System.h"
#include "Asura_ResourceAllocator.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
Asura_Attractor_Handler *Asura_Attractor_Handler::s_pxHandlerForCallback;
Asura_Attractor_System *Asura_Attractor_System::s_pxInstance;

#include "Asura_Message.h"
// Attractor-flags message payload: flags to change, their new values, count of attractor IDs that follow.
class Asura_Message_AttractorFlags {
public:
    unsigned int m_uFlagsToSet, m_uFlags, m_uNumAttractorIDs;
};
typedef char AttractorMessageSize[sizeof(Asura_Message) == 32 ? 1 : -1];
typedef char AttractorFlagsSize[sizeof(Asura_Message_AttractorFlags) == 12 ? 1 : -1];

// NOTE: the hash list's ctor, dtor and Clear are spelled out here, ahead of their users, so they expand inline where
// the original expands them.
template <> inline Asura_Hashed_List<Asura_Attractor_Compiled>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Asura_Attractor_Compiled> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Asura_Attractor_Compiled>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}
template <> inline void Asura_Hashed_List<Asura_Attractor_Compiled>::Clear()
{
    if (m_ppxHeadOfList) {
        for (unsigned int i = 0; i < m_uHashSize; ++i) {
            Asura_Hashed_Node<Asura_Attractor_Compiled> *node = m_ppxHeadOfList[i];
            while (node) {
                Asura_Hashed_Node<Asura_Attractor_Compiled> *next = node->m_pxNext;
                delete node;
                node = next;
            }
            m_ppxHeadOfList[i] = 0;
        }
    }
}

inline Asura_Attractor_Handler::Asura_Attractor_Handler()
    : m_xAttractorList(5)   // 32 buckets
{
    m_iNumCompiledAttractors = 0;
    m_pxCompiledAttractors = 0;
    m_iNumRelativeAttractors = 0;
    m_pxRelativeAttractors = 0;
    m_uNumLinks = 0;
    m_puLinks = 0;
}
inline void Asura_Attractor_Handler::Reset()
{
    if (m_iNumCompiledAttractors || m_iNumRelativeAttractors) {
        Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_ATTRACTORS);
        if (m_pxCompiledAttractors) {
            delete[] m_pxCompiledAttractors;
            m_pxCompiledAttractors = 0;
        }
        m_iNumCompiledAttractors = 0;
        if (m_pxRelativeAttractors) {
            delete[] m_pxRelativeAttractors;
            m_pxRelativeAttractors = 0;
        }
        m_iNumRelativeAttractors = 0;
        if (m_puLinks) {
            delete[] m_puLinks;
            m_puLinks = 0;
        }
        m_uNumLinks = 0;
        Asura_ResourceAllocator::PopResource();
        m_xAttractorList.Clear();
        Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_MODULE);
        if (m_xAttractorTree.m_pxNodes) {
            free(m_xAttractorTree.m_pxNodes);
            m_xAttractorTree.m_pxNodes = 0;
        }
        m_xAttractorTree.m_pxNodes = 0;
        Asura_ResourceAllocator::PopResource();
    }
}
inline Asura_Attractor_Handler::~Asura_Attractor_Handler()
{
    // NOTE: the dtor spells out Reset's work (list clear expanded in place) instead of calling Reset.
    if (m_iNumCompiledAttractors || m_iNumRelativeAttractors) {
        Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_ATTRACTORS);
        if (m_pxCompiledAttractors) {
            delete[] m_pxCompiledAttractors;
            m_pxCompiledAttractors = 0;
        }
        m_iNumCompiledAttractors = 0;
        if (m_pxRelativeAttractors) {
            delete[] m_pxRelativeAttractors;
            m_pxRelativeAttractors = 0;
        }
        m_iNumRelativeAttractors = 0;
        if (m_puLinks) {
            delete[] m_puLinks;
            m_puLinks = 0;
        }
        m_uNumLinks = 0;
        Asura_ResourceAllocator::PopResource();
        {
            Asura_Hashed_Node<Asura_Attractor_Compiled> *next;
            if (m_xAttractorList.m_ppxHeadOfList) {
                for (unsigned int i = 0; i < m_xAttractorList.m_uHashSize; ++i) {
                    Asura_Hashed_Node<Asura_Attractor_Compiled> *node =
                        m_xAttractorList.m_ppxHeadOfList[i];
                    while (node) {
                        next = node->m_pxNext;
                        delete node;
                        node = next;
                    }
                    m_xAttractorList.m_ppxHeadOfList[i] = 0;
                }
            }
        }
        Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_MODULE);
        if (m_xAttractorTree.m_pxNodes) {
            free(m_xAttractorTree.m_pxNodes);
            m_xAttractorTree.m_pxNodes = 0;
        }
        m_xAttractorTree.m_pxNodes = 0;
        Asura_ResourceAllocator::PopResource();
    }
}

// Calls back for every enabled attractor whose bounds may touch the box. Compiled ones via the tree, entity-relative
// ones after moving them with their parents.
void Asura_Attractor_Handler::CollectAttractors(const Asura_Bounding_Box &xBB,
    void (*callback)(void *, const Asura_Attractor_Compiled *), void *data)
{
    if (m_iNumCompiledAttractors || m_iNumRelativeAttractors) {
        m_pfnCallback = callback;
        m_pCallbackData = data;
        s_pxHandlerForCallback = this;
        m_xAttractorTree.TestTreeWithBB(xBB, CollectAttractorsBBCallback, 0);
        s_pxHandlerForCallback = 0;
        Asura_Attractor_EntityRelative *pxAttractor = m_pxRelativeAttractors;
        for (int i = 0; i < m_iNumRelativeAttractors; ++i, ++pxAttractor) {
            if ((pxAttractor->m_uFlags & 1) && pxAttractor->UpdatePosition()
                && pxAttractor->CouldIntersect(xBB))
                m_pfnCallback(m_pCallbackData, pxAttractor);
        }
    }
}

// Tree callback; passes an enabled compiled attractor on to the handler's callback.
void Asura_Attractor_Handler::CollectAttractorsBBCallback(unsigned int index)
{
    Asura_Attractor_Compiled *pxAttractor =
        &s_pxHandlerForCallback->m_pxCompiledAttractors[index];
    if (pxAttractor->m_uFlags & 1)
        s_pxHandlerForCallback->m_pfnCallback(s_pxHandlerForCallback->m_pCallbackData,
            pxAttractor);
}

Asura_Attractor_System *Asura_Attractor_System::Initialise()
{
    s_pxInstance = new Asura_Attractor_System;
    return s_pxInstance;
}
void Asura_Attractor_System::Shutdown()
{
    delete s_pxInstance;
    s_pxInstance = 0;
}
void Asura_Attractor_System::Reset()
{
    s_pxInstance->m_xHandler.Reset();
}
void Asura_Attractor_System::CollectAttractors(const Asura_Bounding_Box &xBB,
    void (*callback)(void *, const Asura_Attractor_Compiled *), void *data)
{
    m_xHandler.CollectAttractors(xBB, callback, data);
}

// Looks up a compiled attractor by ID, skipping deleted entries; 999 is no attractor.
inline Asura_Attractor_Compiled *FindCompiledAttractor(
    const Asura_Hashed_List<Asura_Attractor_Compiled> &list, unsigned int id)
{
    if (id == 999) return 0;
    Asura_Hashed_Node<Asura_Attractor_Compiled> *node =
        list.m_ppxHeadOfList[id & (list.m_uHashSize - 1)];
    while (node) {
        Asura_Attractor_Compiled *attractor = node->m_pxObject;
        if (id == attractor->m_uID) {
            if (!node->m_bDeleted) return node->m_pxObject;
        }
        node = node->m_pxNext;
    }
    return 0;
}
// Applies an attractor-flags message: for each listed attractor, the flags in m_uFlagsToSet take their values from
// m_uFlags.
void Asura_Attractor_System::HandleMessage(const Asura_Message *message)
{
    if ((int)message->m_usMsgID != ASURA_MSG_ATTRACTOR_FLAGS) return;
    Asura_Message_AttractorFlags *pxData =
        (Asura_Message_AttractorFlags *)message->m_pData;
    unsigned int *puAttractorID = (unsigned int *)(pxData + 1);
    if (!this) return;
    unsigned int i = 0;
    if (pxData->m_uNumAttractorIDs) {
        for (; i < pxData->m_uNumAttractorIDs; ++i, ++puAttractorID) {
            Asura_Attractor_Compiled *attractor = FindCompiledAttractor(
                m_xHandler.m_xAttractorList, *puAttractorID);
            if (attractor) {
                unsigned int uFlags = attractor->m_uFlags;
                uFlags &= ~pxData->m_uFlagsToSet;
                uFlags |= pxData->m_uFlags & pxData->m_uFlagsToSet;
                attractor->m_uFlags = uFlags;
            }
        }
    }
}
