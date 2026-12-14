// Server projectile: anything a character fires, slingshot shots and lasers through to barrels and Gummi Homer's
// shots. Skin, gravity, elasticity, mass and behaviour flags per kind from a table. In flight it damages what it hits
// (unless the target blocks), records impact sounds for its client, faces its velocity, and is destroyed per its
// kind's rules. Fused kinds explode when the timer runs out.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_ServerEntity_Projectile.h"
#include "Simp_ClientEntity_Projectile.h"
#include "Simp_ServerEntity_Actor.h"
#include "Simp_ServerActor_NPC.h"
#include "Simp_ServerActor_StubbornApe.h"
#include "Simp_ClientEntity_Player.h"
#include "Simp_Damage_System.h"
#include "Simp_Material_System.h"
#include "Axon_Project_Brain.h"
#include "Asura_Physics_Object.h"
#include "Asura_Physics_System.h"
#include "Asura_CommandConsole.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Network.h"
#include "Asura_Message.h"
#include "Asura_LOS.h"
#include "Asura_Timers.h"
#include "Asura_Random.h"
#include "Asura_Maths.h"
#include "Asura_Euler_3_FromMatrix.h"
#include "MSL_math.h"
#include "Simp_Entity_Classification.h"
#include "Simp_Messages.h"
#include "Asura_Guid.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Gummi Homer's shot.
static float dbg_fSimp_Homer_GummiShotRadius = 3.0f;
static float dbg_fSimp_Homer_GummiShotDamage = 140.0f;
static float dbg_fSimp_Homer_GummiShotBaseSpeed = 30.0f;
static float dbg_fSimp_Homer_GummiShotVerticalScale = 0.05f;
static float dbg_fSimp_Homer_GummiShotGravityScale = 1.0f;
static float dbg_fSimp_Homer_GummiShotBoostScale = 6.0f;
static float dbg_fSimp_Homer_GummiShotHomeScale = 0.5f;

// List ctor/dtor, same as the physics object.
template <> inline Asura_Hashed_List<Simp_ServerEntity_Projectile>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ServerEntity_Projectile> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ServerEntity_Projectile>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

// Every server projectile, in 32 buckets.
Asura_Hashed_List<Simp_ServerEntity_Projectile> Simp_ServerEntity_Projectile::s_xList(5);

// Guid of the entity that fired a projectile.
static inline unsigned int GetFirerGuid(const Simp_ServerEntity_Projectile *pxProjectile)
{
    return pxProjectile->m_uFirer;
}

// Fire data carried by a projectile creation message.
static inline const Simp_Msg_FireProjectile *GetFireData(const Asura_Message *pxMessage)
{
    return (const Simp_Msg_FireProjectile *)pxMessage->GetData();
}

// True if an actor is still stunned.
static inline bool IsActorStunned(const Simp_ServerEntity_Actor *pxActor)
{
    return pxActor->m_fStunTimer > 0.0f;
}

// Flags of a projectile kind.
enum {
    PROJECTILE_DESTROY_ON_HIT = 0x1,          // destroyed when it hits something that is not an entity
    PROJECTILE_DESTROY_ON_ENTITY_HIT = 0x2,   // destroyed when it hits an entity
    PROJECTILE_DESTROY_WHEN_ASLEEP = 0x4,
    PROJECTILE_FACE_VELOCITY = 0x8,
    PROJECTILE_SPHERE = 0x10,
    PROJECTILE_SPHERESTACK = 0x20,
    PROJECTILE_SPIN = 0x40,                   // spins about its direction of flight
    PROJECTILE_FACE_VELOCITY_UNTIL_HIT = 0x80
};

