// Server destructible object. On destruction: releases its pickups (or tells them where it was), destruction sound +
// effect, then revive or remove. Can explode on its next landing collision, burn after a fire hit, and self-destruct
// a while after it's first moved. Only a few count down at once; when another starts, the one counting longest is
// destroyed.
// Marge's mob can be sent to build or destroy it: members take the nearest free mob attractor, the attractors move
// with the object, and messages go out as the member count there changes. Chunk record is version 13.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Chunk_Stream.h"
#include "Simp_ServerEntity_DestructibleObject.h"
#include "Simp_ClientEntity_DestructibleObject.h"
#include "Simp_ServerEntity_PickupObject.h"
#include "Simp_ServerActor_NPC.h"
#include "Simp_ServerActor_Selmatty.h"
#include "Simp_Damage_System.h"
#include "Simp_Msg_Damage.h"
#include "Asura_Physics_Object.h"
#include "Asura_StaticMessage_System.h"
#include "Asura_Timers.h"
#include "Asura_Network.h"
#include "Asura_Message.h"
#include "MSL_math.h"
#include "Simp_Entity_Classification.h"
#include "Simp_Messages.h"
#include "Asura_Guid.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// List ctor/dtor, same as the physics object.
template <> inline Asura_Hashed_List<Simp_ServerEntity_DestructibleObject>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ServerEntity_DestructibleObject> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ServerEntity_DestructibleObject>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

// Every server destructible object, in 32 buckets.
Asura_Hashed_List<Simp_ServerEntity_DestructibleObject> Simp_ServerEntity_DestructibleObject::s_xList(5);

unsigned int Simp_ServerEntity_DestructibleObject::s_uNumSelfDestructTiming;

// New object: a mob target with no pickups, no attractors and no self-destruct count. Joins the list.
Simp_ServerEntity_DestructibleObject::Simp_ServerEntity_DestructibleObject(unsigned int uGUID)
    : Asura_Entity_Server(uGUID), Asura_ServerEntity_PhysicalObject(-1), Asura_ServerEntity_PhysicsObject(true),
      Simp_ServerEntity_PhysicsObject(999, true), m_uNumPickups(0), m_puPickups(0), m_uDestructibleFlags(0),
      m_uSoundEventOnHitHash(0), m_uSoundEventOnDestroyedHash(0), m_uPFXEffectOnDestroyedHash(0),
      m_uPFXEffectOnDestroyedMarkerHash(0), m_fExplosionRadius(0.0f), m_fExplosionDamage(0.0f),
      m_fSelfDestructTimer(-1.0f), m_uMobTargetType(0), m_uNumberOfMobAttractors(0),
      m_uNumberOfOccupiedMobAttractors(0), m_uNumberOfAssignedMobAttractors(0),
      m_uLastSentNumberOfOccupiedMobAttractors(999), m_uLastSentNumberOfAssignedMobAttractors(999), m_uMinimumMobMembersRequired(0),
      m_pxMobAttractor(0)
{
    Classification = SIMP_ENTITYCLASS_DESTRUCTIBLEOBJECT;

    s_xList.AddToList(this);

    m_bIsMobTarget = true;

    m_xPreviousPosition = *GetPosition();
    m_fOnFireTimer = 0.0f;
    m_fOnFireDamage = 0.0f;

    m_bIsDestructible = true;
    m_bDestroyedByDeathVolume = true;
}

// Frees the attractors and pickups and leaves the list. A counting object stops counting.
Simp_ServerEntity_DestructibleObject::~Simp_ServerEntity_DestructibleObject()
{
    if (m_pxMobAttractor)
    {
        delete[] m_pxMobAttractor;
        m_pxMobAttractor = 0;
    }

    delete[] m_puPickups;

    s_xList.RemoveFromList(this);

    if (m_fSelfDestructTimer >= 0.0f)
    {
        --s_uNumSelfDestructTiming;
    }
}

