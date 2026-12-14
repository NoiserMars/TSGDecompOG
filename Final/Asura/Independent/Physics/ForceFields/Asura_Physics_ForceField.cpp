// Physics force fields: sequential guids, one list. UpdateAll updates the active ones and deletes those marked
// destroyed; ResetAll deletes them all and restarts the guids.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Physics_ForceField.h"
#include "Asura_HashedList.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

template <> inline Asura_Hashed_List<Asura_Physics_ForceField>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Asura_Physics_ForceField> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Asura_Physics_ForceField>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

static unsigned int g_uNextGuid;
static Asura_Hashed_List<Asura_Physics_ForceField> g_xForceFieldList;

Asura_Physics_ForceField::Asura_Physics_ForceField()
{
    m_uGuid = g_uNextGuid++;
    g_xForceFieldList.AddToList(this);
    m_bIsActive = true;
    m_bIsDestroyed = false;
}

Asura_Physics_ForceField::~Asura_Physics_ForceField()
{
    g_xForceFieldList.RemoveFromList(this);
}

void Asura_Physics_ForceField::UpdateAll()
{
    for (Asura_Hashed_List_UncountedIt<Asura_Physics_ForceField> it(&g_xForceFieldList); !it.Done();) {
        Asura_Physics_ForceField *pxField = it.GetCurrent();
        if (pxField->m_bIsActive)
            pxField->Update();
        it.Next();
        if (pxField->m_bIsDestroyed)
            delete pxField;
    }
}

void Asura_Physics_ForceField::ResetAll()
{
    for (Asura_Hashed_List_UncountedIt<Asura_Physics_ForceField> it(&g_xForceFieldList); !it.Done();) {
        Asura_Physics_ForceField *pxField = it.GetCurrent();
        it.Next();
        delete pxField;
    }
    g_uNextGuid = 0;
}