const Simp_ServerEntity_Projectile::ProjectileData Simp_ServerEntity_Projectile::axSIMP_PROJECTILES[NUM_SIMP_PROJECTILES] = {
    { 0xab35c863, 1.0f, 0.05f, 0.0001f, 20 },    // "SS_pellet"
    { 0xab35c863, 1.0f, 0.05f, 0.0001f, 20 },    // "SS_pellet"
    { 0xab35c863, 1.0f, 0.05f, 0.0001f, 23 },    // "SS_pellet"
    { 0xe466cc37, 0.0f, 0.05f, 0.0001f, 23 },    // "BSA_Ammo_Bartman"
    { 0xe21d3fc1, 1.0f, 0.0f, 0.0001f, 4 },    // "BSA_Ammo_80Bites"
    { 0xf507433a, 1.0f, 0.05f, 0.0001f, 220 },    // "BSA_Ammo_Treehugger"
    { 0x247f39fe, 1.0f, 0.05f, 0.0001f, 20 },    // "BSA_Ammo_Cheater"
    { 0x42272107, 1.0f, 0.05f, 0.0001f, 22 },    // "BSA_Ammo_StoodStill"
    { 0x65c0ab1c, 1.0f, 0.2f, 0.0001f, 4 },    // "BSA_Ammo_Dolphin"
    { 0x1c792822, 1.0f, 0.2f, 1.0f, 20 },    // "BSA_Ammo_Shadow"
    { 0x247f39fe, 0.0f, 1.0f, 0.0001f, 14 },    // "BSA_Ammo_Cheater"
    { 0x4ae7d7b5, 1.0f, 0.05f, 0.0001f, 16 },    // "BSA_Ammo_Medal"
    { 0x1acf58fa, 1.0f, 0.05f, 4.0f, 4 },    // "BSA_Ammo_Rhymes"
    { 0x3067a41c, 0.0f, 1.0f, 1.0f, 20 },    // "BSA_Ammo_MeetThy"
    { 0xe2be9e3e, 1.0f, 0.0f, 0.0001f, 28 },    // "gumi_projectile"
    { 0x43fda4cd, 1.0f, 0.05f, 1.0f, 16 },    // "che_ape_barrel_destructible_placeholder"
    { 0x77df7743, 0.0f, 0.05f, 0.0001f, 15 },    // "Lardlad_laserbeam"
    { 0x77df7743, 0.0f, 0.05f, 0.0001f, 15 },    // "Lardlad_laserbeam"
    { 0xab35c863, 0.0f, 0.05f, 0.0001f, 23 },    // "SS_pellet"
    { 0xab35c863, 0.0f, 0.05f, 0.0001f, 23 },    // "SS_pellet"
    { 0xc97840a1, 1.0f, 0.05f, 1.0f, 23 },    // "throwingrock"
    { 0xa8b54753, 0.0f, 1.0f, 0.0001f, 15 },    // "alien_laser"
    { 0x5b84fb1d, 1.0f, 0.75f, 0.0001f, 236 },    // "flying_football"
    { 0xab35c863, 0.0f, 0.05f, 0.0001f, 23 },    // "SS_pellet"
    { 0x4e7683aa, 1.0f, 0.05f, 2.0f, 15 },    // "starfish"
    { 0x37720a91, 0.0f, 0.05f, 0.0001f, 31 },    // "logger_bullet"
    { 0x152c6063, 0.0f, 0.05f, 0.0001f, 15 },    // "crossbow_ammo"
    { 0x8acfbf72, 0.0f, 0.05f, 0.0001f, 15 },    // "lawyerfolder"
    { 0xab35c863, 0.0f, 0.05f, 0.0001f, 23 },    // "SS_pellet"
    { 0xa076be63, 0.0f, 0.05f, 0.0001f, 15 },    // "martialartsfireball"
    { 0xbec14dad, 0.0f, 0.05f, 0.0001f, 23 },    // "ink_squirt"
    { 0xde15cb90, 0.0f, 0.05f, 0.0001f, 23 },    // "sumo_fireball"
    { 0xbbef4d4f, 0.0f, 0.05f, 0.0001f, 23 },    // "sumo_iceball"
    { 0xea491add, 0.0f, 0.05f, 0.0001f, 15 },    // "selmatty_projectile"
    { 0x066f2705, 0.0f, 0.05f, 0.0001f, 15 },    // "quill"
    { 0x0686f75d, 1.0f, 0.2f, 0.0001f, 16 },    // "skull"
    { 0x94db87fb, 0.0f, 0.05f, 0.0001f, 23 },    // "sumo_rainbow"
    { 0x24d4ceea, 1.0f, 0.75f, 0.0001f, 15 },    // "lightning_bolt"
};

// New projectile: no type, firer or target. Joins the list.
Simp_ServerEntity_Projectile::Simp_ServerEntity_Projectile(unsigned int uGUID)
    : Asura_Entity_Server(uGUID), Asura_ServerEntity_PhysicalObject(-1), Asura_ServerEntity_PhysicsObject(true),
      Simp_ServerEntity_PhysicsObject(999, true), m_fTimer(0.0f), m_fPower(1.0f), m_fTimeLastSoundPlayed(-1.0f),
      m_fImpactPersonSoundVolume(0.0f), m_fImpactMaterialSoundVolume(0.0f), m_uLastHit(999),
      m_eType(SIMP_PROJECTILE_STONE), m_uFirer(999), m_uTarget(999), m_uProjectileFlags(0)
{
    Classification = SIMP_ENTITYCLASS_PROJECTILE;

    s_xList.AddToList(this);

    m_xLastVelocity.Zero();
}