// Counts the mob members holding an attractor, and how many of those have arrived.
static inline void CountMobMembers(Simp_ServerEntity_DestructibleObject *pxObject)
{
    pxObject->m_uNumberOfOccupiedMobAttractors = 0;
    pxObject->m_uNumberOfAssignedMobAttractors = 0;
    for (unsigned int i = 0; i < pxObject->m_uNumberOfMobAttractors; ++i)
    {
        if (pxObject->m_pxMobAttractor[i].m_xOccupiedBy != 999)
        {
            if (pxObject->m_pxMobAttractor[i].m_bHasArrived == true)
            {
                ++pxObject->m_uNumberOfOccupiedMobAttractors;
            }
            ++pxObject->m_uNumberOfAssignedMobAttractors;
        }
    }
}

void Simp_ServerEntity_DestructibleObject::Update()
{
    if (m_bSelfDestructOnMoved)
    {
        if (m_fSelfDestructTimer < 0.0f)
        {
            // Starts counting once it moves. If too many objects are counting, the one that's counted longest
            // is destroyed now.
            Asura_Vector_3 xLinearVelocity;
            Asura_Vector_3 xAngularVelocity;
            m_pxDynamicObject->GetVelocities(xLinearVelocity, xAngularVelocity);
            if (xLinearVelocity.MagnitudeSquared() > 0.5f || xAngularVelocity.MagnitudeSquared() > 0.5f)
            {
                if (s_uNumSelfDestructTiming > 5)
                {
                    Simp_ServerEntity_DestructibleObject *pxOldest = 0;
                    float fBest = -1.0f;
                    for (Asura_Hashed_List_It<Simp_ServerEntity_DestructibleObject> xIt(&s_xList); !xIt.Done();
                         xIt.Next())
                    {
                        Simp_ServerEntity_DestructibleObject *pxObject = xIt.GetCurrent();
                        if (pxObject && pxObject->m_bSelfDestructOnMoved && pxObject->m_fSelfDestructTimer > fBest)
                        {
                            pxOldest = pxObject;
                            fBest = pxObject->m_fSelfDestructTimer;
                        }
                    }

                    if (pxOldest)
                    {
                        pxOldest->MakeDeadByMessage(0);
                    }
                }

                ++s_uNumSelfDestructTiming;
                m_fSelfDestructTimer = 0.0f;
            }
        }
        else
        {
            m_fSelfDestructTimer += Asura_Timers::GetGameTimeSlice();
            if (m_fSelfDestructTimer > 5.0f || m_pxDynamicObject->IsAsleep())
            {
                MakeDeadByMessage(0);
            }
        }
    }

    Simp_ServerEntity_PhysicsObject::Update();

    // The attractors move with the object.
    const Asura_Vector_3 &xPosition = *GetPosition();
    bool bMoved = m_xPreviousPosition.x != xPosition.x || m_xPreviousPosition.y != xPosition.y ||
                  m_xPreviousPosition.z != xPosition.z;
    if (bMoved)
    {
        Asura_Vector_3 xMovement = *GetPosition() - m_xPreviousPosition;
        for (unsigned int i = 0; i < m_uNumberOfMobAttractors; ++i)
        {
            m_pxMobAttractor[i].m_xPosition += xMovement;
        }

        m_xPreviousPosition = *GetPosition();
    }

    // Explodes when it hits another object or lands on the ground.
    if (m_bExplodeOnNextCollision && m_pxDynamicObject->HasHitSomething())
    {
        bool bExplode = false;
        if (m_pxDynamicObject->GetObjectCollisionReportList())
        {
            bExplode = true;
        }
        else
        {
            const Asura_Physics_EnvironmentCollisionReport *pxReport =
                m_pxDynamicObject->GetEnvironmentCollisionReportList();
            Asura_AVector3 xDown(0.0f, -1.0f, 0.0f);
            while (pxReport)
            {
                if (pxReport->GetFaceNormal() * xDown > 0.707f)
                {
                    bExplode = true;
                    break;
                }
                pxReport = pxReport->GetNextReport();
            }
        }

        if (bExplode)
        {
            Simp_Damage_System::Explode(GetGuid(), *GetPosition(), m_fExplosionRadius, m_fExplosionDamage,
                                        SIMP_DT_HOB_OBJECT_EXPLOSION, true, true, 3, 1);
            MakeDeadByMessage(0);
            m_bExplodeOnNextCollision = false;
        }
    }

    // A burning object takes fire damage once a second.
    if (m_bIsOnFire)
    {
        m_fOnFireTimer += Asura_Timers::GetGameTimeSlice();
        if (m_fOnFireTimer > 1.0f)
        {
            Simp_Msg_Damage xTempMessage;
            xTempMessage.m_uFlags = 0;
            xTempMessage.m_eType = SIMP_DT_BOSS_FIRE;
            xTempMessage.m_fDamage = m_fOnFireDamage;
            Simp_ServerEntity_PhysicalObject::TakeDamageByMessage(&xTempMessage);
            m_fOnFireTimer = 0.0f;
        }
    }

    // Events 10124..10132 fire when that many mob members have arrived, 10136..10144 when that many hold an attractor.
    const Asura_EventAndMessage *pxNextEvent = GetEvents();
    for (int i = GetNumEvents(); i; pxNextEvent++, i--)
    {
        unsigned int uMsgBlockID = pxNextEvent->m_usMessageBlockID;
        if (uMsgBlockID == 0xffff)
            continue;

        bool bShouldSend = false;
        const unsigned short usEventID = pxNextEvent->m_usEventID;
        if (usEventID >= 10124 && usEventID <= 10132)
        {
            if (m_uNumberOfOccupiedMobAttractors == (unsigned int)(usEventID - 10124) &&
                m_uNumberOfOccupiedMobAttractors != m_uLastSentNumberOfOccupiedMobAttractors)
            {
                m_uLastSentNumberOfOccupiedMobAttractors = m_uNumberOfOccupiedMobAttractors;
                bShouldSend = true;
            }
        }
        if (usEventID >= 10136 && usEventID <= 10144)
        {
            if (m_uNumberOfAssignedMobAttractors == (unsigned int)(usEventID - 10136) &&
                m_uNumberOfAssignedMobAttractors != m_uLastSentNumberOfAssignedMobAttractors)
            {
                m_uLastSentNumberOfAssignedMobAttractors = m_uNumberOfAssignedMobAttractors;
                bShouldSend = true;
            }
        }

        if (bShouldSend)
        {
            Asura_StaticMessage_System::s_xHandler.SendMessages(uMsgBlockID, GetGuid(), 0.0f);
        }
    }
}

