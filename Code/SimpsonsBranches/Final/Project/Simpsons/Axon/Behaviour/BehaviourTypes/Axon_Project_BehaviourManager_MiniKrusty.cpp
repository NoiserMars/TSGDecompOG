// Mini Krusty behaviour manager. Guards (child type 1004) until a sense reports a threat, then investigates
// (1005). Found target -> dash (1000). Dazed -> everything stops for a dazed child (1012). Can block the target's
// melee attacks, turning to face it while blocking. Krusty himself (NPC classification 0x8021) within 8 units ->
// runs away (1001).
#include "Asura_MemoryManagement_System.h"
#include "Axon_Project_BehaviourManager_MiniKrusty.h"
#include "Axon_Project_Behaviour_Shared.h"
#include "Axon_Project_Behaviour_Investigate.h"
#include "Axon_Project_Brain.h"
#include "Axon_Project_Knowledge_System.h"
#include "Axon_Project_Sense_Hearing.h"
#include "Axon_Project_Sense_Touch.h"
#include "Axon_Project_Sense_Vision.h"
#include "Axon_Project_Tactical_System.h"
#include "Axon_Project_Messages.h"
#include "Axon_Knowledge.h"
#include "Simp_ServerEntity_Actor.h"
#include "Simp_ServerActor_NPC.h"
#include "Asura_HashedList.h"
#include "Asura_Maths.h"
#include "Asura_Network.h"
#include "Simp_Entity_Classification.h"
#include "Simp_Messages.h"
#include "Asura_Guid.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Only the functions declared inline are inlined in this file.
#pragma auto_inline off

Axon_Project_BehaviourManager_MiniKrusty::Axon_Project_BehaviourManager_MiniKrusty(Axon_Project_Brain *pxBrain)
    : Axon_Project_Behaviour(pxBrain, 1026), m_eState(UNSET), m_fStateTimer(0.0f), m_bLastTargetAttackingStatus(false),
      m_iTargetSenseType(-1), m_uKrustyGuid(ASURA_GUID_UNREGISTERED)
{
}

Axon_Project_BehaviourManager_MiniKrusty::~Axon_Project_BehaviourManager_MiniKrusty()
{
}

bool Axon_Project_BehaviourManager_MiniKrusty::HandleMessage(const Asura_Message *pxMessage)
{
    return false;
}

// Finds Krusty. Fails without him.
bool Axon_Project_BehaviourManager_MiniKrusty::Activate()
{
    for (Asura_Hashed_List_ConstIt<Simp_ServerActor_NPC> xIt(&Simp_ServerActor_NPC::s_xList); !xIt.Done(); xIt.Next()) {
        const Simp_ServerActor_NPC *pxNPC = xIt.GetCurrent();
        if (pxNPC && pxNPC->Classification == SIMP_ENTITYCLASS_LARDLAD) {
            m_uKrustyGuid = pxNPC->GetGuid();
            return true;
        }
    }
    return false;
}

// Enters a state. Finding a target tells the nearby allies about it.
inline void Axon_Project_BehaviourManager_MiniKrusty::SetState(const int iState)
{
    m_fStateTimer = 0.0f;
    m_eState = (State)iState;
    if (m_eState == FOUND_TARGET) {
        m_pxBrain->m_pxTacticalSystem->InformNearbyAlliesAboutTarget(m_pxBrain->m_uCurrentTargetGuid, m_iTargetSenseType);
    }
}

void Axon_Project_BehaviourManager_MiniKrusty::Deactivate()
{
    Axon_Behaviour *pxNextChild = m_pxChild;
    Axon_Behaviour *pxChild = pxNextChild;
    while (pxChild) {
        pxNextChild = pxNextChild->m_pxSibling;
        UnlinkChild(pxChild);
        m_pxBrain->DestroyBehaviour(pxChild);
        pxChild = pxNextChild;
    }
    SetState(UNSET);
}

void Axon_Project_BehaviourManager_MiniKrusty::Pause()
{
    m_pxBrain->StandStill();
}

// Touch check: a touch threat becomes the target straight away.
inline bool Axon_Project_BehaviourManager_MiniKrusty::CheckTouchKnowledge()
{
    Axon_Project_Sense_Touch *pxTouch = m_pxBrain->m_pxKnowledgeSystem->m_pxProjectTouch;
    if (pxTouch) {
        Axon_Knowledge *pxTouchThreat = pxTouch->GetClosestThreatKnowledge();
        if (pxTouchThreat) {
            m_pxBrain->m_uCurrentTargetGuid = pxTouchThreat->m_uSourceGuid;
            m_iTargetSenseType = 2;
            ResetStateTo(FOUND_TARGET);
            return true;
        }
    }
    return false;
}