Simp_ServerEntity_Projectile::~Simp_ServerEntity_Projectile()
{
    s_xList.RemoveFromList(this);
}

void Simp_ServerEntity_Projectile::Update()
{
    float fVelocity = PSVECMag((const Vec *)&m_xLastVelocity);
    bool bHitSomething = false;
    bool bHitEntity = false;

    if (m_eType == SIMP_PROJECTILE_SELMATTY_PROJECTILE ||
        (unsigned int)(m_eType - SIMP_PROJECTILE_BARREL) <= SIMP_PROJECTILE_LARDLAD_LASER - SIMP_PROJECTILE_BARREL) {
        if (m_pxDynamicObject->HasHitSomething()) {
            unsigned int uFlags = 1;
            bHitSomething = true;

            float fRange;
            if (m_eType == SIMP_PROJECTILE_LARDLAD_LASER) {
                fRange = 1.0f;
            } else {
                fRange = 2.5f;
                uFlags |= 0x200;
            }

            Simp_Damage_System::Explode(m_uFirer, *GetPosition(), fRange, m_fPower, SIMP_DT_BOSS_FIRE, true, false, 3,
                                        uFlags);
        }
    } else if (m_eType == SIMP_PROJECTILE_SELMATTY_FIRE) {
        if (m_pxDynamicObject->HasHitSomething()) {
            bHitSomething = true;
            Simp_Damage_System::Explode(m_uFirer, *GetPosition(), 5.0f, m_fPower, SIMP_DT_BOSS_FIRE, true, false, 3, 1);
        }
    } else {
        if (fVelocity <= 1.0f)
            m_fPower = 0.0f;

        Asura_Physics_ObjectCollisionReport *pxCollisionReport = m_pxDynamicObject->GetObjectCollisionReportList();
        while (pxCollisionReport) {
            bHitSomething = true;
            bHitEntity = true;

            Simp_ServerEntity_Actor *pxFirer = Simp_ServerEntity_Actor::FindEntity(m_uFirer);
            Simp_ServerEntity_Actor *pxActor = Simp_ServerEntity_Actor::FindEntity(pxCollisionReport->GetEntityGuid());

            if (pxActor && m_eType == SIMP_PROJECTILE_M80)
                m_fTimer = Asura_Maths::Max(3.6f, m_fTimer);

            bool bHostile = (pxFirer && pxActor) ? pxFirer->IsHostileTowards(pxActor->m_eAllegiance) : true;

            if (!Simp_ServerEntity_Projectile::FindEntity(pxCollisionReport->GetEntityGuid()) && m_fPower != 0.0f &&
                m_uFirer != pxCollisionReport->GetEntityGuid() && m_uLastHit != pxCollisionReport->GetEntityGuid() &&
                bHostile && fVelocity > 1.0f) {
                bool bDealDamage = true;

                if (pxActor && pxActor->m_pxBrain && !IsActorStunned(pxActor)) {
                    Asura_Matrix_3x3 xTargetOri = *pxActor->GetOrientation();
                    Asura_Vector_3 xTargetFwd(xTargetOri.e13, 0.0f, xTargetOri.e33);
                    Asura_Matrix_3x3 xOurOri = *pxFirer->GetOrientation();
                    Asura_Vector_3 xOurFwd(xOurOri.e13, 0.0f, xOurOri.e33);
                    float fDot = xOurFwd * xTargetFwd;
                    float fBlockChance = Asura_Random::GetSeededFloat(0.0f, 100.0f);

                    if (fDot < -0.5f && fBlockChance <= pxActor->m_pxBrain->m_fRangedBlockChance) {
                        bDealDamage = false;
                        pxActor->SetIsBlocking(true);
                        pxActor->m_pxBrain->m_uCodeAnimFlags |= 0x200;
                    }
                }

                if (bDealDamage) {
                    SIMP_DAMAGETYPE eDamageType = SIMP_DT_PROJECTILE;
                    m_uLastHit = pxCollisionReport->GetEntityGuid();
                    if ((unsigned int)(m_eType - SIMP_PROJECTILE_MOB_GUN) <= SIMP_PROJECTILE_MOB_ROCK - SIMP_PROJECTILE_MOB_GUN)
                        eDamageType = SIMP_DT_MOB;

                    unsigned int uFlags = 0;
                    Simp_ServerActor_NPC *pxNPC = Simp_ServerActor_NPC::FindEntity(GetFirerGuid(this));
                    if (pxNPC && pxNPC->GetWeaponData(3)->m_bWillKnockdown)
                        uFlags = 0x100;

                    Simp_Damage_System::DealDamage(m_uFirer, pxCollisionReport->GetEntityGuid(), m_xLastVelocity, m_fPower,
                                                   eDamageType, 0, 0, Asura_Maths::ZeroVector3, uFlags);
                }

                if (!pxActor) {
                    m_fImpactMaterialSoundVolume = fVelocity / 20.0f;
                    Asura_Maths::ClampToRange(m_fImpactMaterialSoundVolume, 0.0f, 1.0f);
                    m_eImpactSurface = SIMP_MATERIAL_TYPE_WOOD;
                    m_bImpactSurfaceSoundShouldPlay = true;
                }
            }

            if (pxActor && bHostile) {
                m_fImpactPersonSoundVolume = fVelocity / 20.0f;
                Asura_Maths::ClampToRange(m_fImpactPersonSoundVolume, 0.0f, 1.0f);
                m_bImpactPersonSoundShouldPlay = true;
                pxActor->PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_ATTACKED_PROJECTILE);
            }

            pxCollisionReport = pxCollisionReport->GetNextReport();
        }
    }

    if (!bHitEntity && m_pxDynamicObject->HasHitSomething()) {
        bHitSomething = true;

        if (m_fTimer - m_fTimeLastSoundPlayed > 0.2f) {
            float fRange = 2.0f * (fVelocity * Asura_Timers::GetGameTimeSlice());
            Asura_LOS_InputData xLOSInput;
            unsigned int uGuid = GetGuid();
            const Asura_Vector_3 *pxPosition = GetPosition();
            xLOSInput.Initialise(*pxPosition, m_xLastVelocity, uGuid, fRange);
            Asura_LOS_OutputData *pxLOSEnvOutput = Asura_LOS::TestAgainstEnvironment(&xLOSInput);

            m_fImpactMaterialSoundVolume = fVelocity / 20.0f;
            Asura_Maths::ClampToRange(m_fImpactMaterialSoundVolume, 0.0f, 1.0f);
            m_eImpactSurface = Simp_Material_System::GetMaterialTypeFromMaterialID(pxLOSEnvOutput->m_sMaterialID);
            m_bImpactSurfaceSoundShouldPlay = true;
            m_fTimeLastSoundPlayed = m_fTimer;
        }
    }

    if (m_bImpactPersonSoundShouldPlay || m_bImpactSurfaceSoundShouldPlay)
        MakeClientUpdateMessage();

    if ((m_eType == SIMP_PROJECTILE_M80 || m_eType == SIMP_PROJECTILE_SKULL) && fVelocity < 0.5f && m_pxDynamicObject)
        m_pxDynamicObject->SetIgnore(true);

    Asura_Vector_3 xTemp;
    m_pxDynamicObject->GetVelocities(m_xLastVelocity, xTemp);

    if (m_eType == SIMP_PROJECTILE_BARREL) {
        if (m_uParentGuid == ASURA_GUID_UNREGISTERED && bHitSomething)
            SetThisAndClientsAsDestroyed();
    } else if (m_fTimer > 8.0f && m_eType == SIMP_PROJECTILE_SELMATTY_PROJECTILE) {
        SetThisAndClientsAsDestroyed();
    } else if (m_fTimer > 8.0f && m_eType == SIMP_PROJECTILE_SELMATTY_FIRE) {
        SetThisAndClientsAsDestroyed();
    } else if (m_fTimer > 6.0f && m_eType != SIMP_PROJECTILE_M80 && m_eType != SIMP_PROJECTILE_GUMMI &&
               m_eType != SIMP_PROJECTILE_SKULL) {
        SetThisAndClientsAsDestroyed();
    }

    if (m_pxDynamicObject->IsAsleep() && (axSIMP_PROJECTILES[m_eType].m_uFlags & PROJECTILE_DESTROY_WHEN_ASLEEP))
        SetThisAndClientsAsDestroyed();

    if (bHitEntity && (axSIMP_PROJECTILES[m_eType].m_uFlags & PROJECTILE_DESTROY_ON_ENTITY_HIT))
        SetThisAndClientsAsDestroyed();

    if (bHitSomething && !bHitEntity && (axSIMP_PROJECTILES[m_eType].m_uFlags & PROJECTILE_DESTROY_ON_HIT))
        SetThisAndClientsAsDestroyed();

    unsigned int uFlags = axSIMP_PROJECTILES[m_eType].m_uFlags;
    if (uFlags & PROJECTILE_FACE_VELOCITY) {
        if (!(uFlags & PROJECTILE_FACE_VELOCITY_UNTIL_HIT) || (!m_bHasHitSomething && !bHitSomething)) {
            Asura_Matrix_3x3 xOri;
            Asura_Maths::OrientationFromDirection(xOri, m_xLastVelocity);

            if (axSIMP_PROJECTILES[m_eType].m_uFlags & PROJECTILE_SPIN) {
                Asura_Euler_3 xOriEuler;
                xOriEuler.FromMatrix(xOri);
                xOriEuler.z = 6.28318530718f * m_fTimer;
                xOriEuler.ToMatrix(xOri);
            }

            m_pxDynamicObject->SetOrientation(xOri);

            if (m_eType == SIMP_PROJECTILE_LASER) {
                m_xLastVelocity.Normalise();
                m_xLastVelocity *= 60.0f;
                m_pxDynamicObject->SetLinVelocity(m_xLastVelocity);
            }
        }
    }

    if (m_eType == SIMP_PROJECTILE_GUMMI) {
        Asura_Matrix_3x3 xOri;
        Asura_Maths::OrientationFromDirection(xOri, m_xLastVelocity);

        Asura_Euler_3 xOriEuler;
        xOriEuler.FromMatrix(xOri);
        xOriEuler.z = 6.0f * m_fTimer;
        xOriEuler.ToMatrix(xOri);

        m_pxDynamicObject->SetOrientation(xOri);
    }

    if (m_eType == SIMP_PROJECTILE_M80 && m_fTimer > 4.0f) {
        Simp_Damage_System::Explode(m_uFirer, *GetPosition(), 10.0f, 80.0f, SIMP_DT_EXPLOSIVE, true, false, 3, 0x300);
        PlaySoundEventOnClients(0x214CBEAC, GetPosition());    // "exp_slgnsht_grenade"
        SetThisAndClientsAsDestroyed();
    } else if (m_eType == SIMP_PROJECTILE_SKULL && m_fTimer > 4.0f) {
        Simp_Damage_System::Explode(m_uFirer, *GetPosition(), 10.0f, 80.0f, SIMP_DT_EXPLOSIVE, true, false, 3, 1);
        SetThisAndClientsAsDestroyed();
    } else if (m_eType == SIMP_PROJECTILE_GUMMI && (bHitSomething || m_fTimer > 20.0f)) {
        Simp_Damage_System::Explode(m_uFirer, *GetPosition(), dbg_fSimp_Homer_GummiShotRadius,
                                    dbg_fSimp_Homer_GummiShotDamage, SIMP_DT_GUMMI, true, false, 3, 0x300);
        SetThisAndClientsAsDestroyed();
    }

    Simp_ServerEntity_PhysicsObject::Update();

    m_fTimer += Asura_Timers::GetGameTimeSlice();

    if (bHitSomething)
        m_bHasHitSomething = true;
}

