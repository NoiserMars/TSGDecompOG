// Mob action: a mob member goes to its target, then acts on it. Actor target: attacked once in range (from
// further out for a ranged mob with clear LOS). Destructible object: attacked, built, repaired or waited at, from
// the mob attractor the object gives the member.
// MobGetTo is the get-to behaviour mob members use to reach their targets.
#include "Asura_MemoryManagement_System.h"
#include "Axon_Project_Behaviour_MobAction.h"
#include "Axon_Project_Brain.h"
#include "Axon_Project_Knowledge_System.h"
#include "Axon_Project_Sense_Touch.h"
#include "Axon_Project_Tactical_System.h"
#include "Axon_Project_Route_Manager.h"
#include "Axon_Project_Messages.h"
#include "Axon_Knowledge.h"
#include "Simp_ServerActor_NPC.h"
#include "Simp_ServerEntity_DestructibleObject.h"
#include "Simp_PlayerUpgrades.h"
#include "Asura_AI_Navigation.h"
#include "Asura_Physics_Object.h"
#include "Asura_Physics_MovementQuery.h"
#include "Asura_OBB.h"
#include "Asura_Network.h"
#include "Asura_Random.h"
#include "Asura_LOS.h"
#include "Asura_Maths.h"
#include "Asura_Maths_Scalar.h"
#include "Asura_PlatformSqrt.h"
#include "Asura_Mem.h"
#include "Simp_Messages.h"
#include "Asura_Guid.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Axon_Project_Behaviour_MobAction::Axon_Project_Behaviour_MobAction(Axon_Project_Brain *pxBrain)
    : Axon_Project_Behaviour(pxBrain, 1013), m_eState(UNSET), m_fStateTimer(0.0f), m_uTargetGuid(ASURA_GUID_UNREGISTERED),
      m_fActionTimer(0.0f), m_fRecentlySwitchedTimer(0.0f), m_fLineOfSightTestTimer(0.5f), m_uMobActionFlags(0)
{
}

Axon_Project_Behaviour_MobAction::~Axon_Project_Behaviour_MobAction()
{
}

bool Axon_Project_Behaviour_MobAction::HandleMessage(const Asura_Message *pxMessage)
{
    switch (pxMessage->GetMsgID()) {
    case SIMP_MSGID_CREATE_BEHAVIOUR_WITHGUID: {
        const Axon_Msg_Create_Behaviour_WithGuid *pxData = (const Axon_Msg_Create_Behaviour_WithGuid *)pxMessage->m_pData;
        if (pxData)
            SetTargetGuid(pxData->m_uGuid);
        return true;
    }
    }
    return false;
}

// Heads for the target, or acts on it straight away when the member is already there.
bool Axon_Project_Behaviour_MobAction::Activate()
{
    Asura_Vector_3 xOurPosition = *m_pxBrain->m_pxMyServerActor->GetPosition();
    Asura_Vector_3 xTargetStandPosition = Asura_Maths::ZeroVector3;
    Asura_Vector_3 xTargetMeleePosition = Asura_Maths::ZeroVector3;
    Simp_ServerActor_NPC *pxUs = (Simp_ServerActor_NPC *)m_pxBrain->m_pxMyServerActor;
    float fRange;
    if (pxUs)
        fRange = pxUs->GetWeaponData(0)->m_fMaxDistance * pxUs->GetWeaponData(0)->m_fMaxDistance;
    else
        fRange = Axon_Project_Tactical_System::s_fMeleeRangeSq;

    if (!m_bAttackingNonActor) {
        Simp_ServerEntity_Actor *pxTargetActor = Simp_ServerEntity_Actor::FindEntity(m_uTargetGuid);
        if (!pxTargetActor || !pxTargetActor->IsActive() || pxTargetActor->IsDead() || pxTargetActor->IsDazed() ||
            !pxUs->IsHostileTowards(pxTargetActor->GetAllegiance()))
            return false;
        xTargetMeleePosition = *pxTargetActor->GetPosition();
        xTargetStandPosition = xTargetMeleePosition;
        float fDistance = (xTargetStandPosition - xOurPosition).MagnitudeSquared();
        if (pxUs && pxUs->IsMobRangedAttackRequested()) {
            if (fDistance > pxUs->GetWeaponData(3)->m_fMinDistance * pxUs->GetWeaponData(3)->m_fMinDistance) {
                fRange = pxUs->GetWeaponData(3)->m_fMaxDistance * pxUs->GetWeaponData(3)->m_fMaxDistance;
                pxUs->m_bAimingRangedWeapon = true;
            } else {
                pxUs->m_bMobRangedAttackRequested = false;
                pxUs->m_bAimingRangedWeapon = false;
            }
        }
        if (fDistance <= fRange) {
            SwitchToState(ATTACKING_ACTOR);
            return true;
        }
    } else {
        Simp_ServerEntity_DestructibleObject *pxObject = Simp_ServerEntity_DestructibleObject::FindEntity(m_uTargetGuid);
        if (pxObject) {
        pxUs->m_bMobRangedAttackRequested = false;
        xTargetMeleePosition = *pxObject->GetPosition();
        xTargetStandPosition = xTargetMeleePosition;
        if (pxObject->IsDead())
            return false;
        unsigned int uOurGuid = m_pxBrain->m_uOwnerGuid;
        const Asura_Vector_3 *pxAttractorPos = pxObject->GetMyAttractorPosition(uOurGuid);
        if (!pxAttractorPos) {
            pxObject->AddMobMember(uOurGuid);
            pxAttractorPos = pxObject->GetMyAttractorPosition(uOurGuid);
            if (!pxAttractorPos)
                return false;
        }
        xTargetStandPosition = *pxAttractorPos;
        Asura_Vector_3 xDelta = xTargetStandPosition - xOurPosition;
        float fDistance = xDelta.MagnitudeSquared();
        if (fDistance <= fRange) {
            m_bAtTargetPosition = true;
            switch (pxObject->m_uMobTargetType) {
            case 0: SwitchToState(ATTACKING_OBJECT); break;
            case 1: SwitchToState(BUILDING_OBJECT); break;
            case 3: SwitchToState(REPAIRING_OBJECT); break;
            case 2: SwitchToState(WAIT_AT_OBJECT); break;
            }
            return true;
        }
        } else {
            return false;
        }
    }

    if (CreateGetToBehaviour(xTargetStandPosition, false)) {
        SwitchToState(HEADING_TOWARDS_TARGET);
        return true;
    }
    return false;
}