void Axon_Project_BehaviourManager_MiniKrusty::Update(const float fTimeslice)
{
    if (m_bIsFinished)
        return;

    Simp_ServerEntity_Actor *pxMe = m_pxBrain->m_pxMyServerActor;
    if (pxMe->IsDead()) {
        ResetState();
        return;
    }

    unsigned int uTargetGuid = m_pxBrain->m_uCurrentTargetGuid;
    Simp_ServerEntity_Actor *pxTargetActor = m_pxBrain->m_uCurrentTargetGuid != ASURA_GUID_UNREGISTERED ?
        Simp_ServerEntity_Actor::FindEntity(m_pxBrain->m_uCurrentTargetGuid) : 0;
    if (!pxTargetActor && uTargetGuid != ASURA_GUID_UNREGISTERED) {
        ResetStateTo(UNSET);
        m_pxBrain->m_uCurrentTargetGuid = ASURA_GUID_UNREGISTERED;
    }
    Asura_Vector_3 xTargetPosition = pxTargetActor ? *pxTargetActor->GetPosition() : Asura_Maths::ZeroVector3;
    Asura_Vector_3 xToTarget = pxTargetActor ? *m_pxBrain->m_pxMyServerActor->GetPosition() - xTargetPosition
                                             : Asura_Maths::ZeroVector3;
    bool bCanMove = m_pxBrain->m_bCanMove;
    bool bCanStationaryFire = m_pxBrain->m_bCanMove || m_pxBrain->m_bCanStationaryFire;
    bool bIsBlocking = pxMe->m_bIsBlocking;
    bool bIsDazed = pxMe->m_bIsDazed;
    bool bTargetAttacking = pxTargetActor ? pxTargetActor->IsMeleeAttacking() : false;
    bool bTooFarOutsideGuardZone = m_pxBrain->IsTooFarOutsideGuardZone();

    // Run from Krusty when he's close; turn on the target when it's close to him.
    Simp_ServerActor_NPC *pxKrusty = Simp_ServerActor_NPC::FindEntity(m_uKrustyGuid);
    Asura_Vector_3 xKrustyPosition = *pxKrusty->GetPosition();
    Asura_Vector_3 xToKrusty = xKrustyPosition - *pxMe->GetPosition();
    xToKrusty.y = 0.0f;
    float fKrustyDistanceSq = xToKrusty.MagnitudeSquared();
    Asura_Vector_3 xTargetToKrusty = xKrustyPosition - xTargetPosition;
    xTargetToKrusty.y = 0.0f;
    float fTargetKrustyDistanceSq = xTargetToKrusty.MagnitudeSquared();
    if (m_eState != FLEEING && fKrustyDistanceSq <= 64.0f) {
        if (CreateFleeBehaviour(xKrustyPosition))
            ResetStateTo(FLEEING);
    } else if (pxTargetActor && m_eState != TARGET_NEAR_KRUSTY && fTargetKrustyDistanceSq <= 64.0f) {
        ResetStateTo(TARGET_NEAR_KRUSTY);
    }

    if (bIsDazed && m_eState != DAZED) {
        Axon_Behaviour *pxNextChild = m_pxChild;
        Axon_Behaviour *pxChild = pxNextChild;
        while (pxChild) {
            pxNextChild = pxNextChild->m_pxSibling;
            pxChild->DoDeactivate();
            UnlinkChild(pxChild);
            m_pxBrain->DestroyBehaviour(pxChild);
            pxChild = pxNextChild;
        }
        if (CreateChildWithType(1012, 0))
            SetState(DAZED);
    } else if (bTargetAttacking != m_bLastTargetAttackingStatus && !bIsBlocking) {
        if (bTargetAttacking) {
            Asura_Matrix_3x3 xTargetOri = *pxTargetActor->GetOrientation();
            Asura_Vector_3 xTargetPos = *pxTargetActor->GetPosition();
            if (m_pxBrain->CheckForMeleeBlocking(xTargetPos, xTargetOri))
                bIsBlocking = true;
        }
        m_bLastTargetAttackingStatus = bTargetAttacking;
    }

    if (!bCanMove && !bCanStationaryFire) {
        ResetState();
        return;
    }

    if (pxTargetActor && bTooFarOutsideGuardZone) {
        m_pxBrain->m_pxKnowledgeSystem->DestroyKnowledgeByGuid(uTargetGuid);
        m_pxBrain->m_uCurrentTargetGuid = ASURA_GUID_UNREGISTERED;
        ResetState();
        return;
    }

    m_fStateTimer += fTimeslice;

    // While blocking, turn to face the target.
    if (bIsBlocking) {
        if (pxTargetActor) {
            Asura_Vector_3 xDirection = *pxTargetActor->GetPosition() - *m_pxBrain->m_pxMyServerActor->GetPosition();
            xDirection.y = 0.0f;
            xDirection.Normalise();
            m_pxBrain->m_pxTacticalSystem->RotateToDirection(xDirection, fTimeslice, 1.0f);
        }
        return;
    }

    switch (m_eState) {
    case UNSET:
        if (!bTooFarOutsideGuardZone) {
            if (CheckVisionKnowledge())
                break;
            if (CheckHearingKnowledge())
                break;
            if (CheckTouchKnowledge())
                break;
        }
        if (bCanMove && m_pxBrain->m_uCurrentGuardZone != 999) {
            if (CreateChildWithType(1004, 0))
                ResetStateTo(GUARDING);
        } else {
            m_pxBrain->StandStill();
        }
        break;
    case DAZED:
        if (!bIsDazed)
            ResetStateTo(UNSET);
        break;
    case GUARDING:
        if (!bCanMove) {
            ResetState();
            break;
        }
        if (!bTooFarOutsideGuardZone) {
            if (CheckVisionKnowledge())
                break;
            if (CheckHearingKnowledge())
                break;
            if (CheckTouchKnowledge())
                return;
        }
        break;
    case INVESTIGATING: {
        Axon_Project_Behaviour_Investigate *pxInvestigate = (Axon_Project_Behaviour_Investigate *)m_pxChild;
        if (pxInvestigate && pxInvestigate->m_bIsFinished) {
            m_pxBrain->m_uCurrentTargetGuid = pxInvestigate->m_uTargetFoundGuid;
            if (pxInvestigate->m_uTargetFoundGuid != ASURA_GUID_UNREGISTERED) {
                m_iTargetSenseType = pxInvestigate->m_uSenseType;
                ResetStateTo(FOUND_TARGET);
            } else {
                ResetState();
            }
        }
        break;
    }
    case FOUND_TARGET:
        if (!RequestAttack(ChooseAttackType(pxTargetActor, xToTarget, bCanMove, bCanStationaryFire, false)))
            ResetState();
        break;
    case DASH_ATTACKING:
        if (!bCanMove) {
            ResetState();
            break;
        }
        if (m_pxChild && (m_pxChild->m_bIsFinished || m_pxChild->m_bIsInError)) {
            ResetState();
            break;
        }
        if (pxTargetActor && pxTargetActor->IsTooFarOutsideWaypoints()) {
            m_pxBrain->m_pxKnowledgeSystem->DestroyKnowledgeByGuid(uTargetGuid);
            ResetState();
            break;
        }
        if (pxTargetActor && pxTargetActor->TooManyAttackersRejection(pxMe)) {
            m_pxBrain->m_pxKnowledgeSystem->DestroyKnowledgeByGuid(uTargetGuid);
            ResetState();
        }
        break;
    case DODGING:
        if (m_pxChild && (m_pxChild->m_bIsFinished || m_pxChild->m_bIsInError))
            ResetState();
        break;
    case FLEEING:
        if (m_pxChild && (m_pxChild->m_bIsFinished || m_pxChild->m_bIsInError))
            ResetState();
        break;
    case TARGET_NEAR_KRUSTY:
        if (fTargetKrustyDistanceSq > 64.0f) {
            ResetStateTo(FOUND_TARGET);
        } else if (!SwitchTarget(xKrustyPosition)) {
            m_pxBrain->m_uCodeAnimFlags |= 1;
        }
        break;
    default:
        ResetStateTo(UNSET);
        break;
    }
}

