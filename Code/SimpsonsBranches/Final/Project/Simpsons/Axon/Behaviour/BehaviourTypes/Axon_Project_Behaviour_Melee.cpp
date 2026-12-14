// Melee. Closest seen (else heard, else touched) threat; aims at it and closes in with a get-to child (type
// 1003). Inside the weapon's attack distance and facing the target, punches on a timer the tactical system
// staggers between attackers. May strafe around the target between punches.
#include "Asura_MemoryManagement_System.h"
#include "Axon_Project_Behaviour_Melee.h"
#include "Axon_Project_Brain.h"
#include "Axon_Project_Knowledge_System.h"
#include "Axon_Project_Sense_Hearing.h"
#include "Axon_Project_Sense_Touch.h"
#include "Axon_Project_Sense_Vision.h"
#include "Axon_Project_Tactical_System.h"
#include "Axon_Project_Behaviour_Shared.h"
#include "Simp_ServerEntity_Homer.h"
#include "Simp_ServerEntity_Bart.h"
#include "Asura_Maths.h"
#include "Asura_Maths_Scalar.h"
#include "Asura_PlatformSqrt.h"
#include "Asura_Random.h"
#include "Asura_Guid.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

bool Axon_Project_Behaviour_Melee::s_bHomerOrBartSeenMiniKrusties = false;

// Plays the mini-Krusty sighting line once, on the first active actor offered.
static inline bool PlayMiniKrustyDialogue(const Simp_ServerEntity_Actor *pxActor)
{
    if (!Axon_Project_Behaviour_Melee::s_bHomerOrBartSeenMiniKrusties && pxActor && pxActor->IsActive())
    {
        pxActor->PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_KRUSTIES_SIGHTED_1ST);
        Axon_Project_Behaviour_Melee::s_bHomerOrBartSeenMiniKrusties = true;
        return true;
    }
    return false;
}

Axon_Project_Behaviour_Melee::Axon_Project_Behaviour_Melee(Axon_Project_Brain *pxBrain)
    : Axon_Project_Behaviour_Strafe(pxBrain, 1000), m_eState(UNSET), m_uFlags(0), m_fMeleeTimer(0.0f), m_fStateTimer(0.0f),
      m_fAttackingTimer(0.0f), m_fMeleeRangeSq(0.0f), m_fRecentlySwitchedTimer(0.0f), m_bRecentlySwitchedTarget(false),
      m_uTargetThreatGuid(ASURA_GUID_UNREGISTERED)
{
}

Axon_Project_Behaviour_Melee::~Axon_Project_Behaviour_Melee()
{
}

bool Axon_Project_Behaviour_Melee::HandleMessage(const Asura_Message *pxMessage)
{
    return false;
}

