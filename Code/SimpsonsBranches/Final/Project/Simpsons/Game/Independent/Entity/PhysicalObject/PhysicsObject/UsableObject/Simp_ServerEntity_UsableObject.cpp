// Server half of a usable object (TSG physics object actors can use). Active/inactive; activate/deactivate call
// OnActivation / OnDeactivation on a state change. Trigger/untrigger only reach an active object. Use -> trigger
// -> event 2 + deactivate. Inactive: stops updating unless flagged to update while inactive; physical object gets
// flag 0x40.
// Chunk record (version 5): TSG physics object record, flags, priority, type (no type in version 3). Client update
// = physics object update + auto-use flag.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"   // the inline operator new / delete (malloc / free)
#include "Simp_ServerEntity_UsableObject.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Network.h"
#include "Asura_Message.h"
#include "Simp_Entity_Classification.h"
#include "Asura_Guid.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// The list's constructor and destructor, as for the server lift.
template <> inline Asura_Hashed_List<Simp_ServerEntity_UsableObject>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ServerEntity_UsableObject> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ServerEntity_UsableObject>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

// Every server usable object, in 32 buckets.
Asura_Hashed_List<Simp_ServerEntity_UsableObject> Simp_ServerEntity_UsableObject::s_xList(5);

// The object triggers itself.
void Simp_ServerEntity_UsableObject::Use(Simp_ServerEntity_Actor *pxUser)
{
    Asura_Message *pxMessage = Asura_Network::CreateMessage(ASURA_MSG_TRIGGER, 0, 0, 0);
    if (pxMessage)
    {
        Send(pxMessage, GetGuid());
    }
}

// Runs the use-area test and ignores the result. A plain usable object can never be used.
bool Simp_ServerEntity_UsableObject::CanUse(const Simp_ServerEntity_Actor *pxUser, unsigned int *puSimpsonNeeded) const
{
    IsInUseArea(pxUser);

    return false;
}

bool Simp_ServerEntity_UsableObject::IsInUseArea(const Simp_ServerEntity_Actor *pxUser) const
{
    return false;
}

// Most-derived ctor builds the virtual bases (server entity w/ the Guid, physical object w/o bounding-box index,
// physics object w/ a dynamics block), then the TSG physics object with the invalid Guid (999). Defaults: no
// flags, priority 1, type 0. Sets classification, joins the list.
Simp_ServerEntity_UsableObject::Simp_ServerEntity_UsableObject(unsigned int uGuid)
    : Asura_Entity_Server(uGuid), Asura_ServerEntity_PhysicalObject(-1), Asura_ServerEntity_PhysicsObject(true),
      Simp_ServerEntity_PhysicsObject(999, true), m_uUsableFlags(0), m_uPriority(1), m_iUsableObjectType(0)
{
    Classification = SIMP_ENTITYCLASS_USABLEOBJECT;

    s_xList.AddToList(this);
}

// Removes the object from the list.
Simp_ServerEntity_UsableObject::~Simp_ServerEntity_UsableObject()
{
    s_xList.RemoveFromList(this);
}

// Activate/deactivate: OnActivation / OnDeactivation only on a state change, then set the flag. Trigger/untrigger
// only on an active object. Handled messages return true; null message and other IDs go to the TSG physics object.
bool Simp_ServerEntity_UsableObject::HandleMessage(const Asura_Message *pxMessage)
{
    if (pxMessage)
    {
        switch (pxMessage->m_usMsgID)
        {
            case ASURA_MSG_ACTIVATE:
            {
                if (!m_bActive)
                {
                    OnActivation();
                    m_bActive = true;
                }

                return true;
            }

            case ASURA_MSG_DEACTIVATE:
            {
                if (m_bActive)
                {
                    OnDeactivation();
                    m_bActive = false;
                }

                return true;
            }

            case ASURA_MSG_TRIGGER:
            {
                if (m_bActive)
                {
                    OnTrigger();
                }

                return true;
            }

            case ASURA_MSG_UNTRIGGER:
            {
                if (m_bActive)
                {
                    OnUnTrigger();
                }

                return true;
            }
        }
    }

    return Simp_ServerEntity_PhysicsObject::HandleMessage(pxMessage);
}

// Starts updating again unless it already updates while inactive. Clears the physical object's flag 0x40.
void Simp_ServerEntity_UsableObject::OnActivation()
{
    if (!m_bUpdateWhileInactive)
    {
        SetNeverUpdates(false);
    }

    SetPhysicalObjectFlags(GetPhysicalObjectFlags() & ~0x40);
}

// The reverse of OnActivation.
void Simp_ServerEntity_UsableObject::OnDeactivation()
{
    if (!m_bUpdateWhileInactive)
    {
        SetNeverUpdates(true);
    }

    SetPhysicalObjectFlags(GetPhysicalObjectFlags() | 0x40);
}