void Axon_Project_Behaviour_MobAction::Deactivate()
{
    Simp_ServerEntity_DestructibleObject *pxObject = Simp_ServerEntity_DestructibleObject::FindEntity(m_uTargetGuid);
    if (pxObject) {
        pxObject->RemoveMobMember(m_pxBrain->m_uOwnerGuid);
    } else {
        Simp_ServerActor_NPC *pxTarget = Simp_ServerActor_NPC::FindEntity(m_uTargetGuid);
        if (pxTarget) {
            if (pxTarget->m_uMobTargeterCount)
                pxTarget->m_uMobTargeterCount--;
            if (m_eState == ATTACKING_ACTOR && pxTarget->m_uMobActionState2TargeterCount)
                pxTarget->m_uMobActionState2TargeterCount--;
        }
    }
    if (m_uTargetGuid == m_pxBrain->m_uCurrentTargetGuid)
        m_pxBrain->m_uCurrentTargetGuid = ASURA_GUID_UNREGISTERED;
    m_pxBrain->m_bUseAnimMovement = true;

    Simp_ServerActor_NPC *pxUs = (Simp_ServerActor_NPC *)m_pxBrain->m_pxMyServerActor;
    if (pxUs) {
        pxUs->m_bMobAttackRequested = false;
        pxUs->m_bMobBuildRequested = false;
        pxUs->m_bMobWaitRequested = false;
        pxUs->m_bMobRangedAttackRequested = false;
        pxUs->m_bUseAimEuler = false;
        pxUs->m_bAimingRangedWeapon = false;
        if (m_eState >= ATTACKING_ACTOR && m_eState <= REPAIRING_OBJECT)
            pxUs->PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_MOBMEMBER_TASK_COMPLETE);
    }

    Axon_Behaviour *pxChild = GetChild();
    while (pxChild) {
        Axon_Behaviour *pxNext = pxChild->GetSibling();
        UnlinkChild(pxChild);
        m_pxBrain->DestroyBehaviour(pxChild);
        pxChild = pxNext;
    }

    m_eState = UNSET;
    m_fStateTimer = 0.0f;
    m_uTargetGuid = ASURA_GUID_UNREGISTERED;
    m_bAttackingNonActor = false;
    m_pxBrain->m_bMobAttackingNonActor = m_bAttackingNonActor;
    m_fActionTimer = 0.0f;
    m_bAtTargetPosition = false;
}

void Axon_Project_Behaviour_MobAction::Pause()
{
    m_pxBrain->StandStill();
}

