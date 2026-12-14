// Server half of a Lard Lad hatch. TSG server lift, 100 health, in its own 32-bucket guid-keyed list.
// Activate/deactivate go to its clients (deactivate also deactivates the engine lift). Projectile damage is
// forwarded to the parent entity (Lard Lad). Target point = client object's pos offset by its skin's bounding-box
// centre, when the client half exists (server and client halves share one guid).
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_ServerEntity_LardLadFlap.h"
#include "Simp_ClientEntity_PhysicalObject.h"
#include "Asura_Animation.h"
#include "Asura_Hierarchy.h"
#include "Simp_Msg_Damage.h"
#include "Asura_Network.h"
#include "Asura_Message.h"
#include "Simp_Entity_Classification.h"
#include "Simp_Messages.h"
#include "Asura_Guid.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// The hatch list uses a specialised ctor and dtor.
template <> inline Asura_Hashed_List<Simp_ServerEntity_LardLadFlap>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ServerEntity_LardLadFlap> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ServerEntity_LardLadFlap>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

// Hatch list, 32 buckets.
Asura_Hashed_List<Simp_ServerEntity_LardLadFlap> Simp_ServerEntity_LardLadFlap::s_xList(5);

// Virtual bases get the guid and no bounding-box index; the TSG lift gets 999. Then the classification, the list
// entry and 100 health.
Simp_ServerEntity_LardLadFlap::Simp_ServerEntity_LardLadFlap(unsigned int uGUID)
    : Asura_Entity_Server(uGUID), Asura_ServerEntity_PhysicalObject(-1), Simp_ServerEntity_Lift(999)
{
    Classification = SIMP_ENTITYCLASS_LARDLADFLAP;
    s_xList.AddToList(this);
    SetHealth(100.0f);
}

Simp_ServerEntity_LardLadFlap::~Simp_ServerEntity_LardLadFlap()
{
    s_xList.RemoveFromList(this);
}

// A hatch with no guid (999), told to send its client update, and returned.
Simp_ServerEntity_LardLadFlap *Simp_ServerEntity_LardLadFlap::Create()
{
    Simp_ServerEntity_LardLadFlap *pxFlap = new Simp_ServerEntity_LardLadFlap(999);
    pxFlap->MakeClientUpdateMessage();
    return pxFlap;
}

void Simp_ServerEntity_LardLadFlap::CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr)
{
    Simp_ServerEntity_LardLadFlap *pxFlap = new Simp_ServerEntity_LardLadFlap(uGUID);
    if (pxFlap)
    {
        pxFlap->InitialiseFromChunkBuffer(pcChunkBfr);
    }
}

// Activate and deactivate are forwarded to all clients; deactivate also stops the engine lift. A damage message with
// no payload is refused, and projectile damage goes to the parent entity if there is one. Everything else goes to the
// server lift.
bool Simp_ServerEntity_LardLadFlap::HandleMessage(const Asura_Message *pxMsg)
{
    switch (pxMsg->m_usMsgID)
    {
        case ASURA_MSG_ACTIVATE:
        {
            Asura_Network::Forward(pxMsg, ASURA_GUID_MY_CLIENT_ENTITIES, Guid, false);
            return true;
        }

        case ASURA_MSG_DEACTIVATE:
        {
            Asura_Network::Forward(pxMsg, ASURA_GUID_MY_CLIENT_ENTITIES, Guid, false);
            SetActive(false, true);
            return true;
        }

        case SIMP_MSGID_DAMAGE:
        {
            const Simp_Msg_Damage *pxDamage = (const Simp_Msg_Damage *)pxMsg->m_pData;

            if (!pxDamage)
            {
                return false;
            }

            if (pxDamage->m_eType == SIMP_DT_PROJECTILE)
            {
                unsigned int uParentGuid = m_uParentGuid;
                if (uParentGuid != ASURA_GUID_UNREGISTERED)
                {
                    Asura_Network::Forward(pxMsg, uParentGuid, Guid, false);
                }
            }

            return true;
        }
    }

    return Simp_ServerEntity_Lift::HandleMessage(pxMsg);
}

// Client object's current position, plus the centre of the skin's bounding box when its shape instance has an
// animation with a skin. Without a client object, uses the TSG physical object's point.
void Simp_ServerEntity_LardLadFlap::GetTargetPoint(Asura_Vector_3 &xPoint) const
{
    Simp_ClientEntity_PhysicalObject *pxClientObject = Simp_ClientEntity_PhysicalObject::FindEntity(Guid);
    if (pxClientObject)
    {
        xPoint = *pxClientObject->GetCurrentPosition();
        if (pxClientObject->m_xShapeInstance.m_pxAnimation && pxClientObject->m_xShapeInstance.m_pxAnimation->Skin)
        {
            xPoint += pxClientObject->m_xShapeInstance.m_pxAnimation->Skin->m_xBB.CalculateCentre();
        }
    }
    else
    {
        Simp_ServerEntity_PhysicalObject::GetTargetPoint(xPoint);
    }
}
