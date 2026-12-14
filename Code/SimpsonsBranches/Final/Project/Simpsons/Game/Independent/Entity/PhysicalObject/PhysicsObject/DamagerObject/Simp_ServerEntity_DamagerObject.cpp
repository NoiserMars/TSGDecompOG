// Server damager object: TSG physics object that damages whatever it touches. Per frame it walks its physics object's
// collision reports and deals power * frame time, plus impact power once per contact. Contacts go in a 4-slot
// recent-hit table with a 0.5s cool-down; a new contact replaces the oldest slot. Can kill instantly and can knock
// the victim back (away from the damager and down). With a death volume set, an actor it kills respawns through that
// volume. Dazed actors aren't hit again unless it kills instantly; instant kill skipped while the actor is in one
// particular move.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"   // the inline operator new / delete (malloc / free)
#include "Asura_Chunk_Stream.h"
#include "Simp_ServerEntity_DamagerObject.h"
#include "Simp_ServerEntity_Actor.h"
#include "Simp_ServerEntity_DeathVolume.h"
#include "Simp_ClientEntity_Actor.h"
#include "Simp_Moves.h"                  // Simp_Move (m_uHash) and Simp_Movement_System (m_pxCurrentMove)
#include "Simp_Damage_System.h"
#include "Asura_Physics_Object.h"
#include "Asura_Timers.h"
#include "Asura_Vector_3.h"
#include "Simp_Entity_Classification.h"
#include "Asura_Guid.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// List ctor/dtor, same as the server lift.
template <> inline Asura_Hashed_List<Simp_ServerEntity_DamagerObject>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ServerEntity_DamagerObject> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ServerEntity_DamagerObject>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

// Every damager object, in 32 buckets.
Asura_Hashed_List<Simp_ServerEntity_DamagerObject> Simp_ServerEntity_DamagerObject::s_xList(5);

// Finds a death volume by its Guid.
// NOTE: defined here, not in the death volume's header, because that header can't see FindAttractorParent.
inline Simp_ServerEntity_DeathVolume *Simp_ServerEntity_DeathVolume::FindEntity(unsigned int guid)
{
    return FindAttractorParent(s_xList, guid);
}

// Most-derived ctor builds the virtual bases (server entity with the Guid, physical object with no bounding-box
// index, physics object with a dynamics block), then the TSG physics object with the invalid Guid (999). Defaults:
// crush damage, power 40, no impact power, no flags, no death volume. Then classification, list entry, four
// recent-hit slots cleared.
Simp_ServerEntity_DamagerObject::Simp_ServerEntity_DamagerObject(unsigned int uGuid)
    : Asura_Entity_Server(uGuid), Asura_ServerEntity_PhysicalObject(-1), Asura_ServerEntity_PhysicsObject(true),
      Simp_ServerEntity_PhysicsObject(999, true), m_eDamageType(SIMP_DT_CRUSH), m_fPower(40.0f), m_fImpactPower(0.0f),
      m_uDamagerObjectFlags(0), m_uDeathVolumeGuid(ASURA_GUID_UNREGISTERED)
{
    Classification = SIMP_ENTITYCLASS_DAMAGEROBJECT;

    s_xList.AddToList(this);

    for (unsigned int u = 0; u < 4; u++)
    {
        m_auRecentHits[u] = 999;
        m_afRecentHitTimes[u] = 0.0f;
    }
}

// Removes the damager from the list.
Simp_ServerEntity_DamagerObject::~Simp_ServerEntity_DamagerObject()
{
    s_xList.RemoveFromList(this);
}