// Releases the pickups (or tells them where the object was), plays the destruction sound and effect, then revives
// or removes the object.
void Simp_ServerEntity_DestructibleObject::MakeDeadByMessage(const Simp_Msg_Damage *pxDamageMsgData)
{
    if (m_fSelfDestructTimer >= 0.0f)
    {
        m_fSelfDestructTimer = -1.0f;
        --s_uNumSelfDestructTiming;
    }

    if (m_uNumPickups)
    {
        Asura_Message *pxMessage = Asura_Network::CreateMessage(3, 0, 0, 0);
        if (pxMessage)
        {
            pxMessage->From = GetGuid();
            for (unsigned int u = 0; u < m_uNumPickups; ++u)
            {
                if (m_bDropPickupsInPlace)
                {
                    Simp_ServerEntity_PickupObject *pxPickup = Simp_ServerEntity_PickupObject::Find(m_puPickups[u]);
                    if (pxPickup)
                    {
                        pxPickup->m_bFlight = false;
                        pxPickup->SetPosition(*GetPosition());
                    }
                }

                pxMessage->To = m_puPickups[u];
                Asura_Network::Send(pxMessage, false, true);
            }

            Asura_Network::DestroyMessage(pxMessage);
        }
    }

    PlaySoundEventOnClients(m_uSoundEventOnDestroyedHash, 0);
    PlayPFXOnClients(m_uPFXEffectOnDestroyedHash, m_uPFXEffectOnDestroyedMarkerHash, false, 0, 0);

    if (m_bReviveOnDeath)
    {
        Send(Asura_Network::CreateMessage(SIMP_MSGID_REVIVE, 0, 0, 0), GetGuid());
        SendOnDestructionMessages();
    }
    else
    {
        SetThisAndClientsAsDestroyed();
        Simp_ServerEntity_PhysicsObject::MakeDeadByMessage(pxDamageMsgData);
    }
}