// Tuning values for Gummi Homer's shot.
void Simp_ServerEntity_Projectile::AddConsoleCommands()
{
    Asura_CommandConsole::AddVar(L"HomerBall.Gummi.ShotRadius", &dbg_fSimp_Homer_GummiShotRadius, 0.0f, 25.0f,
                                 Asura_CommandConsole::REMOVE_DEFAULT, 0);
    Asura_CommandConsole::AddVar(L"HomerBall.Gummi.ShotDamage", &dbg_fSimp_Homer_GummiShotDamage, 0.0f, 1000.0f,
                                 Asura_CommandConsole::REMOVE_DEFAULT, 0);
    Asura_CommandConsole::AddVar(L"HomerBall.Gummi.ShotSpeed", &dbg_fSimp_Homer_GummiShotBaseSpeed, 0.0f, 100.0f,
                                 Asura_CommandConsole::REMOVE_DEFAULT, 0);
    Asura_CommandConsole::AddVar(L"HomerBall.Gummi.ShotVerticalScale", &dbg_fSimp_Homer_GummiShotVerticalScale, 0.0f, 10.0f,
                                 Asura_CommandConsole::REMOVE_DEFAULT, 0);
    Asura_CommandConsole::AddVar(L"HomerBall.Gummi.ShotGravityScale", &dbg_fSimp_Homer_GummiShotGravityScale, 0.0f, 10.0f,
                                 Asura_CommandConsole::REMOVE_DEFAULT, 0);
    Asura_CommandConsole::AddVar(L"HomerBall.Gummi.ShotVerticalBoost", &dbg_fSimp_Homer_GummiShotBoostScale, 0.0f, 50.0f,
                                 Asura_CommandConsole::REMOVE_DEFAULT, 0);
    Asura_CommandConsole::AddVar(L"HomerBall.Gummi.ShotHoming", &dbg_fSimp_Homer_GummiShotHomeScale, 0.0f, 10.0f,
                                 Asura_CommandConsole::REMOVE_DEFAULT, 0);
}

