// Ranged. Closest seen (else heard, else touched) threat, kept inside the ranged weapon's distance band: too far
// -> get-to child (type 1003), too close -> flee child (type 1001). Aims, and once facing the target with clear
// LOS fires on the weapon's timer. Line blocked -> switch to another seen threat. Strafes between shots when it
// can.
#include "Asura_MemoryManagement_System.h"
#include "Axon_Project_Behaviour_Ranged.h"
#include "Axon_Project_Brain.h"
#include "Axon_Project_Knowledge_System.h"
#include "Axon_Project_Sense_Hearing.h"
#include "Axon_Project_Sense_Touch.h"
#include "Axon_Project_Sense_Vision.h"
#include "Axon_Project_Tactical_System.h"
#include "Axon_Knowledge.h"
#include "Simp_ServerActor_NPC.h"
#include "Simp_LOS.h"
#include "Asura_LOS.h"
#include "Asura_Maths.h"
#include "Asura_Maths_Scalar.h"
#include "Asura_PlatformSqrt.h"
#include "Asura_Guid.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Axon_Project_Behaviour_Ranged::Axon_Project_Behaviour_Ranged(Axon_Project_Brain *pxBrain)
    : Axon_Project_Behaviour_Strafe(pxBrain, 1015), m_eState(UNSET), m_fStateTimer(0.0f), m_fFireTimer(0.0f),
      m_fMinWeaponDistanceSq(0.0f), m_fMaxWeaponDistanceSq(0.0f), m_fRecentlySwitchedTimer(0.0f),
      m_bRecentlySwitchedTarget(false), m_uTargetThreatGuid(ASURA_GUID_UNREGISTERED)
{
}

Axon_Project_Behaviour_Ranged::~Axon_Project_Behaviour_Ranged()
{
}

bool Axon_Project_Behaviour_Ranged::HandleMessage(const Asura_Message *pxMessage)
{
    return false;
}

bool Axon_Project_Behaviour_Ranged::Activate()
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
        m_fMaxWeaponDistanceSq = pxMyNPC->GetWeaponData(3)->m_fMaxDistance * pxMyNPC->GetWeaponData(3)->m_fMaxDistance;
        m_fMinWeaponDistanceSq = pxMyNPC->GetWeaponData(3)->m_fMinDistance * pxMyNPC->GetWeaponData(3)->m_fMinDistance;
        pxMyNPC->m_bAimingRangedWeapon = true;
        m_bRecentlySwitchedTarget = true;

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

void Axon_Project_Behaviour_Ranged::Deactivate()
{
    Simp_ServerActor_NPC *pxMyNPC = (Simp_ServerActor_NPC *)m_pxBrain->m_pxMyServerActor;
    pxMyNPC->m_bUseAimEuler = false;
    pxMyNPC->m_bMobRangedAttackRequested = false;
    if (m_pxBrain->m_bHasMeleeAttack)
        pxMyNPC->m_bAimingRangedWeapon = false;
    m_pxBrain->m_uCurrentTargetGuid = m_uTargetThreatGuid = ASURA_GUID_UNREGISTERED;
    DestroyChildBehaviours(false);
    Axon_Project_Behaviour_Strafe::Deactivate();
}

void Axon_Project_Behaviour_Ranged::Pause()
{
    m_pxBrain->StandStill();
}

// Picks up again only while the brain is active and a threat can be found.
void Axon_Project_Behaviour_Ranged::Unpause()
{
    if (!m_pxBrain->m_bActive || !Activate())
        m_bIsFinished = true;
}

void Axon_Project_Behaviour_Ranged::PerFrameUpdate(const float fTimeslice)
{
    if (m_bIsFinished)
        return;
    StrafePerFrameUpdate(fTimeslice, m_uTargetThreatGuid, false);
}

// Leaves the current state (destroying its movement child) and enters another. Attacking starts with a fresh
// fire timer and the NPC standing still.
inline void Axon_Project_Behaviour_Ranged::SwitchToState(const State eState)
{
    switch (m_eState)
    {
    case HEADING_TOWARDS_TARGET:
        if (GetChildWithType(this, 1003, false))
            DestroyChildWithType(1003);
        break;
    case HEADING_AWAY_FROM_TARGET:
        if (GetChildWithType(this, 1001, false))
            DestroyChildWithType(1001);
        break;
    }

    if (eState == ATTACKING)
    {
        m_fFireTimer = 0.0f;
        m_pxBrain->StandStill();
    }

    m_eState = eState;
    m_fStateTimer = 0.0f;
}