bool Simp_ServerEntity_DestructibleObject::HandleMessage(const Asura_Message *pxMessage)
{
    switch (pxMessage->GetMsgID())
    {
    case ASURA_MSG_DESTRUCT:
        MakeDeadByMessage(0);
        return true;

    case SIMP_MSGID_SET_TARGETABLE:
        m_bIsTargetable = *(const bool *)pxMessage->m_pData;
        return true;

    case SIMP_MSGID_DAMAGE:
    {
        // A fire hit sets the object burning, at Selmatty's burn rate if the Selmatty Dragon started it.
        const Simp_Msg_Damage *pxDamage = (const Simp_Msg_Damage *)pxMessage->m_pData;
        if (pxDamage)
        {
            SIMP_DAMAGETYPE eType = pxDamage->m_eType;
            bool bResistant = false;
            if (m_uResistance & (1 << eType))
            {
                bResistant = true;
            }

            Simp_ServerActor_NPC *pxSource = Simp_ServerActor_NPC::FindEntity(pxDamage->m_uSourceEntity);
            if (pxSource && pxSource->GetClassification() == SIMP_ENTITYCLASS_LARDLAD)
            {
                break;
            }

            if (eType == 10 && !bResistant)
            {
                float fFireDamage = 20.0f;
                if (pxSource && pxSource->GetClassification() == SIMP_ENTITYCLASS_SELMATTY)
                {
                    Simp_ServerActor_Selmatty *pxSelmatty = (Simp_ServerActor_Selmatty *)pxSource;
                    if (pxSelmatty->IsTargettingAnActor())
                    {
                        return true;
                    }
                    fFireDamage = pxSelmatty->GetFireDamageRate();
                }

                if (!m_bIsOnFire)
                {
                    m_bIsOnFire = true;
                    m_fOnFireTimer = 0.0f;
                    m_fOnFireDamage = fFireDamage;
                }
                return true;
            }
        }
        break;
    }
    }

    return Simp_ServerEntity_PhysicsObject::HandleMessage(pxMessage);
}

void Simp_ServerEntity_DestructibleObject::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 13u;
    Simp_ServerEntity_PhysicsObject::WriteToChunkStream(xStream);
    xStream << m_uSoundEventOnHitHash;
    xStream << m_uSoundEventOnDestroyedHash;
    xStream << m_uPFXEffectOnDestroyedHash;
    xStream << m_uPFXEffectOnDestroyedMarkerHash;
    xStream << m_fExplosionRadius;
    xStream << m_fExplosionDamage;
    xStream << m_uNumPickups;
    for (unsigned int i = 0; i < m_uNumPickups; ++i)
    {
        xStream << m_puPickups[i];
    }

    xStream << m_uDestructibleFlags;
    xStream << m_uMobTargetType;
    xStream << m_uNumberOfMobAttractors;
    xStream << m_uMinimumMobMembersRequired;
    for (unsigned int j = 0; j < m_uNumberOfMobAttractors; ++j)
    {
        xStream << m_pxMobAttractor[j].m_xPosition;
        xStream << m_pxMobAttractor[j].m_xOrientation;
        xStream << m_pxMobAttractor[j].m_xOccupiedBy;
        xStream << m_pxMobAttractor[j].m_uMobAttractorFlags;
    }
}