void Axon_Project_Behaviour_MobAction::PerFrameUpdate(const float fTimeslice)
{
    if (m_bIsFinished)
        return;

    Asura_Vector_3 xPosOffset(0.0f, -0.1f, 0.0f);
    Asura_Vector_3 xOurPosition = *m_pxBrain->m_pxMyServerActor->GetPosition() + xPosOffset;
    bool bShouldMelee = false;
    Asura_Vector_3 xTargetStandPosition = Asura_Maths::ZeroVector3;
    Asura_Euler_3 xTargetStandOrientation = Asura_Maths::ZeroEuler3;
    Asura_Vector_3 xTargetMeleePosition = Asura_Maths::ZeroVector3;
    Simp_ServerActor_NPC *pxUs = (Simp_ServerActor_NPC *)m_pxBrain->m_pxMyServerActor;
    Simp_ServerEntity_DestructibleObject *pxObject = 0;

    if (!m_bAttackingNonActor) {
        Simp_ServerEntity_Actor *pxTargetActor = Simp_ServerEntity_Actor::FindEntity(m_uTargetGuid);
        if (!pxTargetActor || !pxTargetActor->IsActive() || pxTargetActor->IsDead() || pxTargetActor->IsDazed()) {
            m_bIsFinished = true;
            return;
        }
        xTargetMeleePosition = *pxTargetActor->GetPosition();
        xTargetStandPosition = xTargetMeleePosition;
        float fDistance = (xTargetStandPosition - xOurPosition).MagnitudeSquared();
        float fRange = pxUs->GetWeaponData(0)->m_fMaxDistance * pxUs->GetWeaponData(0)->m_fMaxDistance;
        bool bRanged = false;
        if (fDistance > pxUs->GetWeaponData(3)->m_fMinDistance * pxUs->GetWeaponData(3)->m_fMinDistance &&
            Simp_PlayerUpgrades::GetMargeMobLevel() == 2)
            bRanged = true;
        pxUs->m_bMobRangedAttackRequested = bRanged;
        if (pxUs && pxUs->IsMobRangedAttackRequested()) {
            if (fDistance > pxUs->GetWeaponData(3)->m_fMinDistance * pxUs->GetWeaponData(3)->m_fMinDistance) {
                m_fLineOfSightTestTimer += fTimeslice;
                if (m_fLineOfSightTestTimer >= 0.5f) {
                    m_fLineOfSightTestTimer = 0.0f;
                    Asura_Vector_3 xFrom = xOurPosition;
                    xFrom.y -= 1.5f;
                    Asura_Vector_3 xTo = xTargetStandPosition;
                    xTo.y -= 1.5f;
                    Asura_Vector_3 xDirection = xTo - xOurPosition;
                    float fLength = xDirection.Normalise();
                    Asura_LOS_InputData xInputData;
                    xInputData.Initialise(xFrom, xDirection, m_pxBrain->m_uOwnerGuid, fLength);
                    const Asura_LOS_OutputData *pxOutputData = Asura_LOS::TestAgainstEnvironment(&xInputData);
                    if (pxOutputData && pxOutputData->m_bHitEnvironment)
                        m_bClearLineOfSightToTarget = false;
                    else
                        m_bClearLineOfSightToTarget = true;
                }
                if (m_bClearLineOfSightToTarget) {
                    float fMaxDistance = pxUs->GetWeaponData(3)->m_fMaxDistance;
                    float fMaxDistanceSq = fMaxDistance * fMaxDistance;
                    fRange = fMaxDistanceSq;
                    Asura_Vector_3 xToTarget = xTargetStandPosition;
                    xToTarget -= xOurPosition;
                    if (xToTarget.x != 0.0f || xToTarget.y != 0.0f || xToTarget.z != 0.0f) {
                        Asura_Euler_3 xEuler;
                        float fHeading = Asura_Maths::ArcTangent(xToTarget.x, xToTarget.z);
                        xEuler.x = -Asura_Maths::ArcTangent(xToTarget.y,
                            AsuraPlatformSqrt(xToTarget.x * xToTarget.x + xToTarget.z * xToTarget.z));
                        xEuler.y = fHeading - m_pxBrain->m_pxMyServerActor->GetOrientation()->Heading();
                        xEuler.z = 0.0f;
                        pxUs->SetAimEuler(xEuler);
                        pxUs->m_bUseAimEuler = true;
                    }
                } else {
                    pxUs->m_bMobRangedAttackRequested = false;
                }
            } else {
                pxUs->m_bMobRangedAttackRequested = false;
            }
        }
        if (fDistance <= fRange) {
            bShouldMelee = true;
            SwitchToState(ATTACKING_ACTOR);
        } else if (Simp_PlayerUpgrades::GetMargeMobLevel() == 2 &&
                   fDistance > pxUs->GetWeaponData(3)->m_fMinDistance * pxUs->GetWeaponData(3)->m_fMinDistance &&
                   m_bClearLineOfSightToTarget) {
            pxUs->m_bMobRangedAttackRequested = true;
        }
    } else {
        pxObject = Simp_ServerEntity_DestructibleObject::FindEntity(m_uTargetGuid);
        if (pxObject) {
        if (m_eState == REPAIRING_OBJECT && pxObject->m_fHealth >= pxObject->GetInitialHealth()) {
            m_bIsFinished = true;
            return;
        }
        xTargetMeleePosition = *pxObject->GetPosition();
        xTargetStandPosition = xTargetMeleePosition;
        if (pxObject->IsDead()) {
            m_bIsFinished = true;
            return;
        }
        unsigned int uOurGuid = m_pxBrain->m_uOwnerGuid;
        const Asura_Vector_3 *pxAttractorPos = pxObject->GetMyAttractorPosition(uOurGuid);
        const Asura_Euler_3 *pxAttractorOri = pxObject->GetMyAttractorOrientation(uOurGuid);
        if (!pxAttractorPos) {
            pxObject->AddMobMember(uOurGuid);
            pxAttractorPos = pxObject->GetMyAttractorPosition(uOurGuid);
            pxAttractorOri = pxObject->GetMyAttractorOrientation(uOurGuid);
            if (!pxAttractorPos) {
                m_bIsFinished = true;
                return;
            }
        }
        xTargetStandPosition = *pxAttractorPos;
        xTargetStandOrientation = *pxAttractorOri;
        if (m_pxChild && m_pxChild->m_bIsFinished) {
            m_bAtTargetPosition = true;
            switch (pxObject->m_uMobTargetType) {
            case 0:
                bShouldMelee = true;
                SwitchToState(ATTACKING_OBJECT);
                break;
            case 1:
                bShouldMelee = true;
                SwitchToState(BUILDING_OBJECT);
                break;
            case 3:
                bShouldMelee = true;
                SwitchToState(REPAIRING_OBJECT);
                break;
            case 2:
                bShouldMelee = false;
                SwitchToState(WAIT_AT_OBJECT);
                break;
            }
        } else if (m_pxChild && m_pxChild->m_bIsInError) {
            m_bAtTargetPosition = false;
            SwitchToState(UNSET);
        }
        if (m_eState >= ATTACKING_OBJECT && m_eState <= WAIT_AT_OBJECT) {
            Asura_Vector_3 xDelta = xTargetStandPosition - xOurPosition;
            xDelta.y = 0.0f;
            if (xDelta.MagnitudeSquared() >= Axon_Project_Tactical_System::s_fMobReaquireRangeSq) {
                m_bAtTargetPosition = false;
                SwitchToState(UNSET);
            }
        }
        } else {
            m_bIsFinished = true;
            return;
        }
    }

    if (pxObject)
        pxObject->UpdateMobMemberStatus(m_pxBrain->m_uOwnerGuid, m_bAtTargetPosition);

    if (m_bRecentlySwitchedTarget) {
        m_fRecentlySwitchedTimer += fTimeslice;
        if (m_fRecentlySwitchedTimer >= Axon_Project_Tactical_System::s_fSwitchTargetTime)
            m_bRecentlySwitchedTarget = false;
    }
    if (!m_bRecentlySwitchedTarget)
        CheckTouchKnowledge();

    m_fStateTimer += fTimeslice;

    switch (m_eState) {
    case UNSET:
        if (CreateGetToBehaviour(xTargetStandPosition, true)) {
            SwitchToState(HEADING_TOWARDS_TARGET);
            m_bIsInError = false;
        } else {
            m_bIsInError = true;
        }
        break;
    case WAIT_AT_OBJECT:
        m_pxBrain->SetLinVelocity(Asura_Maths::ZeroVector3);
        m_pxBrain->m_uCodeAnimFlags |= 0x10;
        if (pxObject)
            m_bIsFinished = pxObject->m_bRecallAllMobMembers;
        break;
    case HEADING_TOWARDS_TARGET: {
        if (!m_bAttackingNonActor) {
            Simp_ServerActor_NPC *pxTarget = Simp_ServerActor_NPC::FindEntity(m_uTargetGuid);
            if (!pxTarget || pxTarget->m_uMobActionState2TargeterCount >= 4) {
                m_bIsFinished = true;
                return;
            }
        }
        Axon_Behaviour *pxGetToBehaviour = GetChildWithType(this, 1003, false);
        if (pxGetToBehaviour) {
            if (pxGetToBehaviour->m_bIsFinished || pxGetToBehaviour->m_bIsInError) {
                m_pxBrain->StandStill();
                SwitchToState(UNSET);
            }
        } else {
            SwitchToState(UNSET);
        }
        break;
    }
    case ATTACKING_ACTOR: {
        m_pxBrain->SetLinVelocity(Asura_Maths::ZeroVector3);
        Asura_Vector_3 xToTarget2D = xTargetMeleePosition - *m_pxBrain->m_pxMyServerActor->GetPosition();
        xToTarget2D.y = 0.0f;
        xToTarget2D.Normalise();
        m_pxBrain->m_pxTacticalSystem->RotateToDirection(xToTarget2D, fTimeslice, 1.0f);
        if (bShouldMelee) {
            float fPauseTime = Axon_Project_Tactical_System::s_fMobMeleePauseTime;
            m_fActionTimer += fTimeslice;
            m_pxBrain->m_uCodeAnimFlags |= 0x10;
            Simp_ServerActor_NPC *pxAttacker = (Simp_ServerActor_NPC *)m_pxBrain->m_pxMyServerActor;
            if (pxAttacker && pxAttacker->m_bMobRangedAttackRequested)
                fPauseTime = Axon_Project_Tactical_System::s_fMobRangedPauseTime;
            if (m_fActionTimer > fPauseTime) {
                m_pxBrain->m_uCodeAnimFlags &= ~0x10;
                m_pxBrain->m_uCodeAnimFlags |= 0x20;
                m_fActionTimer = 0.0f;
            }
        } else {
            SwitchToState(UNSET);
        }
        break;
    }
    case ATTACKING_OBJECT: {
        m_pxBrain->SetLinVelocity(Asura_Maths::ZeroVector3);
        m_pxBrain->m_pxTacticalSystem->RotateToOrientation(xTargetStandOrientation, fTimeslice, 1.0f);
        pxUs->m_bMobRangedAttackRequested = false;
        Asura_Matrix_3x3 xOrientation;
        xTargetStandOrientation.ToMatrix(xOrientation);
        if (m_pxBrain->m_pxMyServerActor->GetOrientation()->ApproximatelyEquals(xOrientation, 0.000001f)) {
            if (m_bAtTargetPosition) {
                m_fActionTimer += fTimeslice;
                if (m_fActionTimer > Axon_Project_Tactical_System::s_fMobBuildRepairPauseTime) {
                    m_pxBrain->m_uCodeAnimFlags &= ~0x10;
                    m_pxBrain->m_uCodeAnimFlags |= 0x20;
                    m_fActionTimer = 0.0f;
                } else {
                    m_pxBrain->m_uCodeAnimFlags &= ~0x20;
                    m_pxBrain->m_uCodeAnimFlags |= 0x10;
                }
            } else {
                SwitchToState(UNSET);
            }
        } else {
            m_pxBrain->m_uCodeAnimFlags |= 0x10;
        }
        break;
    }
    case BUILDING_OBJECT:
    case REPAIRING_OBJECT: {
        m_pxBrain->SetLinVelocity(Asura_Maths::ZeroVector3);
        m_pxBrain->m_pxTacticalSystem->RotateToOrientation(xTargetStandOrientation, fTimeslice, 1.0f);
        pxUs->m_bMobRangedAttackRequested = false;
        Asura_Matrix_3x3 xOrientation;
        xTargetStandOrientation.ToMatrix(xOrientation);
        if (m_pxBrain->m_pxMyServerActor->GetOrientation()->ApproximatelyEquals(xOrientation, 0.000001f)) {
            if (m_bAtTargetPosition) {
                m_fActionTimer += fTimeslice;
                if (m_fActionTimer > Axon_Project_Tactical_System::s_fMobBuildRepairPauseTime) {
                    m_pxBrain->m_uCodeAnimFlags &= ~0x10;
                    m_pxBrain->m_uCodeAnimFlags |= 0x40;
                    m_fActionTimer = 0.0f;
                } else {
                    m_pxBrain->m_uCodeAnimFlags &= ~0x40;
                    m_pxBrain->m_uCodeAnimFlags |= 0x10;
                }
            } else {
                SwitchToState(UNSET);
            }
        } else {
            m_pxBrain->m_uCodeAnimFlags |= 0x10;
        }
        break;
    }
    default:
        SwitchToState(UNSET);
        break;
    }
}