bool Axon_Project_Behaviour_Melee::Activate()
{
    Axon_Knowledge *pxTargetThreatKnowledge = 0;
    Axon_Project_Sense_Vision *pxVision = m_pxBrain->m_pxKnowledgeSystem->m_pxProjectVision;
    if (pxVision)
        pxTargetThreatKnowledge = pxVision->GetClosestThreatKnowledge(999);
    Axon_Project_Sense_Hearing *pxHearing = m_pxBrain->m_pxKnowledgeSystem->m_pxProjectHearing;
    if (!pxTargetThreatKnowledge && pxHearing)
        pxTargetThreatKnowledge = pxHearing->GetClosestThreatKnowledge(999);
    Axon_Project_Sense_Touch *pxTouch = m_pxBrain->m_pxKnowledgeSystem->m_pxProjectTouch;
    if (!pxTargetThreatKnowledge && pxTouch)
        pxTargetThreatKnowledge = pxTouch->GetClosestThreatKnowledge();

    if (pxTargetThreatKnowledge)
    {
        m_pxBrain->m_uCurrentTargetGuid = m_uTargetThreatGuid = pxTargetThreatKnowledge->m_uSourceGuid;

        Simp_ServerActor_NPC *pxMyNPC = (Simp_ServerActor_NPC *)m_pxBrain->m_pxMyServerActor;
        float fMeleeRange = pxMyNPC->GetWeaponData(0)->m_fAttackDistance;
        m_bRecentlySwitchedTarget = true;
        m_fMeleeRangeSq = fMeleeRange * fMeleeRange;

        Asura_Vector_3 xToTarget = pxTargetThreatKnowledge->m_xPosition;
        xToTarget -= *m_pxBrain->m_pxMyServerActor->GetPosition();
        if (xToTarget.x != 0.0f || xToTarget.y != 0.0f || xToTarget.z != 0.0f)
        {
            Asura_Euler_3 xEuler;
            float fHeading = Asura_Maths::ArcTangent(xToTarget.x, xToTarget.z);
            xEuler.x = -Asura_Maths::ArcTangent(xToTarget.y, AsuraPlatformSqrt(xToTarget.x * xToTarget.x + xToTarget.z * xToTarget.z));
            xEuler.y = fHeading - m_pxBrain->m_pxMyServerActor->GetOrientation()->Heading();
            xEuler.z = 0.0f;
            pxMyNPC->SetAimEuler(xEuler);
            pxMyNPC->m_bUseAimEuler = true;
        }
        return true;
    }
    return false;
}

void Axon_Project_Behaviour_Melee::Deactivate()
{
    ((Simp_ServerActor_NPC *)m_pxBrain->m_pxMyServerActor)->m_bUseAimEuler = false;
    m_pxBrain->m_uCurrentTargetGuid = ASURA_GUID_UNREGISTERED;
    m_pxBrain->m_pxTacticalSystem->m_uFlags |= 0x80000000;
    m_pxBrain->m_uProjectBrainFlags &= ~0x00040000;
    DestroyChildBehaviours(false);
    Axon_Project_Behaviour_Strafe::Deactivate();
}

void Axon_Project_Behaviour_Melee::Pause()
{
    m_pxBrain->StandStill();
}

void Axon_Project_Behaviour_Melee::PerFrameUpdate(const float fTimeslice)
{
    if (m_bIsFinished)
        return;
    StrafePerFrameUpdate(fTimeslice, m_uTargetThreatGuid, m_eState == MELEEING);
}