// Threat checks: a seen or heard threat starts an investigation.
bool Axon_Project_BehaviourManager_MiniKrusty::CheckVisionKnowledge()
{
    Axon_Project_Sense_Vision *pxVision = m_pxBrain->m_pxKnowledgeSystem->m_pxProjectVision;
    if (pxVision) {
        Axon_Knowledge *pxVisionThreat = pxVision->GetClosestThreatKnowledge(999);
        if (pxVisionThreat) {
            Asura_Message *pxMessage =
                Asura_Network::CreateMessage(SIMP_MSGID_CREATE_INVESTIGATE_BEHAVIOUR, sizeof(Axon_Msg_Create_Investigate_Behaviour), 0, 0);
            if (pxMessage) {
                Axon_Msg_Create_Investigate_Behaviour *pxData = (Axon_Msg_Create_Investigate_Behaviour *)pxMessage->m_pData;
                if (pxData) {
                    pxData->m_iSenseID = pxVisionThreat->m_iSenseID;
                    pxData->m_uKnowledgeID = pxVisionThreat->m_uKnowledgeID;
                    pxData->m_uSourceGuid = pxVisionThreat->m_uSourceGuid;
                }
                if (CreateChildWithType(1005, pxMessage))
                    ResetStateTo(INVESTIGATING);
                Asura_Network::DestroyMessage(pxMessage);
                return true;
            }
        }
    }
    return false;
}