#pragma auto_inline off
void Axon_Project_Behaviour_MobAction::CheckTouchKnowledge()
{
    Axon_Project_Sense_Touch *pxTouch = m_pxBrain->m_pxKnowledgeSystem->m_pxProjectTouch;
    if (m_eState == ATTACKING_ACTOR && pxTouch->GetThreatKnowledgeOnGuid(m_uTargetGuid))
        return;
    Axon_Knowledge *pxTouchKnowledge = pxTouch->GetClosestThreatKnowledge();
    if (pxTouchKnowledge) {
        ResetState();
        SetTargetGuid(pxTouchKnowledge->m_uSourceGuid);
        bool bRanged = false;
        Simp_ServerActor_NPC *pxUs = (Simp_ServerActor_NPC *)m_pxBrain->m_pxMyServerActor;
        if (pxTouchKnowledge->m_fDistance * pxTouchKnowledge->m_fDistance >
                pxUs->GetWeaponData(3)->m_fMinDistance * pxUs->GetWeaponData(3)->m_fMinDistance &&
            Simp_PlayerUpgrades::GetMargeMobLevel() == 2)
            bRanged = true;
        pxUs->m_bMobRangedAttackRequested = bRanged;
    }
}

#pragma auto_inline reset

bool Axon_Project_Behaviour_MobAction::CreateGetToBehaviour(const Asura_Vector_3 &xPosition, bool bCallActivate)
{
    Asura_Message *pxCreateMessage =
        Asura_Network::CreateMessage(SIMP_MSGID_CREATE_MOVEMENT_BEHAVIOUR, sizeof(Axon_Msg_Create_Movement_Behaviour), 0, 0);
    if (pxCreateMessage) {
        Axon_Msg_Create_Movement_Behaviour *pxData = (Axon_Msg_Create_Movement_Behaviour *)pxCreateMessage->m_pData;
        if (pxData) {
            pxData->m_uAllFlags = 0;
            pxData->m_xPosition = xPosition;
            pxData->m_uTargetGuid = m_uTargetGuid;
            pxData->m_bStopAtEnd = true;
            pxData->m_fRange = Axon_Project_Tactical_System::s_fDefaultReachedTargetRange;
        }
    }
    Axon_Behaviour *pxNewBehaviour = m_pxBrain->CreateBehaviour(1017, pxCreateMessage);
    Asura_Network::DestroyMessage(pxCreateMessage);
    if (!pxNewBehaviour)
        return false;
    if (bCallActivate && !pxNewBehaviour->DoActivate()) {
        Axon_Behaviour *pxBehaviourToDestroy = pxNewBehaviour;
        m_pxBrain->DestroyBehaviour(pxBehaviourToDestroy);
    } else {
        LinkChild(pxNewBehaviour);
        return true;
    }
    return false;
}