void Axon_Project_Behaviour_Melee::Update(const float fTimeslice)
{
    if (m_bIsFinished)
        return;

    m_pxBrain->m_uProjectBrainFlags &= ~0x00040000;

    Simp_ServerActor_NPC *pxMyNPC = (Simp_ServerActor_NPC *)m_pxBrain->m_pxMyServerActor;
    if (pxMyNPC->IsDead())
    {
        m_bIsFinished = true;
        return;
    }
    if (pxMyNPC->m_bIsDazed)
        return;

    Simp_ServerEntity_Actor *pxTargetActor = Simp_ServerEntity_Actor::FindEntity(m_uTargetThreatGuid);
    if (!pxTargetActor || pxTargetActor->IsDead() || pxTargetActor->m_bIsDazed ||
        !pxMyNPC->IsHostileTowards(pxTargetActor->m_eAllegiance))
    {
        m_bIsFinished = true;
        return;
    }
    if (!pxTargetActor->IsActive())
    {
        if (!CheckForPlayerSwitch(m_uTargetThreatGuid))
            m_bIsFinished = true;
        return;
    }

    Asura_Vector_3 xOurPosition = *m_pxBrain->m_pxMyServerActor->GetPosition();
    Asura_Vector_3 xTargetPosition = *pxTargetActor->GetPosition();

    bool bIsBlocking = pxMyNPC->m_bIsBlocking;
    bool bIsUsingWeapon = pxMyNPC->m_uWeapon != 0;
    bool bShouldMelee = false;
    Asura_Vector_3 xToTarget = xTargetPosition - xOurPosition;
    xToTarget.y *= 0.5f;
    float fDistanceSq = xToTarget.MagnitudeSquared();
    if (fDistanceSq <= m_fMeleeRangeSq && !bIsBlocking)
        bShouldMelee = true;

    bool bAttackFinished = false;
    if (m_bIsAttacking)
    {
        m_fAttackingTimer += fTimeslice;
        if (m_fAttackingTimer > 1.0f)
        {
            m_bIsAttacking = false;
            bAttackFinished = true;
        }
    }

    if (m_bRecentlySwitchedTarget)
    {
        m_fRecentlySwitchedTimer += fTimeslice;
        if (m_fRecentlySwitchedTimer >= Axon_Project_Tactical_System::s_fSwitchTargetTime)
            m_bRecentlySwitchedTarget = false;
    }

    if (!m_bRecentlySwitchedTarget)
    {
        Axon_Project_Sense_Touch *pxTouch = m_pxBrain->m_pxKnowledgeSystem->m_pxProjectTouch;
        if (!pxTouch->GetThreatKnowledgeOnGuid(m_uTargetThreatGuid))
        {
            Axon_Knowledge *pxTouchKnowledge = pxTouch->GetClosestThreatKnowledge();
            if (pxTouchKnowledge)
            {
                ResetState();
                m_pxBrain->m_uCurrentTargetGuid = m_uTargetThreatGuid = pxTouchKnowledge->m_uSourceGuid;
            }
        }
    }

    Asura_Vector_3 xTargetAim = xTargetPosition;
    xTargetAim.y += pxTargetActor->GetBB()->MinY;
    Asura_Vector_3 xOurAim = xOurPosition;
    xOurAim.y += pxMyNPC->GetBB()->MinY;
    Asura_Vector_3 xAimDirection = xTargetAim - xOurAim;
    if (xAimDirection.x != 0.0f || xAimDirection.y != 0.0f || xAimDirection.z != 0.0f)
    {
        Asura_Euler_3 xEuler;
        float fHeading = Asura_Maths::ArcTangent(xAimDirection.x, xAimDirection.z);
        xEuler.x = -Asura_Maths::ArcTangent(xAimDirection.y, AsuraPlatformSqrt(xAimDirection.x * xAimDirection.x + xAimDirection.z * xAimDirection.z));
        xEuler.y = fHeading - m_pxBrain->m_pxMyServerActor->GetOrientation()->Heading();
        xEuler.z = 0.0f;
        pxMyNPC->SetAimEuler(xEuler);
        pxMyNPC->m_bUseAimEuler = true;
    }

    bool bStrafe;
    bool bCanStrafe;
    Simp_ServerActor_NPC *pxNPC = (Simp_ServerActor_NPC *)m_pxBrain->m_pxMyServerActor;
    m_fStateTimer += fTimeslice;

    switch (m_eState)
    {
    case UNSET:
        if (pxNPC && !pxNPC->IsUsingMeleeWeapon())
        {
            pxNPC->m_bMobRangedAttackRequested = false;
            break;
        }
        if (bShouldMelee)
        {
            SwitchToState(MELEEING);
        }
        else if (!bIsBlocking)
        {
            if (CreateMovementBehaviour(1003, xTargetPosition, m_uTargetThreatGuid, -1.0f))
            {
                Axon_Behaviour *pxGetToBehaviour = GetChildWithType(this, 1003, false);
                if (pxGetToBehaviour)
                    ((Axon_Project_Behaviour_Shared_GetToPosition *)pxGetToBehaviour)->m_uGetToFlags |= 0x00200000;
                SwitchToState(HEADING_TOWARDS_TARGET);
                m_bIsInError = false;
            }
            else
            {
                m_bIsInError = true;
            }
        }
        break;

    case HEADING_TOWARDS_TARGET:
    {
        Axon_Behaviour *pxGetToBehaviour = GetChildWithType(this, 1003, false);
        if (bShouldMelee)
        {
            SwitchToState(MELEEING);
        }
        else if (pxGetToBehaviour)
        {
            if (pxGetToBehaviour->m_bIsFinished)
            {
                if (!bIsBlocking)
                    m_pxBrain->StandStill();
                SwitchToState(UNSET);
            }
            else if (pxGetToBehaviour->m_bIsInError)
            {
                SwitchToState(UNSET);
            }
        }
        else
        {
            SwitchToState(UNSET);
        }
        break;
    }

    case MELEEING:
    {
        if (bIsUsingWeapon)
            m_pxBrain->SetLinVelocity(Asura_Maths::ZeroVector3);
        else
            m_pxBrain->StandStill();

        bool bFacingTarget = true;
        bStrafe = false;
        bCanStrafe = false;
        if (m_pxBrain->m_bCanMove && m_pxBrain->CanStrafe())
            bCanStrafe = true;
        if (bCanStrafe && (int)pxTargetActor->m_uNumAttackers != 1)
            bStrafe = true;

        if (!bStrafe)
        {
            Asura_Vector_3 xToTarget2D = xTargetPosition - *m_pxBrain->m_pxMyServerActor->GetPosition();
            xToTarget2D.y = 0.0f;
            xToTarget2D.Normalise();
            Asura_Matrix_3x3 xOurOri = *m_pxBrain->m_pxMyServerActor->GetOrientation();
            Asura_Vector_3 xUsFwd(xOurOri.e13, 0.0f, xOurOri.e33);
            xUsFwd.Normalise();
            float fDot = xUsFwd * xToTarget2D;
            bFacingTarget = fDot >= 0.9f;
        }

        if (bStrafe && bAttackFinished && !bIsBlocking)
        {
            if (StrafeStartMoveMelee(0, xOurPosition, xTargetPosition, pxMyNPC->GetWeaponData(0)->m_fAttackDistance,
                                     pxMyNPC->GetWeaponData(0)->m_fMaxDistance))
            {
                SwitchToState(STRAFING);
                break;
            }
        }

        if (bShouldMelee && bFacingTarget)
        {
            float fFiringRate = pxMyNPC->GetWeaponData(0)->m_fFireDelay;
            m_fMeleeTimer += fTimeslice;
            m_pxBrain->m_uCodeAnimFlags |= 1;
            if (m_fMeleeTimer > fFiringRate - 0.5f && m_fMeleeTimer < fFiringRate)
                m_pxBrain->m_uProjectBrainFlags |= 0x00040000;
            if (m_fMeleeTimer > fFiringRate)
            {
                if (!Axon_Project_Tactical_System::IsTargetBeingAttacked(m_uTargetThreatGuid))
                {
                    Axon_Project_Tactical_System::RegisterTargetBeingAttacked(m_uTargetThreatGuid,
                                                                              Asura_Maths::Max(fFiringRate - 0.5f, 0.25f));
                    if (bIsUsingWeapon)
                    {
                        m_pxBrain->m_uCurrentTargetGuid = m_uTargetThreatGuid;
                        m_pxBrain->m_uCodeAnimFlags &= ~1;
                        m_pxBrain->m_uCodeAnimFlags |= 0x20;
                        m_pxBrain->m_pxMyServerActor->RequestPunch(true);
                        m_bIsAttacking = true;
                        m_fAttackingTimer = 0.0f;
                    }
                    m_fMeleeTimer = 0.0f;
                }
                else
                {
                    m_fMeleeTimer = Asura_Random::GetFloat(0.0f, fFiringRate);
                }
            }
        }
        else
        {
            SwitchToState(UNSET);
        }
        break;
    }

    case STRAFING:
        if (fDistanceSq > pxMyNPC->GetWeaponData(0)->m_fMaxDistance * pxMyNPC->GetWeaponData(0)->m_fMaxDistance)
        {
            StrafeAbort();
            m_pxBrain->StandStill();
            SwitchToState(UNSET);
        }
        else
        {
            StrafeControlMelee();
            float fStrafeTime = pxMyNPC->GetWeaponData(0)->m_fStrafeFireDelay;
            if ((int)pxTargetActor->m_uNumAttackers == 1)
                fStrafeTime = 0.0f;
            else if ((int)pxTargetActor->m_uNumAttackers == 2)
                fStrafeTime *= 0.5f;
            m_fMeleeTimer += fTimeslice;
            if (m_fMeleeTimer > fStrafeTime)
            {
                StrafeAbort();
                m_pxBrain->StandStill();
                SwitchToState(UNSET);
            }
        }
        break;

    default:
        SwitchToState(UNSET);
        break;
    }
}

