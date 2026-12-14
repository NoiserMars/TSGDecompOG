// Client half of a Lard Lad hatch. A lift in its own guid-keyed list (the server Lard Lad searches it);
// activate/deactivate messages switch its targetability.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_ClientEntity_LardLadFlap.h"
#include "Asura_Message.h"
#include "Asura_Entity_Classification.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// The hatch list uses a specialised ctor.
template <> inline Asura_Hashed_List<Simp_ClientEntity_LardLadFlap>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ClientEntity_LardLadFlap> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ClientEntity_LardLadFlap>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

// Hatch list, 32 buckets.
Asura_Hashed_List<Simp_ClientEntity_LardLadFlap> Simp_ClientEntity_LardLadFlap::s_xList(5);

Simp_ClientEntity_LardLadFlap::Simp_ClientEntity_LardLadFlap()
{
    Classification = AsuraEntityClass_PhysicsObject;
    s_xList.AddToList(this);
}

Simp_ClientEntity_LardLadFlap::~Simp_ClientEntity_LardLadFlap()
{
    s_xList.RemoveFromList(this);
}

void Simp_ClientEntity_LardLadFlap::Create(const Asura_Message *pxMsg)
{
    Simp_ClientEntity_LardLadFlap *pxFlap = new Simp_ClientEntity_LardLadFlap;
    pxFlap->HandleMessage(pxMsg);
    pxFlap->InitialiseShapePositionAndOrientation();
}

// Activate makes the hatch targetable, deactivate untargetable. Other messages go to the lift.
bool Simp_ClientEntity_LardLadFlap::HandleMessage(const Asura_Message *pxMsg)
{
    switch (pxMsg->m_usMsgID)
    {
        case ASURA_MSG_ACTIVATE:
        {
            SetTargetable(true);
            return true;
        }

        case ASURA_MSG_DEACTIVATE:
        {
            SetTargetable(false);
            return true;
        }
    }

    return Simp_ClientEntity_Lift::HandleMessage(pxMsg);
}