void Axon_Project_Behaviour_MobAction::SwitchToState(unsigned int uState)
{
    State eNewState = (State)uState;
    if (m_eState == eNewState)
        return;

    switch (m_eState) {
    case ATTACKING_ACTOR: {
        Simp_ServerActor_NPC *pxTarget = Simp_ServerActor_NPC::FindEntity(m_uTargetGuid);
        if (pxTarget && pxTarget->m_uMobActionState2TargeterCount)
            pxTarget->m_uMobActionState2TargeterCount--;
        break;
    }
    case HEADING_TOWARDS_TARGET:
        m_pxBrain->StandStill();
        DestroyChildWithType(1003);
        break;
    }

    switch (eNewState) {
    case ATTACKING_ACTOR: {
        Simp_ServerActor_NPC *pxTarget = Simp_ServerActor_NPC::FindEntity(m_uTargetGuid);
        if (pxTarget)
            pxTarget->m_uMobActionState2TargeterCount++;
    }
    case ATTACKING_OBJECT:
    case BUILDING_OBJECT:
    case REPAIRING_OBJECT:
    case WAIT_AT_OBJECT: {
        m_fActionTimer = Asura_Random::GetFloat(0.0f, Axon_Project_Tactical_System::s_fMobMeleePauseTime);
        m_pxBrain->m_bUseAnimMovement = false;
        m_pxBrain->m_uCodeAnimFlags = 0;
        Simp_ServerActor_NPC *pxUs = (Simp_ServerActor_NPC *)m_pxBrain->m_pxMyServerActor;
        if (pxUs) {
            switch (uState) {
            case BUILDING_OBJECT:
            case REPAIRING_OBJECT:
                pxUs->PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_MOBMEMBER_CURRENTLY_BUILDING_OBJECT);
                pxUs->m_bMobAttackRequested = true;
                pxUs->m_bMobBuildRequested = true;
                break;
            case ATTACKING_OBJECT:
                pxUs->PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_MOBMEMBER_CURRENTLY_DESTROYING_OBJECT);
                pxUs->m_bMobAttackRequested = true;
                break;
            case ATTACKING_ACTOR:
                pxUs->PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_MOBMEMBER_CURRENTLY_ATTACKING_ENEMY);
                pxUs->m_bMobAttackRequested = true;
                break;
            case WAIT_AT_OBJECT:
                pxUs->PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_MOBMEMBER_CURRENTLY_WAITING);
                pxUs->m_bMobWaitRequested = true;
                break;
            }
        }
        m_eState = eNewState;
        m_fStateTimer = 0.0f;
        break;
    }
    default: {
        Simp_ServerActor_NPC *pxUs = (Simp_ServerActor_NPC *)m_pxBrain->m_pxMyServerActor;
        if (pxUs) {
            pxUs->m_bMobAttackRequested = false;
            pxUs->m_bMobBuildRequested = false;
            pxUs->m_bMobWaitRequested = false;
        }
        m_pxBrain->m_bUseAnimMovement = true;
        m_eState = eNewState;
        m_fStateTimer = 0.0f;
        m_bAtTargetPosition = false;
        break;
    }
    }
}

void Axon_Project_Behaviour_MobAction::SetTargetGuid(const unsigned int uTargetGuid)
{
    m_uTargetGuid = uTargetGuid;
    Simp_ServerActor_NPC *pxActor = Simp_ServerActor_NPC::FindEntity(uTargetGuid);
    if (pxActor) {
        if (!pxActor->IsDead() && pxActor->IsActive() && !pxActor->IsDazed()) {
            m_bAttackingNonActor = false;
            m_pxBrain->m_bMobAttackingNonActor = m_bAttackingNonActor;
            m_pxBrain->m_uCurrentTargetGuid = m_uTargetGuid;
            m_bRecentlySwitchedTarget = true;
        }
        pxActor->m_uMobTargeterCount++;
    } else {
        Simp_ServerEntity_DestructibleObject *pxObject = Simp_ServerEntity_DestructibleObject::FindEntity(uTargetGuid);
        if (pxObject && !pxObject->IsDead()) {
            m_bAttackingNonActor = true;
            m_pxBrain->m_bMobAttackingNonActor = m_bAttackingNonActor;
            m_pxBrain->m_uCurrentTargetGuid = m_uTargetGuid;
        } else {
            if (!pxActor && !pxObject)
                m_bIsInError = true;
            m_bIsFinished = true;
        }
    }
}

