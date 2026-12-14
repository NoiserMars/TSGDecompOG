// Physics contact clusters, from a file-static resizing pool of 16-element nodes. New cluster: no successor, no
// contacts, the -1e30 plane-penetration sentinel.
#include "Asura_MemoryManagement_System.h"
#include "Asura_mempool.h"
#include "Asura_Physics_ContactCluster.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

static Asura_ResizingMempool g_xContactClusterPool(16, sizeof(Asura_Physics_ContactCluster));

Asura_Physics_ContactCluster *Asura_Physics_ContactCluster::Create()
{
    Asura_Physics_ContactCluster *pxCluster = (Asura_Physics_ContactCluster *)g_xContactClusterPool.Allocate();

    if (pxCluster) {
        pxCluster->m_uNumberOfContacts = 0;
        pxCluster->m_pxNextCluster = 0;
        pxCluster->m_fPlanePenetrationConstant = -1.0e30f;
    }

    return pxCluster;
}

void Asura_Physics_ContactCluster::Destroy(Asura_Physics_ContactCluster *pxCluster)
{
    g_xContactClusterPool.Deallocate(pxCluster);
}