// Fires event 2, then the object deactivates itself.
void Simp_ServerEntity_UsableObject::OnTrigger()
{
    SendMessagesForEvent(2);

    Asura_Message *pxMessage = Asura_Network::CreateMessage(ASURA_MSG_DEACTIVATE, 0, 0, 0);
    if (pxMessage)
    {
        Send(pxMessage, GetGuid());
    }
}

void Simp_ServerEntity_UsableObject::OnUnTrigger()
{
}

// Saves chunk version (5), the TSG physics object's record, then flags, priority and type.
void Simp_ServerEntity_UsableObject::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 5u;

    Simp_ServerEntity_PhysicsObject::WriteToChunkStream(xStream);

    xStream << m_uUsableFlags;
    xStream << m_uPriority;
    xStream << m_iUsableObjectType;
}

// Reads the chunk version and the TSG physics object's record. Version 5 has flags, priority and type; version 3
// flags and priority. An inactive object that doesn't update while inactive stops updating.
void Simp_ServerEntity_UsableObject::InitialiseFromChunkBuffer(const char *&pcChunkBfr)
{
    unsigned int uVersion;
    uVersion = *(const unsigned int *)pcChunkBfr; pcChunkBfr += sizeof(unsigned int);

    Simp_ServerEntity_PhysicsObject::InitialiseFromChunkBuffer(pcChunkBfr);

    if (uVersion >= 5)
    {
        m_uUsableFlags = *(const unsigned int *)pcChunkBfr; pcChunkBfr += sizeof(unsigned int);
        m_uPriority = *(const unsigned int *)pcChunkBfr; pcChunkBfr += sizeof(unsigned int);
        m_iUsableObjectType = *(const int *)pcChunkBfr; pcChunkBfr += sizeof(int);
    }
    else if (uVersion >= 3)
    {
        m_uUsableFlags = *(const unsigned int *)pcChunkBfr; pcChunkBfr += sizeof(unsigned int);
        m_uPriority = *(const unsigned int *)pcChunkBfr; pcChunkBfr += sizeof(unsigned int);
    }

    if (!m_bActive && !m_bUpdateWhileInactive)
    {
        SetNeverUpdates(true);
    }
}

// Sends the client update (physics object update + auto-use flag) to the clients.
void Simp_ServerEntity_UsableObject::MakeClientUpdateMessage()
{
    Asura_Message *pxMsg = Asura_Network::CreateMessage(ASURA_MSG_CLIENTUPDATE, sizeof(Simp_MsgData_UsableObject_ClientUpdate),
                                                        GetClassification(), 0);
    if (!pxMsg)
        return;

    // NOTE: the payload is cast at the call rather than kept in a local, as the build needs.
    ((Simp_MsgData_UsableObject_ClientUpdate *)pxMsg->m_pData)->FillUsable(this);

    Send(pxMsg, ASURA_GUID_MY_CLIENT_ENTITIES);
}

// Creates an object for the GUID and fills it from the level chunk. The simulation ignores its physics object, and
// the physical object's flag 0x40 follows the active flag.
void Simp_ServerEntity_UsableObject::CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr)
{
    Simp_ServerEntity_UsableObject *pxUsable = new Simp_ServerEntity_UsableObject(uGUID);
    if (pxUsable)
    {
        pxUsable->InitialiseFromChunkBuffer(pcChunkBfr);
        pxUsable->GetPhysicsObject()->SetIgnore(true);
        if (pxUsable->m_bActive)
        {
            pxUsable->SetPhysicalObjectFlags(pxUsable->GetPhysicalObjectFlags() & ~0x40);
        }
        else
        {
            pxUsable->SetPhysicalObjectFlags(pxUsable->GetPhysicalObjectFlags() | 0x40);
        }
    }
}

// Sets the active flag, then whether the object stops updating.
void Simp_ServerEntity_UsableObject::SetActive(bool bActive)
{
    m_bActive = bActive;
    SetNeverUpdates(!m_bActive && !m_bUpdateWhileInactive);
}

// Fills the client update: physics object update, then the auto-use flag.
void Simp_MsgData_UsableObject_ClientUpdate::FillUsable(const Simp_ServerEntity_UsableObject *pxUsableObj)
{
    FillPhysics(pxUsableObj);
    m_bAutoUse = pxUsableObj->GetAutoUse();
}

// As SetActive, for the update-while-inactive flag.
void Simp_ServerEntity_UsableObject::SetUpdateWhileInactive(bool bUpdateWhileInactive)
{
    m_bUpdateWhileInactive = bUpdateWhileInactive;
    SetNeverUpdates(!m_bActive && !m_bUpdateWhileInactive);
}