void Axon_Project_Behaviour_MobAction::ResetState()
{
    SwitchToState(UNSET);
    Simp_ServerEntity_DestructibleObject *pxObject = Simp_ServerEntity_DestructibleObject::FindEntity(m_uTargetGuid);
    if (pxObject)
        pxObject->RemoveMobMember(m_pxBrain->m_uOwnerGuid);
    if (m_uTargetGuid == m_pxBrain->m_uCurrentTargetGuid)
        m_pxBrain->m_uCurrentTargetGuid = ASURA_GUID_UNREGISTERED;
    if (m_uTargetGuid != ASURA_GUID_UNREGISTERED) {
        Simp_ServerActor_NPC *pxTarget = Simp_ServerActor_NPC::FindEntity(m_uTargetGuid);
        if (pxTarget && pxTarget->m_uMobTargeterCount)
            pxTarget->m_uMobTargeterCount--;
    }
    m_uTargetGuid = ASURA_GUID_UNREGISTERED;
    m_bRecentlySwitchedTarget = false;
    m_fRecentlySwitchedTimer = 0.0f;
}

Axon_Project_Behaviour_MobGetTo::Axon_Project_Behaviour_MobGetTo(Axon_Project_Brain *pxBrain)
    : Axon_Project_Behaviour_Shared_GetToPosition(pxBrain)
{
}

Axon_Project_Behaviour_MobGetTo::~Axon_Project_Behaviour_MobGetTo()
{
}

bool Axon_Project_Behaviour_MobGetTo::Activate()
{
    if (!Axon_Project_Behaviour_Shared_GetToPosition::Activate())
        return false;
    ((Simp_ServerActor_NPC *)m_pxBrain->m_pxMyServerActor)->m_bMobHeadingToMobAttractor = true;
    return true;
}

void Axon_Project_Behaviour_MobGetTo::Deactivate()
{
    Axon_Project_Behaviour_Shared_GetToPosition::Deactivate();
    ((Simp_ServerActor_NPC *)m_pxBrain->m_pxMyServerActor)->m_bMobHeadingToMobAttractor = false;
}

