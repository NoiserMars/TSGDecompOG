// Client TSG lift: client physical object over the engine lift, in its own 32-bucket hashed list. Server update
// carries the physical object's state and the shape alpha. A visible lift always counts as moving.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_ClientEntity_Lift.h"
#include "Asura_Message.h"
#include "Asura_Entity_Classification.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

template <> inline Asura_Hashed_List<Simp_ClientEntity_Lift>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ClientEntity_Lift> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ClientEntity_Lift>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

// Every client lift, in 32 buckets.
Asura_Hashed_List<Simp_ClientEntity_Lift> Simp_ClientEntity_Lift::s_xList(5);

// Classifies the entity as a lift and adds it to the list.
Simp_ClientEntity_Lift::Simp_ClientEntity_Lift()
{
    Classification = AsuraEntityClass_Lift;

    s_xList.AddToList(this);
}

// Removes the lift from the list.
Simp_ClientEntity_Lift::~Simp_ClientEntity_Lift()
{
    s_xList.RemoveFromList(this);
}

// Creates a lift from its creation message and places its shape. A visible lift always moves.
void Simp_ClientEntity_Lift::Create(const Asura_Message *pxMsg)
{
    Simp_ClientEntity_Lift *pxLift = new Simp_ClientEntity_Lift;

    pxLift->HandleMessage(pxMsg);
    pxLift->InitialiseShapePositionAndOrientation();
    pxLift->m_bEntityAlwaysMoves = !pxLift->m_ucInvisibleFlags;
}

// Handles the server update itself (physical object state, then shape alpha). Any other message goes to the engine
// lift, then to the TSG physical object.
bool Simp_ClientEntity_Lift::HandleMessage(const Asura_Message *pxMsg)
{
    if ((int)pxMsg->m_usMsgID == ASURA_MSG_CLIENTUPDATE) {
        float fTime = pxMsg->SentTime;
        const Simp_MsgData_Lift_ClientUpdate *pxData = (const Simp_MsgData_Lift_ClientUpdate *)pxMsg->m_pData;
        ProcessClientUpdate(pxData, fTime, true);
        pxData->Extract_PhysicalObject(this, fTime);
        m_xShapeInstance.m_fAlpha = pxData->m_fAlpha;
        return true;
    }

    return Asura_ClientEntity_Lift::HandleMessage(pxMsg) || Simp_ClientEntity_PhysicalObject::HandleMessage(pxMsg);
}

// Refreshes the always-moves flag when visibility changes. A visible lift always moves.
void Simp_ClientEntity_Lift::OnVisibilityChanged()
{
    Asura_ClientEntity_PhysicalObject::OnVisibilityChanged();
    m_bEntityAlwaysMoves = !m_ucInvisibleFlags;
}