void Simp_ServerEntity_Projectile::MakeDeadByMessage(const Simp_Msg_Damage *pxDamage)
{
    Simp_ServerEntity_PhysicsObject::MakeDeadByMessage(pxDamage);
}

bool Simp_ServerEntity_Projectile::HandleMessage(const Asura_Message *pxMessage)
{
    switch (pxMessage->GetMsgID())
    {
    case SIMP_MSGID_IMPULSE:
        return true;
    }

    return Simp_ServerEntity_PhysicsObject::HandleMessage(pxMessage);
}

// Version 2: nothing of its own past the physics object's record.
void Simp_ServerEntity_Projectile::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 2u;
    Simp_ServerEntity_PhysicsObject::WriteToChunkStream(xStream);
}

void Simp_ServerEntity_Projectile::InitialiseFromChunkBuffer(const char *&pcChunkBfr)
{
    pcChunkBfr += 4;
    Simp_ServerEntity_PhysicsObject::InitialiseFromChunkBuffer(pcChunkBfr);
}

// Sends the physics object's state, the pending impact sounds, the type and the firer. The sounds only go once.
void Simp_ServerEntity_Projectile::MakeClientUpdateMessage()
{
    Simp_MsgData_Projectile_ClientUpdate *pxData;
    Asura_Message *pxMsg = Asura_Network::CreateMessage(ASURA_MSG_CLIENTUPDATE, sizeof(Simp_MsgData_Projectile_ClientUpdate),
                                                        GetClassification(), 0);
    if (pxMsg)
    {
        pxData = (Simp_MsgData_Projectile_ClientUpdate *)pxMsg->m_pData;
        pxData->FillPhysics(this);
        pxData->m_fImpactMaterialSoundVolume = m_bImpactSurfaceSoundShouldPlay ? m_fImpactMaterialSoundVolume : 0.0f;
        pxData->m_eImpactSurface = m_eImpactSurface;
        pxData->m_fImpactPersonSoundVolume = m_bImpactPersonSoundShouldPlay ? m_fImpactPersonSoundVolume : 0.0f;
        pxData->m_eType = m_eType;
        pxData->m_uFirer = m_uFirer;

        m_bImpactPersonSoundShouldPlay = false;
        m_bImpactSurfaceSoundShouldPlay = false;

        Send(pxMsg, ASURA_GUID_MY_CLIENT_ENTITIES);
    }
}

