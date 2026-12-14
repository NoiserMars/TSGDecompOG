// Server-side bunny actor (Chocolate Bunny / White Chocolate Rabbit). Owns a flying "bunny head" pickup, kept by
// guid and looked up in the pickup list each time.
// Knocked out by a server actor: dazed, animation-driven movement off, ignored by physics; head pickup teleported
// to it (spawn and end points too) and activated; clients told to shatter it. While dazed, Update keeps the head
// pickup on the bunny and stops the bunny. Pickup gone or inactive -> bunny deactivates itself and fires event
// 10012 (same as when anything other than an actor kills it).
// Head-restored message: pickup deactivated, bunny back in the physics, event 10135.
// Respawn re-enables animated movement and creates a new head pickup if the old one is gone.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_ServerActor_Bunny.h"
#include "Simp_ServerEntity_PickupObject.h"
#include "Simp_Msg_Damage.h"
#include "Axon_Project_Brain.h"
#include "Asura_Network.h"
#include "Asura_Message.h"
#include "Simp_Entity_Classification.h"
#include "Simp_Messages.h"
#include "Asura_Guid.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Server actor / physical object header inlines that the original keeps in this file, defined here before any use.
// NOTE: they belong in Simp_ServerEntity_Actor.h and Simp_ServerEntity_PhysicalObject.h, but defining them there would
// give those headers' other users extra copies.
inline void Simp_ServerEntity_Actor::SetIsMobable(bool bIsMobable)
{
    m_bIsMobable = bIsMobable;
}
inline void Simp_ServerEntity_Actor::SetIsTransitionalMobMember(bool bIsTransitionalMobMember)
{
    m_bIsTransitionalMobMember = bIsTransitionalMobMember;
}
inline void Simp_ServerEntity_Actor::SetIsInMob(bool bIsInMob)
{
    m_bIsInMob = bIsInMob;
}
inline void Simp_ServerEntity_Actor::UsePower(float fPower)
{
}
inline bool Simp_ServerEntity_Actor::IsBerserk() const
{
    return false;
}
inline void Simp_ServerEntity_Actor::SetIsTargetable(bool bIsTargetable)
{
    m_bIsTargetable = bIsTargetable;
}
inline bool Simp_ServerEntity_Actor::CanRevive() const
{
    return true;
}
// Copy of the physical object's position.
inline Asura_Vector_3 Simp_ServerEntity_PhysicalObject::GetVTPosition() const
{
    return *GetPosition();
}

// The bunny list uses a specialised ctor and dtor (4 buckets).
template <> inline Asura_Hashed_List<Simp_ServerActor_Bunny>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ServerActor_Bunny> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ServerActor_Bunny>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

Asura_Hashed_List<Simp_ServerActor_Bunny> Simp_ServerActor_Bunny::s_xList;

// Virtual bases get the guid and bounding-box index -1, the NPC base gets the invalid guid (999), no head pickup yet.
// Then the classification, the head pickup (created, guid kept, radius 2.0, physical-object flags 0x44, flight with
// height 0.5, its use sound), the bunny's skin with no animation, and the list entry.
Simp_ServerActor_Bunny::Simp_ServerActor_Bunny(unsigned int uGuid)
    : Asura_Entity_Server(uGuid), Asura_ServerEntity_PhysicalObject(-1), Simp_ServerActor_NPC(999),
      m_uBunnyHeadPickupObjectGuid(ASURA_GUID_UNREGISTERED)
{
    Classification = SIMP_ENTITYCLASS_BUNNY;

    Simp_ServerEntity_PickupObject *pxPickup = Simp_ServerEntity_PickupObject::Create();
    if (pxPickup)
    {
        m_uBunnyHeadPickupObjectGuid = pxPickup->Guid;
        pxPickup->m_fPickupRadius = 2.0f;
        pxPickup->SetPhysicalObjectFlags(pxPickup->GetPhysicalObjectFlags() | 0x44);
        pxPickup->m_bFlight = true;
        pxPickup->m_fFlightHeight = 0.5f;
        pxPickup->m_uSoundUseHash = 0x893b99c1;    // "code_homer_eat_bunny"
    }

    SetSkinAndAnimID(0xa04ddbc1, 0);   // "Choc_Bunny_High"

    s_xList.AddToList(this);
}

Simp_ServerActor_Bunny::~Simp_ServerActor_Bunny()
{
    s_xList.RemoveFromList(this);
}

void Simp_ServerActor_Bunny::CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr)
{
    Simp_ServerActor_Bunny *pxBunny = new Simp_ServerActor_Bunny(uGUID);
    if (pxBunny)
    {
        pxBunny->InitialiseFromChunkBuffer(pcChunkBfr);
    }
}