// A type 3 mob target gets built back up by its mob. Damage it doesn't resist heals it, up to its initial health,
// and stops it burning once it's whole. A single-hit object ignores damage that wouldn't destroy it.
void Simp_ServerEntity_DestructibleObject::TakeDamageByMessage(const Simp_Msg_Damage *pxDamage)
{
    bool bNotResisted = (m_uResistance & (1 << pxDamage->m_eType)) == 0;
    if (IsMobTarget() == true && m_uMobTargetType == 3 && bNotResisted)
    {
        float fNewHealth = pxDamage->m_fDamage + GetHealth();
        if (fNewHealth >= m_fInitialHealth)
        {
            m_bIsOnFire = false;
            SetHealth(m_fInitialHealth);
        }
        else
        {
            SetHealth(fNewHealth);
        }
    }
    else if (m_bSingleHitOnly && pxDamage->m_fDamage < GetHealth())
    {
        Simp_Msg_Damage xTempMessage = *pxDamage;
        xTempMessage.m_fDamage = 0.0f;
        Simp_ServerEntity_PhysicalObject::TakeDamageByMessage(&xTempMessage);
    }
    else
    {
        Simp_ServerEntity_PhysicalObject::TakeDamageByMessage(pxDamage);
    }

    PlaySoundEventOnClients(m_uSoundEventOnHitHash, 0);
}

// Gives the mob member the nearest free attractor.
bool Simp_ServerEntity_DestructibleObject::AddMobMember(unsigned int uMobMemberGuid)
{
    float fNearestDistance = 1.0e30f;
    unsigned int uNearest = 999;
    Simp_ServerActor_NPC *pxNPC = Simp_ServerActor_NPC::FindEntity(uMobMemberGuid);
    if (pxNPC)
    {
        Asura_Vector_3 xNPCPosition = *pxNPC->GetPosition();
        if (m_pxMobAttractor)
        {
            for (unsigned int i = 0; i < m_uNumberOfMobAttractors; ++i)
            {
                if (m_pxMobAttractor[i].m_xOccupiedBy == 999)
                {
                    Asura_Vector_3 xOffset = m_pxMobAttractor[i].m_xPosition;
                    xOffset -= xNPCPosition;
                    if (xOffset.MagnitudeSquared() < fNearestDistance)
                    {
                        uNearest = i;
                        fNearestDistance = xOffset.MagnitudeSquared();
                    }
                }
            }

            if (uNearest != 999)
            {
                m_pxMobAttractor[uNearest].m_xOccupiedBy = uMobMemberGuid;
                CountMobMembers(this);
            }
        }
    }

    return false;
}

bool Simp_ServerEntity_DestructibleObject::RemoveMobMember(unsigned int uMobMemberGuid)
{
    bool bRemoved = false;
    UpdateMobMemberStatus(uMobMemberGuid, false);
    if (m_pxMobAttractor)
    {
        for (unsigned int uIndex = 0; uIndex < m_uNumberOfMobAttractors; ++uIndex)
        {
            if (m_pxMobAttractor[uIndex].m_xOccupiedBy == uMobMemberGuid)
            {
                Simp_ServerActor_NPC *pxNPC = Simp_ServerActor_NPC::FindEntity(m_pxMobAttractor[uIndex].m_xOccupiedBy);
                if (pxNPC)
                {
                    pxNPC->m_bCowering = false;
                }
                m_pxMobAttractor[uIndex].m_xOccupiedBy = 999;
                bRemoved = true;
                break;
            }
        }
    }

    CountMobMembers(this);
    return bRemoved;
}