// Route plan: member's current waypoint -> destination's waypoint. If the member's box doesn't fit that one (or
// it's a ladder waypoint), ends at the first connected waypoint it fits.
bool Axon_Project_Behaviour_MobGetTo::SetRoute()
{
    unsigned short *pxMemory = (unsigned short *)Axon_Project_Route_Manager::s_pxPreAllocatedRouteBuffer;
    if (!pxMemory)
        return false;

    Asura_Vector_3 xOurVelocity = Asura_Maths::ZeroVector3;
    m_pxBrain->GetActorVelocity(xOurVelocity);
    ResetRouteFollowingParameters(xOurVelocity.MagnitudeSquared() < 0.01f);
    m_eState = BEGINNING_ROUTE;
    unsigned short usDestWaypoint =
        Asura_AI_Navigation_System::s_xHandler.FindWaypointNearestTo(m_xFinalDestination, 251, false, true, true);
    const Asura_Vector_3 &xOurPosition = *m_pxBrain->m_pxMyServerActor->GetPosition();
    bool bRangedRoute;
    Asura_Physics_Object *pxActorPhysicsObject = m_pxBrain->m_pxMyServerActor->m_pxDynamicObject;
    Axon_Project_Route_Manager::UpdateCurrentWaypoint(xOurPosition, m_usCurrentWaypoint);
    const Asura_AI_NavVertex *pxCurrentWaypoint =
        Asura_AI_Navigation_System::s_xHandler.GetWaypoint(m_usCurrentWaypoint);
    if (!pxCurrentWaypoint)
        return false;
    if ((pxCurrentWaypoint->m_xPosition - xOurPosition).MagnitudeSquared() >= Axon_Project_Tactical_System::s_fTooFarFromWaypointsSq)
        return false;

    bool bDoRouteSearch =
        !Asura_AI_Navigation_System::s_xHandler.IsPositionInWaypoint(m_xFinalDestination, m_usCurrentWaypoint);
    if (!bDoRouteSearch && m_pxBrain->m_bMobAttackingNonActor) {
        Asura_Vector_3 xToDest = m_xFinalDestination - xOurPosition;
        Asura_OBB xOBB(pxActorPhysicsObject->GetCollisionObject()->GetBoundingBox());
        Asura_AVector3 xFromPosition(xOurPosition + Asura_Vector_3(0.0f, -xOBB.GetHalfExtentY(), 0.0f));
        Asura_AVector3 xPositionOffset(xToDest);
        Asura_Physics_MovementQuery xMQInput(xFromPosition, xPositionOffset, xOBB,
            Asura_Physics_MovementQuery::ASURA_PMQCP_OBB, pxActorPhysicsObject->GetFlagsOfPolysToIgnore(), false,
            true, true, false, true, false, 0xFFFFFFFF, 0xFFFFFFFF);
        xMQInput.SetHandleToIgnore(m_pxBrain->m_pxMyServerActor->GetPhysicsObjectHandle());
        Asura_Physics_MovementQuery_Results xResults(xMQInput);
        Asura_AVector3 xToPosition(m_xFinalDestination + Asura_Vector_3(0.0f, -xOBB.GetHalfExtentY(), 0.0f));
        if (!xResults.GetEndPosition().ApproximatelyEquals(xToPosition, 0.2f))
            bDoRouteSearch = true;
    }

    if (!bDoRouteSearch) {
        if (m_pxRouteMemory) {
            Axon_Project_Route_Manager::DeallocateMemory(m_pxRouteMemory);
            m_pxRouteMemory = 0;
        }
        m_iRoutePositionIndex = 0;
        m_iRouteLength = 1;
        m_usDestWaypoint = usDestWaypoint;
        m_usStartWaypoint =
            Asura_AI_Navigation_System::s_xHandler.FindWaypointNearestTo(xOurPosition, 251, false, true, true);
        int iSizeAllocated = 0;
        m_pxRouteMemory = (unsigned short *)Axon_Project_Route_Manager::AllocateMemory(m_iRouteLength, iSizeAllocated);
        if (!m_pxRouteMemory)
            return false;
        m_pxRouteMemory[0] = m_usDestWaypoint;
        return true;
    }

    Asura_AI_NavVertex *pxDestWaypoint = (Asura_AI_NavVertex *)Asura_AI_Navigation_System::s_xHandler.GetWaypoint(usDestWaypoint);
    Asura_AI_NavVertex *pxWaypointToPathfindTo = (Asura_AI_NavVertex *)Asura_AI_Navigation_System::s_xHandler.GetWaypoint(usDestWaypoint);
    unsigned int uNumConnections = pxDestWaypoint->m_ucNumConnections;
    unsigned int uConnectionIndex = 0;
    unsigned int uWaypointToPathfindToIndex = usDestWaypoint;
    bool bWaypointInvalid = m_pxBrain->m_bMobAttackingNonActor;
    Simp_ServerActor_NPC *pxUs = (Simp_ServerActor_NPC *)m_pxBrain->m_pxMyServerActor;
    bRangedRoute = false;
    bool bRangedMob = Simp_PlayerUpgrades::GetMargeMobLevel() == 2 && m_pxBrain->m_bMobAttackingNonActor == 0;
    if (bRangedMob) {
        bool bRanged = false;
        if (!pxUs || pxUs->m_bMobRangedAttackRequested)
            bRanged = true;
        if (bRanged)
            bRangedRoute = true;
    }
    while (!bRangedRoute && ((pxWaypointToPathfindTo->m_usFlags & 0x400) || bWaypointInvalid)) {
        bWaypointInvalid = false;
        if (uConnectionIndex == uNumConnections)
            return false;
        uWaypointToPathfindToIndex = pxDestWaypoint->m_pxConnections[uConnectionIndex++].m_usIndex;
        pxWaypointToPathfindTo = Asura_AI_Navigation_System::s_xHandler.GetWaypoint(uWaypointToPathfindToIndex);
        Asura_Vector_3 xToDest = m_xFinalDestination - pxWaypointToPathfindTo->m_xPosition;
        Asura_OBB xOBB(pxActorPhysicsObject->GetCollisionObject()->GetBoundingBox());
        Asura_AVector3 xFromPosition(pxWaypointToPathfindTo->m_xPosition + Asura_Vector_3(0.0f, -xOBB.GetHalfExtentY(), 0.0f));
        Asura_AVector3 xPositionOffset(xToDest);
        Asura_Physics_MovementQuery xMQInput(xFromPosition, xPositionOffset, xOBB,
            Asura_Physics_MovementQuery::ASURA_PMQCP_OBB, pxActorPhysicsObject->GetFlagsOfPolysToIgnore(), false,
            true, true, false, true, false, 0xFFFFFFFF, 0xFFFFFFFF);
        xMQInput.SetHandleToIgnore(m_pxBrain->m_pxMyServerActor->GetPhysicsObjectHandle());
        Asura_Physics_MovementQuery_Results xResults(xMQInput);
        Asura_AVector3 xToPosition(m_xFinalDestination + Asura_Vector_3(0.0f, -xOBB.GetHalfExtentY(), 0.0f));
        if (!xResults.GetEndPosition().ApproximatelyEquals(xToPosition, 0.2f))
            bWaypointInvalid = true;
    }

    if (uWaypointToPathfindToIndex == m_usCurrentWaypoint) {
        if (m_pxRouteMemory) {
            Axon_Project_Route_Manager::DeallocateMemory(m_pxRouteMemory);
            m_pxRouteMemory = 0;
        }
        m_iRoutePositionIndex = 0;
        m_iRouteLength = 1;
        m_usDestWaypoint = uWaypointToPathfindToIndex;
        m_usStartWaypoint =
            Asura_AI_Navigation_System::s_xHandler.FindWaypointNearestTo(xOurPosition, 251, false, true, true);
        int iSizeAllocated = 0;
        m_pxRouteMemory = (unsigned short *)Axon_Project_Route_Manager::AllocateMemory(m_iRouteLength, iSizeAllocated);
        if (!m_pxRouteMemory)
            return false;
        m_pxRouteMemory[0] = m_usDestWaypoint;
        return true;
    }

    m_usDestWaypoint = uWaypointToPathfindToIndex;
    m_usStartWaypoint = Asura_AI_Navigation_System::s_xHandler.FindWaypointNearestTo(xOurPosition, 251, false, true, true);
    m_iRoutePositionIndex = 0;
    Asura_AI_NavVertex *pxOurCurrentWaypoint = (Asura_AI_NavVertex *)Asura_AI_Navigation_System::s_xHandler.GetWaypoint(m_usStartWaypoint);
    Asura_AI_NavVertex *pxOurStartWaypoint = (Asura_AI_NavVertex *)Asura_AI_Navigation_System::s_xHandler.GetWaypoint(m_usStartWaypoint);
    uNumConnections = pxOurStartWaypoint->m_ucNumConnections;
    uConnectionIndex = 0;
    bool bModifiedStartingWaypoint = false;
    bWaypointInvalid = false;
    while ((pxOurStartWaypoint->m_usFlags & 0x400) || bWaypointInvalid) {
        bWaypointInvalid = false;
        bModifiedStartingWaypoint = true;
        if (uConnectionIndex == uNumConnections)
            return false;
        m_usStartWaypoint = pxOurCurrentWaypoint->m_pxConnections[uConnectionIndex++].m_usIndex;
        pxOurStartWaypoint = Asura_AI_Navigation_System::s_xHandler.GetWaypoint(m_usStartWaypoint);
        Asura_Vector_3 xToWaypoint = pxOurStartWaypoint->m_xPosition - xOurPosition;
        Asura_OBB xOBB(pxActorPhysicsObject->GetCollisionObject()->GetBoundingBox());
        Asura_AVector3 xFromPosition(xOurPosition + Asura_Vector_3(0.0f, -xOBB.GetHalfExtentY(), 0.0f));
        Asura_AVector3 xPositionOffset(xToWaypoint);
        Asura_Physics_MovementQuery xMQInput(xFromPosition, xPositionOffset, xOBB,
            Asura_Physics_MovementQuery::ASURA_PMQCP_OBB, pxActorPhysicsObject->GetFlagsOfPolysToIgnore(), false,
            true, true, false, true, false, 0xFFFFFFFF, 0xFFFFFFFF);
        xMQInput.SetHandleToIgnore(m_pxBrain->m_pxMyServerActor->GetPhysicsObjectHandle());
        Asura_Physics_MovementQuery_Results xResults(xMQInput);
        Asura_AVector3 xToPosition(pxOurStartWaypoint->m_xPosition + Asura_Vector_3(0.0f, -xOBB.GetHalfExtentY(), 0.0f));
        if (!xResults.GetEndPosition().ApproximatelyEquals(xToPosition, 0.2f))
            bWaypointInvalid = true;
    }

    unsigned int uPathFindingFlags = 0;
    m_pxBrain->SetPathFindingFlags(uPathFindingFlags);
    Axon_Project_Route_Manager::SetRouteDestination(m_usDestWaypoint);
    if (bRangedRoute) {
        Simp_ServerActor_NPC *pxShooter = (Simp_ServerActor_NPC *)m_pxBrain->m_pxMyServerActor;
        Axon_Project_Route_Manager::SetThreatPositionAndRequiredRange(m_xFinalDestination, 0.0f);
        float fRange = pxShooter->GetWeaponData(3)->m_fMaxDistance;
        fRange -= 1.0f;
        Axon_Project_Route_Manager::SetMobRequiredRangeSq(fRange * fRange);
        Asura_AI_Navigation_System::s_xHandler.FindRouteCustom(pxMemory, m_iRouteLength,
            Axon_Project_Route_Manager::s_iLargestRouteLength, m_usStartWaypoint, m_usDestWaypoint, uPathFindingFlags,
            Axon_Project_Route_Manager::GoalCostEstimateFunction, Asura_AI_Navigation_System::DefaultTraversalCostFunction,
            Axon_Project_Route_Manager::MobRangedGoalAchievedFunction, Axon_Project_Route_Manager::LinkFlagsTestFunction);
    } else {
        Asura_AI_Navigation_System::s_xHandler.FindRouteCustom(pxMemory, m_iRouteLength,
            Axon_Project_Route_Manager::s_iLargestRouteLength, m_usStartWaypoint, m_usDestWaypoint, uPathFindingFlags,
            Axon_Project_Route_Manager::GoalCostEstimateFunction, Asura_AI_Navigation_System::DefaultTraversalCostFunction,
            Axon_Project_Route_Manager::GoalAchievedFunction, Axon_Project_Route_Manager::LinkFlagsTestFunction);
    }
    Axon_Project_Route_Manager::ResetRouteDestination();
    Axon_Project_Route_Manager::RemoveRedundantWaypointsFromRoute(pxMemory, m_iRouteLength);

    if (bModifiedStartingWaypoint && m_iRouteLength > 0) {
        for (int i = m_iRouteLength - 1; i >= 0; i--)
            pxMemory[i + 1] = pxMemory[i];
        m_usStartWaypoint =
            Asura_AI_Navigation_System::s_xHandler.FindWaypointNearestTo(xOurPosition, 251, false, true, true);
        pxMemory[0] = m_usStartWaypoint;
        m_iRouteLength++;
    }

    if (m_iRouteLength > 0) {
        int iSizeAllocated = 0;
        if (m_pxRouteMemory) {
            Axon_Project_Route_Manager::DeallocateMemory(m_pxRouteMemory);
            m_pxRouteMemory = 0;
        }
        m_pxRouteMemory = (unsigned short *)Axon_Project_Route_Manager::AllocateMemory(m_iRouteLength, iSizeAllocated);
        if (!m_pxRouteMemory)
            return false;
        Asura_Mem::Platform_Copy(m_pxRouteMemory, pxMemory, iSizeAllocated);
        if (bRangedRoute)
            m_xFinalDestination =
                Asura_AI_Navigation_System::s_xHandler.GetWaypoint(m_pxRouteMemory[m_iRouteLength - 1])->m_xPosition;
        return true;
    }
    return false;
}