// Head restored. Deactivates the head pickup if it still exists, stops ignoring the bunny's physics object, resumes
// animated movement and fires event 10135. Anything else goes to the NPC's handler.
bool Simp_ServerActor_Bunny::HandleMessage(const Asura_Message *pxMsg)
{
    switch (pxMsg->m_usMsgID)
    {
        case 0x804e:
        {
            if (Simp_ServerEntity_PickupObject::Find(m_uBunnyHeadPickupObjectGuid))
            {
                Asura_Message *pxMessage = Asura_Network::CreateMessage(ASURA_MSG_DEACTIVATE, 0, 0, 0);
                if (pxMessage)
                {
                    pxMessage->To = m_uBunnyHeadPickupObjectGuid;
                    pxMessage->From = Guid;
                    Asura_Network::Send(pxMessage, true, true);
                }
            }

            if (m_pxDynamicObject)
            {
                m_pxDynamicObject->SetIgnore(false);
            }

            m_pxBrain->m_bUseAnimMovement = true;

            SendMessagesForEvent(10135);

            return true;
        }
    }

    return Simp_ServerActor_NPC::HandleMessage(pxMsg);
}

// NPC update. While dazed, without an active head pickup the bunny deactivates itself and fires event 10012,
// otherwise the head pickup is moved to the bunny. Either way the bunny gets stopped.
void Simp_ServerActor_Bunny::Update()
{
    Simp_ServerActor_NPC::Update();

    if (m_bIsDazed)
    {
        Simp_ServerEntity_PickupObject *pxPickup = Simp_ServerEntity_PickupObject::Find(m_uBunnyHeadPickupObjectGuid);
        if (!pxPickup || !pxPickup->m_bActive)
        {
            Asura_Message *pxMessage = Asura_Network::CreateMessage(ASURA_MSG_DEACTIVATE, 0, 0, 0);
            if (pxMessage)
            {
                pxMessage->To = Guid;
                pxMessage->From = Guid;
                Asura_Network::Send(pxMessage, true, true);
            }

            SendMessagesForEvent(10012);
        }
        else
        {
            pxPickup->SetPosition(*GetPosition());
        }

        SetLinVelocity(Asura_Maths::ZeroVector3);
    }
}

// Kill whose source isn't a server actor: only deactivates the bunny and fires event 10012, as in Update. An actor
// that can die drops its power orbs. Then: dazed, animated movement off, physics object ignored. Head pickup (if it
// exists) teleported to the bunny with identity orientation, spawn/end points = the bunny's pos, activated. Last,
// clients are told to shatter the head.
void Simp_ServerActor_Bunny::MakeDeadByMessage(const Simp_Msg_Damage *pxMsg)
{
    Simp_ServerEntity_PhysicalObject::MakeDeadByMessage(pxMsg);

    if (!Simp_ServerEntity_Actor::FindEntity(pxMsg->m_uSourceEntity))
    {
        Asura_Message *pxMessage = Asura_Network::CreateMessage(ASURA_MSG_DEACTIVATE, 0, 0, 0);
        if (pxMessage)
        {
            pxMessage->To = Guid;
            pxMessage->From = Guid;
            Asura_Network::Send(pxMessage, true, true);
        }

        SendMessagesForEvent(10012);
        return;
    }

    if (m_bCanDie)
    {
        DropPowerOrb();
    }

    m_bIsDazed = true;
    m_pxBrain->m_bUseAnimMovement = false;

    if (m_pxDynamicObject)
    {
        m_pxDynamicObject->SetIgnore(true);
    }

    Simp_ServerEntity_PickupObject *pxPickup = Simp_ServerEntity_PickupObject::Find(m_uBunnyHeadPickupObjectGuid);
    if (pxPickup)
    {
        pxPickup->TeleportTo(*GetPosition(), Asura_Maths::IdentityMatrix3x3, true);
        pxPickup->m_xSpawnPoint = *GetPosition();
        pxPickup->m_xEndPoint = *GetPosition();

        Asura_Message *pxActivateMessage = Asura_Network::CreateMessage(ASURA_MSG_ACTIVATE, 0, 0, 0);
        if (pxActivateMessage)
        {
            pxActivateMessage->To = m_uBunnyHeadPickupObjectGuid;
            pxActivateMessage->From = Guid;
            Asura_Network::Send(pxActivateMessage, true, true);
        }
    }

    Asura_Message *pxShatterMessage = Asura_Network::CreateMessage(SIMP_MSGID_BUNNY_SHATTER, 0, 0, 0);
    if (pxShatterMessage)
    {
        pxShatterMessage->To = ASURA_GUID_MY_CLIENT_ENTITIES;
        pxShatterMessage->From = Guid;
        Asura_Network::Send(pxShatterMessage, true, true);
    }
}

// NPC respawn, and animated movement again. If the head pickup is gone, creates a new one and sets it up as in the
// ctor.
void Simp_ServerActor_Bunny::Respawn(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xOrientation)
{
    Simp_ServerActor_NPC::Respawn(xPosition, xOrientation);

    m_pxBrain->m_bUseAnimMovement = true;

    if (!Simp_ServerEntity_PickupObject::Find(m_uBunnyHeadPickupObjectGuid))
    {
        Simp_ServerEntity_PickupObject *pxPickup = Simp_ServerEntity_PickupObject::Create();
        if (pxPickup)
        {
            m_uBunnyHeadPickupObjectGuid = pxPickup->Guid;
            pxPickup->m_fPickupRadius = 2.0f;
            pxPickup->SetPhysicalObjectFlags(pxPickup->GetPhysicalObjectFlags() | 0x44);
            pxPickup->m_bFlight = true;
            pxPickup->m_fFlightHeight = 0.5f;
            pxPickup->m_uSoundUseHash = 0x893b99c1;    // "code_homer_eat_bunny"
        }
    }
}