#pragma auto_inline off
bool Simp_ServerEntity_DestructibleObject::UpdateMobMemberStatus(unsigned int uMobMemberGuid, bool bHasArrived)
{
    bool bStatusUpdated = false;
    if (m_pxMobAttractor)
    {
        for (unsigned int uIndex = 0; uIndex < m_uNumberOfMobAttractors; ++uIndex)
        {
            if (m_pxMobAttractor[uIndex].m_xOccupiedBy == uMobMemberGuid)
            {
                m_pxMobAttractor[uIndex].m_bHasArrived = bHasArrived;
                if (m_pxMobAttractor[uIndex].m_bHasArrived == true)
                {
                    Simp_ServerActor_NPC::FindEntity(m_pxMobAttractor[uIndex].m_xOccupiedBy)->m_bCowering =
                        m_pxMobAttractor[uIndex].m_bCower;
                }
                bStatusUpdated = true;
                break;
            }
        }
    }

    CountMobMembers(this);
    return bStatusUpdated;
}
#pragma auto_inline reset

Asura_Vector_3 *Simp_ServerEntity_DestructibleObject::GetMyAttractorPosition(unsigned int uMobMemberGuid) const
{
    if (m_pxMobAttractor)
    {
        for (unsigned int uIndex = 0; uIndex < m_uNumberOfMobAttractors; ++uIndex)
        {
            if (m_pxMobAttractor[uIndex].m_xOccupiedBy == uMobMemberGuid)
            {
                return &m_pxMobAttractor[uIndex].m_xPosition;
            }
        }
    }

    return 0;
}

Asura_Euler_3 *Simp_ServerEntity_DestructibleObject::GetMyAttractorOrientation(unsigned int uMobMemberGuid) const
{
    if (m_pxMobAttractor)
    {
        for (unsigned int uIndex = 0; uIndex < m_uNumberOfMobAttractors; ++uIndex)
        {
            if (m_pxMobAttractor[uIndex].m_xOccupiedBy == uMobMemberGuid)
            {
                return &m_pxMobAttractor[uIndex].m_xOrientation;
            }
        }
    }

    return 0;
}

// Sends every mob member back to the mob and frees the attractors.
void Simp_ServerEntity_DestructibleObject::RecallMobMembers()
{
    if (m_pxMobAttractor)
    {
        for (unsigned int uIndex = 0; uIndex < m_uNumberOfMobAttractors; ++uIndex)
        {
            Simp_ServerActor_NPC *pxNPC =
                FindAttractorParent(Simp_ServerActor_NPC::s_xMob, m_pxMobAttractor[uIndex].m_xOccupiedBy);
            if (pxNPC)
            {
                pxNPC->m_bCowering = false;
                pxNPC->RecallToMob();
            }
            m_pxMobAttractor[uIndex].m_xOccupiedBy = 999;
        }
    }

    m_uNumberOfOccupiedMobAttractors = 0;
    m_bRecallAllMobMembers = true;
}

