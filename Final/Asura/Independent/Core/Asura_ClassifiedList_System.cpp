// Classified list system. Classified lists take their 12-byte nodes from two resizing pools (256 classified nodes and
// 64 classification nodes per page). Initialise drops each pool's unused first page.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ClassifiedList_System.h"
#include "Asura_mempool.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_ResizingMempool *Asura_ClassifiedList_System::s_pxClassificationNodePool;
Asura_ResizingMempool *Asura_ClassifiedList_System::s_pxClassifiedNodePool;

void Asura_ClassifiedList_System::Initialise()
{
    s_pxClassifiedNodePool = new Asura_ResizingMempool(256, 12);
    s_pxClassificationNodePool = new Asura_ResizingMempool(64, 12);
    s_pxClassifiedNodePool->Reset();
    s_pxClassificationNodePool->Reset();
}

void Asura_ClassifiedList_System::Shutdown()
{
    if (s_pxClassifiedNodePool)
    {
        delete s_pxClassifiedNodePool;
        s_pxClassifiedNodePool = 0;
    }

    if (s_pxClassificationNodePool)
    {
        delete s_pxClassificationNodePool;
        s_pxClassificationNodePool = 0;
    }
}

void *Asura_ClassifiedList_System::AllocateClassificationNode()
{
    return s_pxClassificationNodePool->Allocate();
}

void Asura_ClassifiedList_System::FreeClassificationNode(void *pNode)
{
    s_pxClassificationNodePool->Deallocate(pNode);
}

void *Asura_ClassifiedList_System::AllocateClassifiedNode()
{
    return s_pxClassifiedNodePool->Allocate();
}

void Asura_ClassifiedList_System::FreeClassifiedNode(void *pNode)
{
    s_pxClassifiedNodePool->Deallocate(pNode);
}