// Damages everything the physics object touched this frame, then moves the physics object to this object's position.
void Simp_ServerEntity_DamagerObject::Update()
{
    Asura_Physics_ObjectCollisionReport *pxCollisionReport = GetPhysicsObject()->GetObjectCollisionReportList();

    while (pxCollisionReport)
    {
        // A dazed actor isn't hit again unless this damager kills instantly. An instant kill is skipped while the
        // actor's client is in move 0x540f6026.
        unsigned int uEntityGuid = pxCollisionReport->m_uEntityGuid;
        bool bIgnoreHit = false;
        Simp_ServerEntity_Actor *pxHitActor = Simp_ServerEntity_Actor::FindEntity(uEntityGuid);
        if (pxHitActor && pxHitActor->m_bIsDazed)
        {
            if (!m_bInstantKill)
            {
                bIgnoreHit = true;
            }
            else
            {
                Simp_ClientEntity_Actor *pxClientActor = Simp_ClientEntity_Actor::FindEntity(pxHitActor->GetGuid());
                if (pxClientActor)
                {
                    Simp_Movement_System *pxMovementSystem = pxClientActor->m_pxMovementSystem;
                    Simp_Move *pxCurrentMove = pxMovementSystem ? pxMovementSystem->m_pxCurrentMove : 0;
                    if (pxCurrentMove && pxCurrentMove->m_uHash == 0x540f6026)    // "Simp_Move_DeathVolume"
                    {
                        bIgnoreHit = true;
                    }
                }
            }
        }

        if (!bIgnoreHit)
        {
            // Power for this frame.
            float fDamage = m_fPower * Asura_Timers::GetGameTimeSlice();

            // Impact power, once per contact. A contact already in the table only counts again 0.5s after its last hit. A new
            // contact takes the oldest slot. Either way the slot records the Guid and the time.
            if (!m_bInstantKill && m_fImpactPower > 0.0f)
            {
                unsigned int uFound = 4;
                for (unsigned int u = 0; u < 4; u++)
                {
                    if (m_auRecentHits[u] == uEntityGuid)
                    {
                        uFound = u;
                        break;
                    }
                }

                if (uFound == 4 || 0.5f + m_afRecentHitTimes[uFound] < Asura_Timers::GetLocalScaledTime())
                {
                    fDamage += m_fImpactPower;
                    if (uFound == 4)
                    {
                        float fBest = 1.0e30f;
                        for (unsigned int u = 0; u < 4; u++)
                        {
                            if (m_afRecentHitTimes[u] < fBest)
                            {
                                fBest = m_afRecentHitTimes[u];
                                uFound = u;
                            }
                        }
                    }
                }

                if (uFound != 4)
                {
                    m_auRecentHits[uFound] = uEntityGuid;
                    m_afRecentHitTimes[uFound] = Asura_Timers::GetLocalScaledTime();
                }
            }

            // Deals the damage (flag 0x10 for an instant kill).
            if (fDamage > 0.0f || m_bInstantKill)
            {
                unsigned int uFlags = m_bInstantKill ? 0x10 : 0;
                Asura_Vector_3 xDirection = Asura_Maths::ZeroVector3;

                // The hit entity as a TSG physical object.
                Simp_ServerEntity_PhysicalObject *pxPhysicalObject =
                    Simp_ServerEntity_PhysicalObject::FindEntity(pxCollisionReport->m_uEntityGuid);
                if (m_bKnockBack)
                {
                    if (pxPhysicalObject)
                    {
                        // Knock-back (flag 0x01): from this damager to the victim, pointing down at least -1 in y, normalised.
                        xDirection = *pxPhysicalObject->GetPosition();
                        xDirection -= *GetPosition();
                        xDirection.y = xDirection.y < -1.0f ? xDirection.y : -1.0f;
                        xDirection.Normalise();
                        uFlags |= 1;
                    }
                }

                Simp_Damage_System::DealDamage(GetGuid(), pxCollisionReport->m_uEntityGuid, xDirection, fDamage, m_eDamageType,
                                               0, 0, Asura_Maths::ZeroVector3, uFlags);

                // An actor hit by an instant kill, or left with almost no health, is respawned through the damager's death volume.
                if (pxPhysicalObject && m_uDeathVolumeGuid != ASURA_GUID_UNREGISTERED)
                {
                    Simp_ServerEntity_Actor *pxActor = (Simp_ServerEntity_Actor *)Simp_ServerEntity_Actor::FindEntity(pxPhysicalObject->GetGuid());
                    if (pxActor)
                    {
                        if (m_bInstantKill || pxActor->m_fHealth < 0.01f)
                        {
                            Simp_ServerEntity_DeathVolume *pxDeathVolume =
                                Simp_ServerEntity_DeathVolume::FindEntity(GetDeathVolumeGuid());

                            if (pxDeathVolume)
                            {
                                unsigned int uRespawnPoint = pxDeathVolume->ChooseRespawnPoint(pxActor);
                                pxDeathVolume->RespawnActor(pxActor, uRespawnPoint);
                            }
                        }
                    }
                }
            }
        }

        pxCollisionReport = pxCollisionReport->m_pxNextReport;
    }

    // The physics object follows this object's position, then the base update runs.
    const Asura_Vector_3 *pxPosition = GetPosition();
    GetPhysicsObject()->SetPosition(*pxPosition);
    Simp_ServerEntity_PhysicsObject::Update();
}