// Reads the record. Objects saved before version 7 had no attractor orientations, so each attractor faces the
// object's centre.
void Simp_ServerEntity_DestructibleObject::InitialiseFromChunkBuffer(const char *&pcChunkBfr)
{
    Asura_Chunk_ChunkBuffer_Stream xStream(pcChunkBfr);
    unsigned int uVersion;
    xStream >> uVersion;

    Simp_ServerEntity_PhysicsObject::InitialiseFromChunkBuffer(pcChunkBfr);

    if (uVersion > 0)
    {
        xStream >> m_uSoundEventOnHitHash;
    }
    if (uVersion > 4)
    {
        xStream >> m_uSoundEventOnDestroyedHash;
        xStream >> m_uPFXEffectOnDestroyedHash;
    }
    if (uVersion >= 8)
    {
        xStream >> m_uPFXEffectOnDestroyedMarkerHash;
    }
    if (uVersion > 5)
    {
        xStream >> m_fExplosionRadius;
        xStream >> m_fExplosionDamage;
    }

    xStream >> m_uNumPickups;
    if (!m_puPickups)
    {
        m_puPickups = new unsigned int[m_uNumPickups];
    }
    for (unsigned int i = 0; i < m_uNumPickups; ++i)
    {
        xStream >> m_puPickups[i];
    }

    if (uVersion > 1)
    {
        xStream >> m_uDestructibleFlags;
        if (uVersion < 13)
        {
            m_bDestroyedByDeathVolume = true;
        }
    }
    if (uVersion >= 4)
    {
        xStream >> m_uMobTargetType;
        if (uVersion < 9 && m_uMobTargetType == 3)
        {
            m_bShowHealthBar = true;
        }
    }

    m_xPreviousPosition = *GetPosition();

    m_uNumberOfMobAttractors = 0;
    m_uMinimumMobMembersRequired = 0;
    m_pxMobAttractor = 0;
    if (uVersion >= 3)
    {
        xStream >> m_uNumberOfMobAttractors;
        xStream >> m_uMinimumMobMembersRequired;
        m_pxMobAttractor = new Simp_MobAttractor[m_uNumberOfMobAttractors];
        for (unsigned int j = 0; j < m_uNumberOfMobAttractors; ++j)
        {
            xStream >> m_pxMobAttractor[j].m_xPosition;
            if (uVersion >= 7)
            {
                xStream >> m_pxMobAttractor[j].m_xOrientation;
            }
            else
            {
                Asura_Vector_3 xAttractorPosition = m_pxMobAttractor[j].m_xPosition;
                xAttractorPosition.y = GetPosition()->y;
                Asura_Vector_3 xToCentre = *GetPosition() - xAttractorPosition;
                xToCentre.Normalise();
                m_pxMobAttractor[j].m_xOrientation.x = 0.0f;
                m_pxMobAttractor[j].m_xOrientation.y = acos(xToCentre.z);
                m_pxMobAttractor[j].m_xOrientation.z = 0.0f;
                if (xToCentre.x < 0.0f)
                {
                    m_pxMobAttractor[j].m_xOrientation.y = 6.2831855f - m_pxMobAttractor[j].m_xOrientation.y;
                }
            }

            xStream >> m_pxMobAttractor[j].m_xOccupiedBy;
            if (uVersion >= 12)
            {
                xStream >> m_pxMobAttractor[j].m_uMobAttractorFlags;
            }
            else
            {
                m_pxMobAttractor[j].m_uMobAttractorFlags = 0;
            }
            m_pxMobAttractor[j].m_bHasArrived = false;
        }
    }
}

// Sends the client update: the physics object's update, plus the destructible's targeting, mob target type, initial
// health, and the fire, health bar and hidden-target flags.
void Simp_ServerEntity_DestructibleObject::MakeClientUpdateMessage()
{
    Simp_MsgData_Destructible_ClientUpdate *pxData;
    Asura_Message *pxMsg = Asura_Network::CreateMessage(ASURA_MSG_CLIENTUPDATE, sizeof(Simp_MsgData_Destructible_ClientUpdate),
                                                        GetClassification(), 0);
    if (pxMsg)
    {
        pxData = (Simp_MsgData_Destructible_ClientUpdate *)pxMsg->m_pData;
        pxData->FillPhysics(this);
        pxData->m_bIsTargetable = GetIsTargetable();
        pxData->m_uMobTargetType = m_uMobTargetType;
        pxData->m_fInitialHealth = m_fInitialHealth;
        pxData->m_bIsOnFire = m_bIsOnFire;
        pxData->m_bShowHealthBar = m_bShowHealthBar;
        pxData->m_bTargetIfHidden = m_bTargetIfHidden;
        Send(pxMsg, ASURA_GUID_MY_CLIENT_ENTITIES);
    }
}

void Simp_ServerEntity_DestructibleObject::CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr)
{
    Simp_ServerEntity_DestructibleObject *pxObject = new Simp_ServerEntity_DestructibleObject(uGUID);
    if (pxObject)
    {
        pxObject->InitialiseFromChunkBuffer(pcChunkBfr);
    }
}

// A type 3 mob target is only targetable while it's below its initial health.
inline bool Simp_ServerEntity_DestructibleObject::GetIsTargetable() const
{
    if (m_uMobTargetType == 3)
    {
        return GetHealth() < GetInitialHealth() ? m_bIsTargetable : false;
    }

    return m_bIsTargetable;
}