// Fires a projectile of the message's type from its position, at its target (leading a moving one) or along its
// direction.
void Simp_ServerEntity_Projectile::CreateFromMessage(const Asura_Message *pxMessage,
                                                     const Simp_ServerEntity_PhysicalObject *pxFirer)
{
    const Simp_Msg_FireProjectile *pxFire = GetFireData(pxMessage);

    if (pxFire->m_eType == SIMP_PROJECTILE_BARREL) {
        CreateBarrelFromMessage(pxMessage, (const Simp_ServerActor_StubbornApe *)pxFirer);
        return;
    }

    Simp_ServerEntity_Projectile *pxProjectile = new Simp_ServerEntity_Projectile(999);

    if (pxFirer)
        pxProjectile->m_uFirer = pxFirer->Guid;

    pxProjectile->SetupPhysicsObject(ASURA_PHYSICS_OBJECT_DYNAMIC, true);

    if (pxFire->m_eType == SIMP_PROJECTILE_LARDLAD_LASER) {
        pxProjectile->m_pxDynamicObject->SetCollisionGroups(4);
        pxProjectile->m_pxDynamicObject->SetCollisionGroupsToCollideWith(11);
    } else {
        pxProjectile->m_pxDynamicObject->SetCollisionGroups(4);
        pxProjectile->m_pxDynamicObject->SetCollisionGroupsToCollideWith(27);
    }

    pxProjectile->m_eType = pxFire->m_eType;
    pxProjectile->SetSkinAndAnimID(axSIMP_PROJECTILES[pxFire->m_eType].m_uSkinHash, 0);

    if (axSIMP_PROJECTILES[pxFire->m_eType].m_uFlags & PROJECTILE_SPHERE)
        pxProjectile->m_pxDynamicObject->SetCollisionProxy(Asura_Physics_Object::COLLISION_PROXY_SPHERE);
    else if (axSIMP_PROJECTILES[pxFire->m_eType].m_uFlags & PROJECTILE_SPHERESTACK)
        pxProjectile->m_pxDynamicObject->SetCollisionProxy(Asura_Physics_Object::COLLISION_PROXY_SPHERESTACK);

    pxProjectile->m_pxDynamicObject->SetReportObjectCollisions(true);
    pxProjectile->m_pxDynamicObject->SetActorsShouldSlideOffMe(true);

    const Simp_ClientEntity_Player *pxPlayer = Simp_ClientEntity_Player::FindEntity(pxFirer->Guid);
    if (pxPlayer)
        pxProjectile->m_pxDynamicObject->SetHandleToIgnore(pxPlayer->m_pxDynamicObject->GetHandle());
    else
        pxProjectile->m_pxDynamicObject->SetHandleToIgnore(pxFirer->GetPhysicsObjectHandle());

    if (pxProjectile->m_eType == SIMP_PROJECTILE_GUMMI)
        pxProjectile->m_pxDynamicObject->SetGravityScale(dbg_fSimp_Homer_GummiShotGravityScale);
    else
        pxProjectile->m_pxDynamicObject->SetGravityScale(axSIMP_PROJECTILES[pxFire->m_eType].m_fGravityScale);
    pxProjectile->m_pxDynamicObject->SetElasticity(axSIMP_PROJECTILES[pxFire->m_eType].m_fElasticity);
    pxProjectile->m_pxDynamicObject->SetInvMass(1.0f / axSIMP_PROJECTILES[pxFire->m_eType].m_fMass);

    if (pxProjectile->m_eType == SIMP_PROJECTILE_M80)
        pxProjectile->m_fPower = 5.0f;
    else if (pxProjectile->m_eType == SIMP_PROJECTILE_GUMMI)
        pxProjectile->m_fPower = 0.0f;
    else
        pxProjectile->m_fPower = pxFire->m_fPower;

    pxProjectile->m_pxDynamicObject->SetFriction(1000.0f);
    pxProjectile->m_pxDynamicObject->SetAngularDrag(0.1f);
    pxProjectile->InitialisePosition(pxFire->m_xPosition);

    float fVelocity = pxFire->m_fSpeed;
    if (pxProjectile->m_eType == SIMP_PROJECTILE_M80)
        fVelocity /= 3.0f;
    if (pxProjectile->m_eType == SIMP_PROJECTILE_GUMMI) {
        fVelocity = dbg_fSimp_Homer_GummiShotBaseSpeed;
        pxProjectile->m_pxDynamicObject->SetDrag(0.0f);
    }

    pxProjectile->m_uTarget = pxFire->m_uTarget;
    if (pxFire->m_uTarget != 999) {
        Simp_ServerEntity_PhysicalObject *pxTarget = Simp_ServerEntity_PhysicalObject::FindEntity(pxFire->m_uTarget);
        if (pxTarget) {
            Asura_Vector_3 xTargetVector;
            pxTarget->GetTargetPoint(xTargetVector);
            xTargetVector -= pxFire->m_xPosition;

            Asura_Vector_3 xVelocity, xRotVelocity;
            if (pxTarget->m_pxDynamicObject)
                pxTarget->m_pxDynamicObject->GetVelocities(xVelocity, xRotVelocity);
            xTargetVector += xVelocity * (xTargetVector.Magnitude() / fVelocity);

            if (pxProjectile->m_eType == SIMP_PROJECTILE_GUMMI)
                xTargetVector.y = Asura_Maths::Max(xTargetVector.y,
                                                   Asura_Maths::Min(0.0f, -15.0f + 1.5f * xTargetVector.Magnitude()));

            float fLinearRange = xTargetVector.Magnitude();
            float fFlightTime = fLinearRange / fVelocity;
            if (fLinearRange != 0.0f)
                xTargetVector /= fLinearRange;
            xTargetVector *= fVelocity;
            xTargetVector.y -= fFlightTime * (pxProjectile->m_pxDynamicObject->GetGravityScale() *
                                              Asura_Physics_System::GetGravityScalar()) / 2.0f;

            pxProjectile->m_pxDynamicObject->ApplyImpulse(xTargetVector, true);
            pxProjectile->m_xLastVelocity = xTargetVector;
        }
    } else {
        pxProjectile->m_pxDynamicObject->ApplyImpulse(pxFire->m_xDirection * fVelocity, true);
        pxProjectile->m_xLastVelocity = pxFire->m_xDirection * fVelocity;
    }

    if (axSIMP_PROJECTILES[pxFire->m_eType].m_uFlags & PROJECTILE_FACE_VELOCITY) {
        Asura_Matrix_3x3 xOri;
        Asura_Maths::OrientationFromDirection(xOri, pxFire->m_xDirection);
        pxProjectile->m_pxDynamicObject->SetOrientation(xOri);
    }

    if (pxProjectile->m_eType == SIMP_PROJECTILE_ARCADEBULLET) {
        Asura_Euler_3 xOriEuler(1.57079632679f, 0.0f, 0.0f);
        Asura_Matrix_3x3 xOri;
        xOriEuler.ToMatrix(xOri);
        pxProjectile->m_pxDynamicObject->SetOrientation(xOri);
    }

    if (pxProjectile->m_eType == SIMP_PROJECTILE_HALO) {
        Asura_Vector_3 xAngV(0.0f, 30.0f, 0.0f);
        Asura_Euler_3 xOriEuler(0.0f, 0.0f, 0.0f);
        Asura_Matrix_3x3 xOri;
        xOriEuler.ToMatrix(xOri);
        pxProjectile->m_pxDynamicObject->SetOrientation(xOri);
        pxProjectile->m_pxDynamicObject->SetAngVelocity(xAngV);
        pxProjectile->m_pxDynamicObject->SetFriction(1000.0f);
    }

    unsigned short usFlags = pxProjectile->m_pxDynamicObject->GetFlagsOfPolysToIgnore();
    pxProjectile->m_pxDynamicObject->SetFlagsOfPolysToIgnore(usFlags | 0x1000);
}