void Axon_Project_Behaviour_Ranged::Update(const float fTimeslice)
{
    if (m_bIsFinished)
        return;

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
    bool bShouldFire = false;
    bool bShouldMoveAway = false;
    bool bShouldMoveCloser = false;
    bool bIsUsingWeapon = pxMyNPC->m_uRangedWeapon != 0;
    bool bIsBlocking = pxMyNPC->m_bIsBlocking;
    float fDistanceSq = (*pxTargetActor->GetPosition() - xOurPosition).MagnitudeSquared();
    if (m_pxBrain->m_bCanMove)
    {
        if (fDistanceSq >= m_fMinWeaponDistanceSq && fDistanceSq <= m_fMaxWeaponDistanceSq)
            bShouldFire = true;
        else if (fDistanceSq > m_fMaxWeaponDistanceSq)
            bShouldMoveCloser = true;
        else if (fDistanceSq < m_fMinWeaponDistanceSq)
            bShouldMoveAway = true;
    }
    else if (fDistanceSq < m_fMaxWeaponDistanceSq)
    {
        bShouldFire = true;
    }
    if (bIsBlocking)
        bShouldFire = false;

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

    Asura_Vector_3 xToTarget = *pxTargetActor->GetPosition();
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

    Simp_ServerActor_NPC *pxNPC = (Simp_ServerActor_NPC *)m_pxBrain->m_pxMyServerActor;
    float fMinWeaponDistance = pxMyNPC->GetWeaponData(3)->m_fMinDistance;
    m_fStateTimer += fTimeslice;

    switch (m_eState)
    {
    case UNSET:
        pxNPC->m_bMobRangedAttackRequested = true;
        if (pxNPC && !pxNPC->IsUsingRangedWeapon())
            break;
        m_pxBrain->StandStill();
        if (bShouldFire)
        {
            SwitchToState(ATTACKING);
        }
        else if (bShouldMoveCloser)
        {
            if (CreateMovementBehaviour(1003, xTargetPosition, m_uTargetThreatGuid, -1.0f))
                SwitchToState(HEADING_TOWARDS_TARGET);
        }
        else if (bShouldMoveAway)
        {
            if (CreateMovementBehaviour(1001, xTargetPosition, m_uTargetThreatGuid, fMinWeaponDistance))
                SwitchToState(HEADING_AWAY_FROM_TARGET);
            else
                SwitchToState(ATTACKING);
        }
        break;

    case HEADING_TOWARDS_TARGET:
        if (bShouldFire)
        {
            SwitchToState(ATTACKING);
        }
        else if (bShouldMoveAway)
        {
            if (CreateMovementBehaviour(1001, xTargetPosition, m_uTargetThreatGuid, fMinWeaponDistance))
                SwitchToState(HEADING_AWAY_FROM_TARGET);
            else
                SwitchToState(UNSET);
        }
        else if (m_pxChild->m_bIsFinished)
        {
            m_pxBrain->StandStill();
            SwitchToState(UNSET);
        }
        else if (m_pxChild->m_bIsInError)
        {
            SwitchToState(UNSET);
        }
        break;

    case HEADING_AWAY_FROM_TARGET:
        if (bShouldFire)
        {
            SwitchToState(ATTACKING);
        }
        else if (bShouldMoveCloser)
        {
            if (CreateMovementBehaviour(1003, xTargetPosition, m_uTargetThreatGuid, -1.0f))
                SwitchToState(HEADING_TOWARDS_TARGET);
            else
                SwitchToState(UNSET);
        }
        else
        {
            float fStrafeTime = pxMyNPC->GetWeaponData(3)->m_fStrafeFireDelay;
            if (m_pxChild->m_bIsFinished)
            {
                m_pxBrain->StandStill();
                SwitchToState(UNSET);
            }
            else if (m_pxChild->m_bIsInError)
            {
                SwitchToState(UNSET);
            }
            else if (m_fStateTimer > fStrafeTime)
            {
            m_pxBrain->m_uCurrentTargetGuid = m_uTargetThreatGuid;
            SwitchToState(FIRING);
            m_pxBrain->StandStill();
            m_pxBrain->m_uCodeAnimFlags &= ~2;
            m_pxBrain->m_uCodeAnimFlags |= 0x2000;
            }
        }
        break;

    case ATTACKING:
    {
        bool bFacingTarget = true;
        bool bCanStrafe = false;
        if (m_pxBrain->m_bCanMove && m_pxBrain->CanStrafe())
            bCanStrafe = true;

        if (!bCanStrafe)
        {
            m_pxBrain->StandStill();
            Asura_Vector_3 xToTarget2D = xTargetPosition - *m_pxBrain->m_pxMyServerActor->GetPosition();
            xToTarget2D.y = 0.0f;
            xToTarget2D.Normalise();
            m_pxBrain->m_pxTacticalSystem->RotateToDirection(xToTarget2D, fTimeslice, 1.0f);
            Asura_Matrix_3x3 xOurOri = *m_pxBrain->m_pxMyServerActor->GetOrientation();
            Asura_Vector_3 xUsFwd(xOurOri.e13, 0.0f, xOurOri.e33);
            float fDot = xUsFwd * xToTarget2D;
            bFacingTarget = fDot >= 0.9f;
        }

        if (bShouldMoveAway)
        {
            if (CreateMovementBehaviour(1001, xTargetPosition, m_uTargetThreatGuid, fMinWeaponDistance))
                SwitchToState(HEADING_AWAY_FROM_TARGET);
            else
                bShouldFire = true;
        }

        if (bShouldFire && bFacingTarget)
        {
            float fFiringRate = pxMyNPC->GetWeaponData(3)->m_fFireDelay;
            m_fFireTimer += fTimeslice;
            m_pxBrain->m_uCodeAnimFlags |= 0x2000;
            if (m_fFireTimer > fFiringRate)
            {
                Asura_Vector_3 xFrom = xOurPosition;
                xFrom.y -= 1.0f;
                Asura_Vector_3 xTo = xTargetPosition;
                xTo.y -= 1.0f;
                Asura_Vector_3 xDirection = xTo - xOurPosition;
                float fRange = xDirection.Normalise();
                Asura_LOS_InputData xInputData;
                xInputData.Initialise(xFrom, xDirection, m_pxBrain->m_uOwnerGuid, fRange);
                const Asura_LOS_OutputData *pxOutputData = Simp_LOS::TestAgainstEverythingExceptActors(&xInputData);
                if (pxOutputData && (pxOutputData->m_bHitEnvironment || pxOutputData->m_uHitEntity))
                {
                    unsigned int uNewTargetGuid = ASURA_GUID_UNREGISTERED;
                    bool bFoundNewTarget;
                    Axon_Knowledge *pxNewThreat =
                        m_pxBrain->m_pxKnowledgeSystem->m_pxProjectVision->GetClosestThreatKnowledge(m_uTargetThreatGuid);
                    if (pxNewThreat)
                    {
                        uNewTargetGuid = pxNewThreat->m_uSourceGuid;
                        bFoundNewTarget = true;
                    }
                    else
                    {
                        bFoundNewTarget = false;
                    }
                    if (bFoundNewTarget)
                    {
                        m_pxBrain->m_uCurrentTargetGuid = m_uTargetThreatGuid = uNewTargetGuid;
                        m_fFireTimer = fFiringRate - 0.5f;
                    }
                    else
                    {
                        m_bIsFinished = true;
                    }
                }
                else
                {
                    m_pxBrain->m_uCurrentTargetGuid = m_uTargetThreatGuid;
                    if (bCanStrafe && StrafeAbort())
                    {
                        m_pxBrain->m_uCodeAnimFlags = 0;
                        m_pxBrain->m_uCodeAnimFlags |= 0x2000;
                    }
                    else
                    {
                        if (bIsUsingWeapon)
                        {
                            m_pxBrain->m_uCodeAnimFlags &= ~0x2000;
                            m_pxBrain->m_uCodeAnimFlags |= 32;
                        }
                        else
                        {
                            pxMyNPC->m_bRangedFireRequested = true;
                        }
                        m_fFireTimer = 0.0f;
                    }
                }
            }
            else if (bCanStrafe)
            {
                StrafeControlRanged(xOurPosition, xTargetPosition, fTimeslice);
            }
        }
        else if (bShouldMoveCloser)
        {
            if (CreateMovementBehaviour(1003, xTargetPosition, m_uTargetThreatGuid, -1.0f))
                SwitchToState(HEADING_TOWARDS_TARGET);
        }
        break;
    }

    case FIRING:
        m_pxBrain->m_uCodeAnimFlags |= 0x2000;
        if (m_fStateTimer >= 1.0f)
        {
            if (bIsUsingWeapon)
            {
                SwitchToState(UNSET);
                m_pxBrain->StandStill();
                m_pxBrain->m_uCodeAnimFlags &= ~2;
                m_pxBrain->m_uCodeAnimFlags |= 32;
            }
            else
            {
                pxMyNPC->m_bRangedFireRequested = true;
            }
        }
        break;

    default:
        SwitchToState(UNSET);
        break;
    }
}

void Axon_Project_Behaviour_Ranged::ResetState()
{
    SwitchToState(UNSET);
    m_fFireTimer = 0.0f;
    m_bIsFinished = false;
    m_bIsInError = false;
    m_bRecentlySwitchedTarget = false;
    m_fRecentlySwitchedTimer = 0.0f;
}