// Passes every message to the TSG physics object.
bool Simp_ServerEntity_DamagerObject::HandleMessage(const Asura_Message *pxMsg)
{
    return Simp_ServerEntity_PhysicsObject::HandleMessage(pxMsg);
}

// Saves the chunk version (1), the TSG physics object's record, damage type, power, impact power, flags, the four
// recent hits and the death volume.
void Simp_ServerEntity_DamagerObject::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 1u;

    Simp_ServerEntity_PhysicsObject::WriteToChunkStream(xStream);

    xStream << (unsigned int)m_eDamageType;
    xStream << m_fPower;
    xStream << m_fImpactPower;

    xStream << m_uDamagerObjectFlags;
    for (unsigned int u = 0; u < 4; u++)
    {
        xStream << m_auRecentHits[u];
        xStream << m_afRecentHitTimes[u];
    }

    xStream << m_uDeathVolumeGuid;
}

// Reads the chunk version, the TSG physics object's record, the damage settings and recent hits, and from version 1
// on the death volume.
void Simp_ServerEntity_DamagerObject::InitialiseFromChunkBuffer(const char *&pcChunkBfr)
{
    Asura_Chunk_ChunkBuffer_Stream xStream(pcChunkBfr);
    unsigned int uVersion;

    xStream >> uVersion;

    Simp_ServerEntity_PhysicsObject::InitialiseFromChunkBuffer(pcChunkBfr);

    unsigned int uDamageType;
    xStream >> uDamageType;
    m_eDamageType = (SIMP_DAMAGETYPE)uDamageType;
    xStream >> m_fPower;
    xStream >> m_fImpactPower;
    xStream >> m_uDamagerObjectFlags;
    for (unsigned int u = 0; u < 4; u++)
    {
        xStream >> m_auRecentHits[u];
        xStream >> m_afRecentHitTimes[u];
    }

    if (uVersion >= 1)
    {
        xStream >> m_uDeathVolumeGuid;
    }
}

// Sends the TSG physics object's client update.
void Simp_ServerEntity_DamagerObject::MakeClientUpdateMessage()
{
    Simp_ServerEntity_PhysicsObject::MakeClientUpdateMessage();
}

// Creates a damager for the GUID and fills it from the level chunk. Makes its physics object report the objects it
// collides with, which Update walks.
void Simp_ServerEntity_DamagerObject::CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr)
{
    Simp_ServerEntity_DamagerObject *pxDamager = new Simp_ServerEntity_DamagerObject(uGUID);
    if (pxDamager)
    {
        pxDamager->InitialiseFromChunkBuffer(pcChunkBfr);
        pxDamager->GetPhysicsObject()->SetReportObjectCollisions(true);
    }
}