bool Axon_Project_BehaviourManager_MiniKrusty::CheckHearingKnowledge()
{
    Axon_Project_Sense_Hearing *pxHearing = m_pxBrain->m_pxKnowledgeSystem->m_pxProjectHearing;
    if (pxHearing) {
        Axon_Knowledge *pxHearingThreat = pxHearing->GetClosestThreatKnowledge(999);
        if (pxHearingThreat) {
            Asura_Message *pxMessage =
                Asura_Network::CreateMessage(SIMP_MSGID_CREATE_INVESTIGATE_BEHAVIOUR, sizeof(Axon_Msg_Create_Investigate_Behaviour), 0, 0);
            if (pxMessage) {
                Axon_Msg_Create_Investigate_Behaviour *pxData = (Axon_Msg_Create_Investigate_Behaviour *)pxMessage->m_pData;
                if (pxData) {
                    pxData->m_iSenseID = pxHearingThreat->m_iSenseID;
                    pxData->m_uKnowledgeID = pxHearingThreat->m_uKnowledgeID;
                    pxData->m_uSourceGuid = pxHearingThreat->m_uSourceGuid;
                }
                if (CreateChildWithType(1005, pxMessage))
                    ResetStateTo(INVESTIGATING);
                Asura_Network::DestroyMessage(pxMessage);
                return true;
            }
        }
    }
    return false;
}

// Range tests for the attack choice.
static inline bool AtLeast(float fValue, float fLimit)
{
    return fValue >= fLimit;
}
static inline bool AtMost(float fValue, float fLimit)
{
    return fValue <= fLimit;
}

// A Mini Krusty only dashes. It does when it can move and has a melee attack, within its first weapon's range,
// or (unless it must choose now) beyond or inside it.
int Axon_Project_BehaviourManager_MiniKrusty::ChooseAttackType(const Simp_ServerEntity_Actor *pxTargetActor,
                                                               const Asura_Vector_3 &xToTarget, const bool bCanMove,
                                                               const bool bCanStationaryFire, const bool bMustChoose)
{
    if (!pxTargetActor)
        return 0;
    const Simp_ServerActor_NPC *pxMyNPC = (const Simp_ServerActor_NPC *)m_pxBrain->m_pxMyServerActor;
    float fDistanceToTarget = xToTarget.Magnitude();
    if (bCanMove && m_pxBrain->m_bHasMeleeAttack) {
        bool bInRange = false;
        if (fDistanceToTarget > pxMyNPC->m_axWeaponData[0].m_fMinDistance &&
            fDistanceToTarget < pxMyNPC->m_axWeaponData[0].m_fMaxDistance)
            bInRange = true;
        if (bInRange)
            return DASH_ATTACKING;
    }
    if (!bMustChoose) {
        if (bCanMove && m_pxBrain->m_bHasMeleeAttack && AtLeast(fDistanceToTarget, pxMyNPC->m_axWeaponData[0].m_fMaxDistance))
            return DASH_ATTACKING;
        if (bCanMove && m_pxBrain->m_bHasMeleeAttack && AtMost(fDistanceToTarget, pxMyNPC->m_axWeaponData[0].m_fMinDistance))
            return DASH_ATTACKING;
    }
    return 0;
}

// Attacks only while some sense still knows of a threat.
bool Axon_Project_BehaviourManager_MiniKrusty::RequestAttack(const int iAttackType)
{
    bool bHasKnowledge = false;
    Axon_Project_Sense_Vision *pxVision = m_pxBrain->m_pxKnowledgeSystem->m_pxProjectVision;
    if (pxVision && pxVision->GetList() && !pxVision->GetList()->IsEmpty())
        bHasKnowledge = true;
    Axon_Project_Sense_Hearing *pxHearing = m_pxBrain->m_pxKnowledgeSystem->m_pxProjectHearing;
    if (pxHearing && pxHearing->GetList() && !pxHearing->GetList()->IsEmpty())
        bHasKnowledge = true;
    Axon_Project_Sense_Touch *pxTouch = m_pxBrain->m_pxKnowledgeSystem->m_pxProjectTouch;
    if (pxTouch && pxTouch->GetList() && !pxTouch->GetList()->IsEmpty())
        bHasKnowledge = true;
    if (!bHasKnowledge)
        return false;

    bool bSuccess = false;
    if (iAttackType == DASH_ATTACKING)
        bSuccess = CreateChildWithType(1000, 0);
    if (bSuccess)
        ResetStateTo(iAttackType);
    return bSuccess;
}