// Refreshes the route when the destination has moved behind the member.
void Axon_Project_Behaviour_MobGetTo::Update(const float fTimeslice)
{
    if (!m_pxBrain->m_bCanMove)
        return;
    if (m_bIsInError || m_bIsFinished || m_iRouteLength <= 0)
        return;
    m_fRouteRefreshalTimer += fTimeslice;
    if (m_fRouteRefreshalTimer > 1.0f) {
        Simp_ServerEntity_Actor *pxMyActor = m_pxBrain->m_pxMyServerActor;
        Asura_Vector_3 xMyPos = *pxMyActor->GetPosition();
        if (!m_xCurrentDestination.ApproximatelyEquals(Asura_Maths::ZeroVector3, 0.000001f)) {
            Asura_Vector_3 xMyVel = *pxMyActor->GetVelocity();
            xMyVel.Normalise();
            Asura_Vector_3 xActorToDest = m_xCurrentDestination - xMyPos;
            xActorToDest.Normalise();
            float fDot = xMyVel * xActorToDest;
            if (fDot < -0.5f)
                RefreshRoute(m_xFinalDestination);
        }
    }
}

void Axon_Project_Behaviour_MobGetTo::MoveAlongRoute(const float fTimeslice)
{
    Axon_Project_Behaviour_Shared_GetToPosition::MoveAlongRoute(fTimeslice);
    if (m_eState == MOVING_TO_DESTINATION && m_pxBrain->m_bMobAttackingNonActor)
        m_fTargetReachedThreshold = 0.1f;
}