// Barrel message with no speed puts a new barrel in the Stubborn Ape's hand; one with speed throws the barrel
// it's holding.
void Simp_ServerEntity_Projectile::CreateBarrelFromMessage(const Asura_Message *pxMessage,
                                                           const Simp_ServerActor_StubbornApe *pxFirer)
{
    const Simp_Msg_FireProjectile *pxFire = GetFireData(pxMessage);
    Simp_ServerActor_StubbornApe *pxApe = (Simp_ServerActor_StubbornApe *)pxFirer;

    if (pxFire->m_fSpeed <= 0.0f) {
        Simp_ServerEntity_Projectile *pxProjectile = new Simp_ServerEntity_Projectile(999);

        pxProjectile->m_uFirer = pxApe->Guid;
        pxProjectile->SetupPhysicsObject(ASURA_PHYSICS_OBJECT_DYNAMIC, true);
        pxProjectile->m_pxDynamicObject->SetCollisionGroups(4);
        pxProjectile->m_pxDynamicObject->SetCollisionGroupsToCollideWith(27);

        pxProjectile->m_eType = pxFire->m_eType;
        pxProjectile->SetSkinAndAnimID(axSIMP_PROJECTILES[pxFire->m_eType].m_uSkinHash, 0);

        pxProjectile->m_pxDynamicObject->SetCollisionProxy(Asura_Physics_Object::COLLISION_PROXY_SPHERE);
        pxProjectile->m_pxDynamicObject->SetReportObjectCollisions(true);
        pxProjectile->m_pxDynamicObject->SetActorsShouldSlideOffMe(true);
        pxProjectile->m_pxDynamicObject->SetElasticity(0.05f);
        pxProjectile->m_pxDynamicObject->SetInvMass(9999.0f);
        pxProjectile->m_pxDynamicObject->SetFriction(1000.0f);
        pxProjectile->m_pxDynamicObject->SetAngularDrag(0.5f);

        int iHandle = pxApe->GetPhysicsObjectHandle();
        if (pxProjectile->m_pxDynamicObject)
            pxProjectile->m_pxDynamicObject->SetHandleToIgnore(iHandle);

        pxProjectile->SetPosition(pxFire->m_xPosition);
        pxProjectile->m_fPower = pxFire->m_fPower;
        unsigned short usFlags = pxProjectile->m_pxDynamicObject->GetFlagsOfPolysToIgnore();
        pxProjectile->m_pxDynamicObject->SetFlagsOfPolysToIgnore(usFlags | 0x1000);
        pxProjectile->MakeClientUpdateMessage();
        pxProjectile->LinkToParent(pxApe->Guid, 0xACC75FA6, false);    // "barrel"

        pxApe->m_uCarryingBarrel = pxProjectile->Guid;
    } else {
        Simp_ServerEntity_Projectile *pxProjectile = FindEntity(pxApe->m_uCarryingBarrel);
        if (pxProjectile) {
            pxProjectile->UnlinkFromParent();
            pxProjectile->m_fTimer = 0.0f;
            pxApe->m_uCarryingBarrel = 999;
            float fVelocity = pxFire->m_fSpeed;
            pxProjectile->m_pxDynamicObject->ApplyImpulse(pxFire->m_xDirection * fVelocity, true);
            pxProjectile->m_fPower = pxFire->m_fPower;
        }
    }
}

// Damaging an M80 burns its fuse down to at most its last moments.
void Simp_ServerEntity_Projectile::TakeDamageByMessage(const Simp_Msg_Damage *pxDamage)
{
    Simp_ServerEntity_PhysicalObject::TakeDamageByMessage(pxDamage);

    if (m_eType == SIMP_PROJECTILE_M80)
        m_fTimer = Asura_Maths::Max(3.9f, m_fTimer);
}
