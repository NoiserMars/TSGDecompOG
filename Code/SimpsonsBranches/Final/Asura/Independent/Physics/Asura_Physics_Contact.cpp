// Physics contacts, from a heap-allocated resizing pool of 8-element nodes (as Asura_Physics_ContactCluster's
// clusters). A new contact is unbroken and unlinked.
#include "Asura_MemoryManagement_System.h"
#include "Asura_mempool.h"
#include "Asura_Physics_Contact.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_ResizingMempool *Asura_Physics_Contact::s_pxContactPool;

void Asura_Physics_Contact::Initialise()
{
    s_pxContactPool = new Asura_ResizingMempool(8, sizeof(Asura_Physics_Contact));
}

void Asura_Physics_Contact::Reset()
{
    s_pxContactPool->Reset();
}

void Asura_Physics_Contact::Shutdown()
{
    delete s_pxContactPool;
    s_pxContactPool = 0;
}

Asura_Physics_Contact *Asura_Physics_Contact::Create()
{
    if (!s_pxContactPool)
        return 0;

    Asura_Physics_Contact *pxContact = (Asura_Physics_Contact *)s_pxContactPool->Allocate();

    if (!pxContact)
        return 0;

    pxContact->m_bBroken = false;
    pxContact->m_pxNext = 0;
    pxContact->m_pxPrev = 0;

    return pxContact;
}

void Asura_Physics_Contact::Destroy(Asura_Physics_Contact *pxContact)
{
    if (!s_pxContactPool)
        return;

    if (!pxContact)
        return;

    s_pxContactPool->Deallocate(pxContact);
}