void Axon_Project_BehaviourManager_MiniKrusty::ResetState()
{
    ResetStateTo(UNSET);
    m_pxBrain->m_uCurrentTargetGuid = ASURA_GUID_UNREGISTERED;
}

// Leaves the current state (destroying its child), stands still and enters the new one.
void Axon_Project_BehaviourManager_MiniKrusty::ResetStateTo(const int iState)
{
    switch (m_eState) {
    case DAZED:
        DestroyChildWithType(1012);
        break;
    case GUARDING:
        DestroyChildWithType(1004);
        break;
    case INVESTIGATING:
        DestroyChildWithType(1005);
        break;
    case DASH_ATTACKING:
        DestroyChildWithType(1000);
        break;
    case DODGING:
        DestroyChildWithType(1025);
        break;
    case FLEEING:
        DestroyChildWithType(1001);
        break;
    }
    m_pxBrain->StandStill();
    SetState(iState);
}

// Runs from a position with a get-away child.
bool Axon_Project_BehaviourManager_MiniKrusty::CreateFleeBehaviour(const Asura_Vector_3 &xFleeFrom)
{
    Asura_Message *pxMessage = Asura_Network::CreateMessage(SIMP_MSGID_CREATE_MOVEMENT_BEHAVIOUR, sizeof(Axon_Msg_Create_Movement_Behaviour), 0, 0);
    if (pxMessage) {
        Axon_Msg_Create_Movement_Behaviour *pxData = (Axon_Msg_Create_Movement_Behaviour *)pxMessage->m_pData;
        if (pxData) {
            pxData->m_uAllFlags = 0;
            pxData->m_fRange = 15.0f;
            pxData->m_xPosition = xFleeFrom;
            pxData->m_uTargetGuid = m_uKrustyGuid;
            Axon_Behaviour *pxBehaviour = m_pxBrain->CreateBehaviour(1001, pxMessage);
            Asura_Network::DestroyMessage(pxMessage);
            if (!pxBehaviour)
                return false;
            if (pxBehaviour->DoActivate()) {
                LinkChild(pxBehaviour);
                ((Axon_Project_Behaviour_Shared_GetAwayFromPosition *)pxBehaviour)->m_uGetAwayFlags |= 0x10000000;
                return true;
            }
            m_pxBrain->DestroyBehaviour(pxBehaviour);
        }
    }
    return false;
}

// Takes a seen (else heard) threat that isn't near Krusty as the new target.
bool Axon_Project_BehaviourManager_MiniKrusty::SwitchTarget(const Asura_Vector_3 &xKrustyPosition)
{
    Axon_Knowledge *pxVisionThreat =
        m_pxBrain->m_pxKnowledgeSystem->m_pxProjectVision->GetClosestThreatKnowledge(m_pxBrain->m_uCurrentTargetGuid);
    if (pxVisionThreat) {
        Asura_Vector_3 xToKrusty = xKrustyPosition - pxVisionThreat->m_xPosition;
        xToKrusty.y = 0.0f;
        if (xToKrusty.MagnitudeSquared() > 64.0f) {
            m_pxBrain->m_uCurrentTargetGuid = pxVisionThreat->m_uSourceGuid;
            ResetStateTo(FOUND_TARGET);
            return true;
        }
    }
    Axon_Knowledge *pxHearingThreat =
        m_pxBrain->m_pxKnowledgeSystem->m_pxProjectHearing->GetClosestThreatKnowledge(m_pxBrain->m_uCurrentTargetGuid);
    if (pxHearingThreat) {
        Asura_Vector_3 xToKrusty = xKrustyPosition - pxHearingThreat->m_xPosition;
        xToKrusty.y = 0.0f;
        if (xToKrusty.MagnitudeSquared() > 64.0f) {
            m_pxBrain->m_uCurrentTargetGuid = pxHearingThreat->m_uSourceGuid;
            ResetStateTo(FOUND_TARGET);
            return true;
        }
    }
    return false;
}