void Axon_Project_Behaviour_Melee::SwitchToState(unsigned int uState)
{
    if (m_eState == HEADING_TOWARDS_TARGET)
    {
        if (GetChildWithType(this, 1003, false))
            DestroyChildWithType(1003);
    }

    switch (uState)
    {
    case MELEEING:
    {
        float fFiringRate = ((Simp_ServerActor_NPC *)m_pxBrain->m_pxMyServerActor)->GetWeaponData(0)->m_fFireDelay;
        m_fMeleeTimer = Asura_Random::GetFloat(0.5f * fFiringRate, 0.9f * fFiringRate);
        m_pxBrain->StandStill();
        m_pxBrain->m_pxTacticalSystem->m_uFlags &= ~0x80000000;
        break;
    }

    case HEADING_TOWARDS_TARGET:
        if (!s_bHomerOrBartSeenMiniKrusties && m_pxBrain->m_pxMyServerActor &&
            m_pxBrain->m_pxMyServerActor->GetSkinID() == 0x46c68872)    // "Mini_Krusty"
        {
            Simp_ServerEntity_Homer *pxHomer = FindAttractorParent(Simp_ServerEntity_Homer::s_xList, m_uTargetThreatGuid);
            if (!PlayMiniKrustyDialogue(pxHomer))
            {
                Simp_ServerActor_NPC *pxHomerNPC = FindAttractorParent(Simp_ServerActor_NPC::s_xBuddies, m_uTargetThreatGuid);
                if (!PlayMiniKrustyDialogue(pxHomerNPC))
                {
                    Simp_ServerEntity_Bart *pxBart = FindAttractorParent(Simp_ServerEntity_Bart::s_xList, m_uTargetThreatGuid);
                    if (!PlayMiniKrustyDialogue(pxBart))
                    {
                        Simp_ServerActor_NPC *pxBartNPC = FindAttractorParent(Simp_ServerActor_NPC::s_xBuddies, m_uTargetThreatGuid);
                        PlayMiniKrustyDialogue(pxBartNPC);
                    }
                }
            }
        }
        m_pxBrain->m_pxTacticalSystem->m_uFlags |= 0x80000000;
        break;

    case STRAFING:
    {
        m_pxBrain->m_pxTacticalSystem->m_uFlags |= 0x80000000;
        float fStrafeTime = ((Simp_ServerActor_NPC *)m_pxBrain->m_pxMyServerActor)->GetWeaponData(0)->m_fStrafeFireDelay;
        Simp_ServerEntity_Actor *pxTargetActor = Simp_ServerEntity_Actor::FindEntity(m_uTargetThreatGuid);
        if (pxTargetActor)
        {
            if ((int)pxTargetActor->m_uNumAttackers == 1)
                fStrafeTime = 0.0f;
            else if ((int)pxTargetActor->m_uNumAttackers == 2)
                fStrafeTime *= 0.5f;
        }
        m_fMeleeTimer = Asura_Random::GetFloat(0.5f * -fStrafeTime, 0.5f * fStrafeTime);
        break;
    }
    }

    m_eState = (State)uState;
    m_fStateTimer = 0.0f;
}

void Axon_Project_Behaviour_Melee::ResetState()
{
    SwitchToState(UNSET);
    m_bIsAttacking = false;
    m_fMeleeTimer = 0.0f;
    m_bIsFinished = false;
    m_bIsInError = false;
    m_bRecentlySwitchedTarget = false;
    m_fRecentlySwitchedTimer = 0.0f;
}
