// Grunt behaviour manager. Guards (child type 1004) until a sense reports a threat, then investigates (1005).
// Found target -> first attack its range and abilities allow: melee (1000), dash (1023), berserk (1024), ranged
// (1015). Dash and berserk get a route probe first.
// Also: dodge (1025) when the brain says so, dazed/stunned child (1012), blocks melee attacks, and can switch to a
// closer threat mid-attack. An attack choice that fails near a target makes it ignore threats close to that spot.
#include "Asura_MemoryManagement_System.h"
#include "Axon_Project_BehaviourManager_Grunt.h"
#include "Axon_Project_Behaviour_Shared.h"
#include "Axon_Project_Behaviour_Investigate.h"
#include "Axon_Project_Behaviour_Dash.h"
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
#include "Simp_ServerEntity_Player.h"
#include "Asura_HashedList.h"
#include "Asura_Matrix_3x3.h"
#include "Asura_Maths.h"
#include "Asura_Network.h"
#include "Simp_Messages.h"
#include "Asura_Guid.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Only the functions declared inline are inlined in this file.
#pragma auto_inline off

Axon_Project_BehaviourManager_Grunt::Axon_Project_BehaviourManager_Grunt(Axon_Project_Brain *pxBrain)
    : Axon_Project_Behaviour(pxBrain, 1011), m_eState(UNSET), m_fStateTimer(0.0f), m_bLastTargetAttackingStatus(false),
      m_xIgnoredThreatPosition(Asura_Maths::ZeroVector3), m_iTargetSenseType(-1)
{
}

Axon_Project_BehaviourManager_Grunt::~Axon_Project_BehaviourManager_Grunt()
{
}

bool Axon_Project_BehaviourManager_Grunt::HandleMessage(const Asura_Message *pxMessage)
{
    return false;
}

// Enters a state. Finding a target tells the nearby allies about it.
inline void Axon_Project_BehaviourManager_Grunt::SetState(const int iState)
{
    m_fStateTimer = 0.0f;
    m_eState = (State)iState;
    if (m_eState == FOUND_TARGET) {
        m_pxBrain->m_pxTacticalSystem->InformNearbyAlliesAboutTarget(m_pxBrain->m_uCurrentTargetGuid, m_iTargetSenseType);
    }
}

void Axon_Project_BehaviourManager_Grunt::Deactivate()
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

void Axon_Project_BehaviourManager_Grunt::Pause()
{
    m_pxBrain->StandStill();
}

// Touch check: a touch threat away from the ignored place becomes the target straight away.
inline bool Axon_Project_BehaviourManager_Grunt::CheckTouchKnowledge()
{
    Axon_Project_Sense_Touch *pxTouch = m_pxBrain->m_pxKnowledgeSystem->m_pxProjectTouch;
    if (pxTouch) {
        Axon_Knowledge *pxTouchThreat = pxTouch->GetClosestThreatKnowledge();
        if (pxTouchThreat && !pxTouchThreat->m_xPosition.ApproximatelyEquals(m_xIgnoredThreatPosition, 3.0f)) {
            m_pxBrain->m_uCurrentTargetGuid = pxTouchThreat->m_uSourceGuid;
            m_iTargetSenseType = 2;
            ResetStateTo(FOUND_TARGET);
            return true;
        }
    }
    return false;
}

// True if the actor is blocking.
static inline bool IsActorBlocking(const Simp_ServerEntity_Actor *pxActor) { return pxActor->m_bIsBlocking; }

void Axon_Project_BehaviourManager_Grunt::Update(const float fTimeslice)
{
    if (m_bIsFinished)
        return;

    const Simp_ServerEntity_Actor *pxMe = m_pxBrain->m_pxMyServerActor;
    if (pxMe->IsDead()) {
        ResetState();
        return;
    }

    if (pxMe->m_uBehaviourManager == 1006 && m_pxBrain->m_uCurrentGuardZone == 999) {
        ResetState();
        m_bIsFinished = true;
        return;
    }

    Simp_ServerEntity_Actor *pxTargetActor = m_pxBrain->m_uCurrentTargetGuid != ASURA_GUID_UNREGISTERED ?
        Simp_ServerEntity_Actor::FindEntity(m_pxBrain->m_uCurrentTargetGuid) : 0;
    unsigned int uTargetGuid = m_pxBrain->m_uCurrentTargetGuid;
    if (!pxTargetActor && uTargetGuid != ASURA_GUID_UNREGISTERED) {
        ResetStateTo(UNSET);
        m_pxBrain->m_uCurrentTargetGuid = ASURA_GUID_UNREGISTERED;
    }
    Asura_Vector_3 xToTarget = pxTargetActor ? *m_pxBrain->m_pxMyServerActor->GetPosition() - *pxTargetActor->GetPosition()
                                             : Asura_Maths::ZeroVector3;
    bool bCanMove = m_pxBrain->m_bCanMove;
    bool bCanStationaryFire = bCanMove || m_pxBrain->m_bCanStationaryFire;
    bool bIsDazed = pxMe->IsDazed();
    bool bIsStunned = pxMe->m_fStunTimer > 0.0f;
    bool bIsBlocking = IsActorBlocking(pxMe);
    bool bTargetAttacking = pxTargetActor ? pxTargetActor->IsMeleeAttacking() : false;
    bool bTooFarOutsideGuardZone = m_pxBrain->IsTooFarOutsideGuardZone();

    // Dodge when the brain says so, unless already dodging, stunned, dashing, berserk or dazed.
    if (m_pxBrain->CanStrafe() && !(m_eState >= DODGING && m_eState <= STUNNED) &&
        !(m_eState >= DASH_ATTACKING && m_eState <= BERSERK_ATTACKING) && m_eState != DAZED) {
        Asura_Vector_3 xDodgeDirection;
        if (m_pxBrain->NeedToDodge(xDodgeDirection, true) && RequestDodgeBehaviour(xDodgeDirection, true))
            ResetStateTo(DODGING);
    }

    if (bIsDazed && m_eState != DAZED) {
        Axon_Behaviour *pxChild = m_pxChild;
        while (pxChild) {
            Axon_Behaviour *pxNextChild = pxChild->GetSibling();
            pxChild->DoDeactivate();
            UnlinkChild(pxChild);
            m_pxBrain->DestroyBehaviour(pxChild);
            pxChild = pxNextChild;
        }
        if (CreateChildWithType(1012, 0))
            SetState(DAZED);
    } else if (bIsStunned && m_eState != STUNNED) {
        Axon_Behaviour *pxChild = m_pxChild;
        while (pxChild) {
            Axon_Behaviour *pxNextChild = pxChild->GetSibling();
            pxChild->DoDeactivate();
            UnlinkChild(pxChild);
            m_pxBrain->DestroyBehaviour(pxChild);
            pxChild = pxNextChild;
        }
        if (CreateChildWithType(1012, 0))
            SetState(STUNNED);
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
    case STUNNED:
        if (!bIsStunned)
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
    case MELEEING:
        if (!bCanMove) {
            ResetState();
            break;
        }
        if (m_pxChild) {
            if (m_pxChild->m_bIsFinished) {
                ResetState();
                break;
            }
            if (m_pxChild->m_bIsInError) {
                if (!RequestAttack(ChooseAttackType(pxTargetActor, xToTarget, bCanMove, bCanStationaryFire, true))) {
                    if (pxTargetActor)
                        m_xIgnoredThreatPosition = *pxTargetActor->GetPosition();
                    ResetState();
                }
            }
        }
        if (pxTargetActor && pxTargetActor->IsTooFarOutsideWaypoints()) {
            m_pxBrain->m_pxKnowledgeSystem->DestroyKnowledgeByGuid(uTargetGuid);
            ResetState();
            break;
        }
        if (pxTargetActor && pxTargetActor->TooManyAttackersRejection(pxMe)) {
            m_pxBrain->m_pxKnowledgeSystem->DestroyKnowledgeByGuid(uTargetGuid);
            ResetState();
            break;
        }
        if (!CheckNearbyThreats()) {
            int iAttackType = ChooseAttackType(pxTargetActor, xToTarget, bCanMove, bCanStationaryFire, true);
            if (iAttackType != m_eState && iAttackType)
                RequestAttack(iAttackType);
        }
        break;
    case DASH_ATTACKING:
        if (!bCanMove) {
            ResetState();
            break;
        }
        if (pxTargetActor && pxTargetActor->IsTooFarOutsideWaypoints()) {
            m_pxBrain->m_pxKnowledgeSystem->DestroyKnowledgeByGuid(uTargetGuid);
            ResetState();
            break;
        }
        if (m_pxChild) {
            if (m_pxChild->m_bIsFinished) {
                ResetState();
                break;
            }
            if (m_pxChild->m_bIsInError) {
                if (!RequestAttack(ChooseAttackType(pxTargetActor, xToTarget, bCanMove, bCanStationaryFire, true))) {
                    if (pxTargetActor)
                        m_xIgnoredThreatPosition = *pxTargetActor->GetPosition();
                    ResetState();
                }
            }
        }
        if (m_pxChild && ((Axon_Project_Behaviour_Dash *)m_pxChild)->m_eState < Axon_Project_Behaviour_Dash::CHARGE) {
            int iAttackType = ChooseAttackType(pxTargetActor, xToTarget, bCanMove, bCanStationaryFire, true);
            if (iAttackType != m_eState && iAttackType)
                RequestAttack(iAttackType);
        }
        break;
    case BERSERK_ATTACKING:
        if (!bCanMove) {
            ResetState();
            break;
        }
        if (m_pxChild) {
            if (m_pxChild->m_bIsFinished) {
                ResetState();
                break;
            }
            if (m_pxChild->m_bIsInError) {
                if (!RequestAttack(ChooseAttackType(pxTargetActor, xToTarget, bCanMove, bCanStationaryFire, true))) {
                    if (pxTargetActor)
                        m_xIgnoredThreatPosition = *pxTargetActor->GetPosition();
                    ResetState();
                }
            }
        }
        break;
    case RANGE_ATTACKING:
        if (!bCanStationaryFire) {
            ResetState();
            break;
        }
        if (m_pxChild) {
            if (m_pxChild->m_bIsFinished) {
                ResetState();
                break;
            }
            if (m_pxChild->m_bIsInError) {
                if (!RequestAttack(ChooseAttackType(pxTargetActor, xToTarget, bCanMove, bCanStationaryFire, true))) {
                    if (pxTargetActor)
                        m_xIgnoredThreatPosition = *pxTargetActor->GetPosition();
                    ResetState();
                }
            }
        }
        if (pxTargetActor && pxTargetActor->TooManyAttackersRejection(pxMe)) {
            m_pxBrain->m_pxKnowledgeSystem->DestroyKnowledgeByGuid(uTargetGuid);
            ResetState();
            break;
        }
        if (!CheckNearbyThreats()) {
            int iAttackType = ChooseAttackType(pxTargetActor, xToTarget, bCanMove, bCanStationaryFire, true);
            if (iAttackType != m_eState && iAttackType)
                RequestAttack(iAttackType);
        }
        break;
    case DODGING:
        if (m_pxChild && (m_pxChild->m_bIsFinished || m_pxChild->m_bIsInError))
            ResetState();
        break;
    default:
        ResetStateTo(UNSET);
        break;
    }
}

// Threat checks: a seen or heard threat away from the ignored place starts an investigation.
bool Axon_Project_BehaviourManager_Grunt::CheckVisionKnowledge()
{
    Axon_Project_Sense_Vision *pxVision = m_pxBrain->m_pxKnowledgeSystem->m_pxProjectVision;
    if (pxVision) {
        Axon_Knowledge *pxVisionThreat = pxVision->GetClosestThreatKnowledge(999);
        if (pxVisionThreat &&
            !pxVisionThreat->m_xPosition.ApproximatelyEquals(m_xIgnoredThreatPosition, 3.0f)) {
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

bool Axon_Project_BehaviourManager_Grunt::CheckHearingKnowledge()
{
    Axon_Project_Sense_Hearing *pxHearing = m_pxBrain->m_pxKnowledgeSystem->m_pxProjectHearing;
    if (pxHearing) {
        Axon_Knowledge *pxHearingThreat = pxHearing->GetClosestThreatKnowledge(999);
        if (pxHearingThreat &&
            !pxHearingThreat->m_xPosition.ApproximatelyEquals(m_xIgnoredThreatPosition, 3.0f)) {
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

// Mid-attack, a seen or heard threat closer than the target (player, buddy or flagged actor) gets investigated
// instead, if the tactical system allows it and the grunt isn't running away.
bool Axon_Project_BehaviourManager_Grunt::CheckNearbyThreats()
{
    bool bIsFlaggedActor;
    if (!Axon_Project_Tactical_System::s_bGruntCheckNearbyThreats)
        return false;

    unsigned int uTargetGuid = m_pxBrain->GetCurrentTargetGuid();
    if (uTargetGuid == ASURA_GUID_UNREGISTERED)
        return false;

    Simp_ServerEntity_Actor *pxMe = m_pxBrain->m_pxMyServerActor;
    Simp_ServerEntity_Actor *pxTargetActor = Simp_ServerEntity_Actor::FindEntity(uTargetGuid);
    if (!pxMe || !pxTargetActor)
        return false;

    Axon_Knowledge *pxNearestThreat = 0;
    float fNearestDistance = 4.0f;
    Axon_Project_Sense_Vision *pxVision = m_pxBrain->m_pxKnowledgeSystem->m_pxProjectVision;
    if (pxVision) {
        Axon_Knowledge *pxVisionThreat = pxVision->GetClosestThreatKnowledge(999);
        if (pxVisionThreat && uTargetGuid != pxVisionThreat->m_uSourceGuid &&
            pxVisionThreat->m_fDistance < fNearestDistance) {
            pxNearestThreat = pxVisionThreat;
            fNearestDistance = pxVisionThreat->m_fDistance;
        }
    }
    Axon_Project_Sense_Hearing *pxHearing = m_pxBrain->m_pxKnowledgeSystem->m_pxProjectHearing;
    if (pxHearing) {
        Axon_Knowledge *pxHearingThreat = pxHearing->GetClosestThreatKnowledge(999);
        if (pxHearingThreat && uTargetGuid != pxHearingThreat->m_uSourceGuid &&
            pxHearingThreat->m_fDistance < fNearestDistance) {
            pxNearestThreat = pxHearingThreat;
            fNearestDistance = pxHearingThreat->m_fDistance;
        }
    }

    Asura_Vector_3 xToTarget = *pxTargetActor->GetPosition() - *pxMe->GetPosition();
    bool bCloserThanTarget = fNearestDistance < xToTarget.Magnitude();
    bool bFleeing = GetChildWithType(this, 1001, true) != 0;
    if (pxNearestThreat && bCloserThanTarget && !bFleeing) {
        unsigned int uThreatGuid = pxNearestThreat->m_uSourceGuid;
        Simp_ServerEntity_Actor *pxThreatActor = Simp_ServerEntity_Actor::FindEntity(uThreatGuid);
        bool bIsPlayer = Simp_ServerEntity_Player::FindEntity(uThreatGuid) != 0;
        bool bIsBuddy = FindAttractorParent(Simp_ServerActor_NPC::s_xBuddies, uThreatGuid) != 0;
        bIsFlaggedActor = false;
        if (pxThreatActor && pxThreatActor->m_bIsInMob)
            bIsFlaggedActor = true;
        if (bIsPlayer || bIsBuddy || bIsFlaggedActor) {
            Asura_Message *pxMessage =
                Asura_Network::CreateMessage(SIMP_MSGID_CREATE_INVESTIGATE_BEHAVIOUR, sizeof(Axon_Msg_Create_Investigate_Behaviour), 0, 0);
            if (pxMessage) {
                Axon_Msg_Create_Investigate_Behaviour *pxData = (Axon_Msg_Create_Investigate_Behaviour *)pxMessage->m_pData;
                if (pxData) {
                    pxData->m_iSenseID = pxNearestThreat->m_iSenseID;
                    pxData->m_uKnowledgeID = pxNearestThreat->m_uKnowledgeID;
                    pxData->m_uSourceGuid = pxNearestThreat->m_uSourceGuid;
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

// First attack whose weapon range holds the target: melee (weapon 0), dash (1), berserk (2) or ranged (3).
// An attack already running only gives way to ones before it. Unless it must choose now, a grunt also attacks
// targets beyond or inside a weapon's range. When it must, it picks a different attack from the running one.
int Axon_Project_BehaviourManager_Grunt::ChooseAttackType(const Simp_ServerEntity_Actor *pxTargetActor,
                                                          const Asura_Vector_3 &xToTarget, const bool bCanMove,
                                                          const bool bCanStationaryFire, const bool bMustChoose)
{
    if (!pxTargetActor)
        return 0;
    const Simp_ServerActor_NPC *pxMyNPC = (const Simp_ServerActor_NPC *)m_pxBrain->m_pxMyServerActor;
    float fDistanceToTarget = xToTarget.Magnitude();

    int iCurrentLevel = 0;
    bool bDashValid = false;
    bool bBerserkValid = false;
    if (bMustChoose) {
        if (m_eState == DASH_ATTACKING) {
            iCurrentLevel = 1;
            bDashValid = true;
        } else if (m_eState == BERSERK_ATTACKING) {
            iCurrentLevel = 4;
            bBerserkValid = true;
        }
    }

    bool bDashChecked = false, bDashValidValue = false, bBerserkChecked = false, bBerserkValidValue = false;

    if (iCurrentLevel <= 0 && bCanMove && m_pxBrain->m_bHasMeleeAttack) {
        bool bInRange = false;
        if (fDistanceToTarget > pxMyNPC->m_axWeaponData[0].m_fMinDistance &&
            fDistanceToTarget < pxMyNPC->m_axWeaponData[0].m_fMaxDistance)
            bInRange = true;
        if (bInRange)
            return MELEEING;
    }
    if (iCurrentLevel <= 1 && bCanMove && m_pxBrain->m_bHasDashAttack) {
        bool bInRange = false;
        if (fDistanceToTarget > pxMyNPC->m_axWeaponData[1].m_fMinDistance &&
            fDistanceToTarget < pxMyNPC->m_axWeaponData[1].m_fMaxDistance)
            bInRange = true;
        if (bInRange && (bDashValid || IsDashAttackValidHere(pxMyNPC, pxTargetActor, bDashChecked, bDashValidValue)))
            return DASH_ATTACKING;
    }
    if (iCurrentLevel <= 2 && bCanMove && m_pxBrain->m_bHasBerserkAttack) {
        bool bInRange = false;
        if (fDistanceToTarget > pxMyNPC->m_axWeaponData[2].m_fMinDistance &&
            fDistanceToTarget < pxMyNPC->m_axWeaponData[2].m_fMaxDistance)
            bInRange = true;
        if (bInRange &&
            (bBerserkValid || IsBerserkAttackValidHere(pxMyNPC, pxTargetActor, bBerserkChecked, bBerserkValidValue)))
            return BERSERK_ATTACKING;
    }
    if (iCurrentLevel <= 3 && bCanStationaryFire && m_pxBrain->m_bHasRangedAttack) {
        bool bInRange = false;
        if (fDistanceToTarget > pxMyNPC->m_axWeaponData[3].m_fMinDistance &&
            fDistanceToTarget < pxMyNPC->m_axWeaponData[3].m_fMaxDistance)
            bInRange = true;
        if (bInRange)
            return RANGE_ATTACKING;
    }

    if (!bMustChoose) {
        if (bCanStationaryFire && m_pxBrain->m_bHasRangedAttack &&
            AtLeast(fDistanceToTarget, pxMyNPC->m_axWeaponData[3].m_fMaxDistance))
            return RANGE_ATTACKING;
        if (bCanMove && m_pxBrain->m_bHasBerserkAttack &&
            AtLeast(fDistanceToTarget, pxMyNPC->m_axWeaponData[2].m_fMaxDistance) &&
            IsBerserkAttackValidHere(pxMyNPC, pxTargetActor, bBerserkChecked, bBerserkValidValue))
            return BERSERK_ATTACKING;
        if (bCanMove && m_pxBrain->m_bHasDashAttack &&
            AtLeast(fDistanceToTarget, pxMyNPC->m_axWeaponData[1].m_fMaxDistance) &&
            IsDashAttackValidHere(pxMyNPC, pxTargetActor, bDashChecked, bDashValidValue))
            return DASH_ATTACKING;
        if (bCanMove && m_pxBrain->m_bHasMeleeAttack &&
            AtLeast(fDistanceToTarget, pxMyNPC->m_axWeaponData[0].m_fMaxDistance))
            return MELEEING;
        if (bCanMove && m_pxBrain->m_bHasMeleeAttack &&
            AtMost(fDistanceToTarget, pxMyNPC->m_axWeaponData[0].m_fMinDistance))
            return MELEEING;
        if (bCanMove && m_pxBrain->m_bHasDashAttack &&
            AtMost(fDistanceToTarget, pxMyNPC->m_axWeaponData[1].m_fMinDistance) &&
            IsDashAttackValidHere(pxMyNPC, pxTargetActor, bDashChecked, bDashValidValue))
            return DASH_ATTACKING;
        if (bCanMove && m_pxBrain->m_bHasBerserkAttack &&
            AtMost(fDistanceToTarget, pxMyNPC->m_axWeaponData[2].m_fMinDistance) &&
            IsBerserkAttackValidHere(pxMyNPC, pxTargetActor, bBerserkChecked, bBerserkValidValue))
            return BERSERK_ATTACKING;
        if (bCanStationaryFire && m_pxBrain->m_bHasRangedAttack &&
            AtMost(fDistanceToTarget, pxMyNPC->m_axWeaponData[3].m_fMinDistance))
            return RANGE_ATTACKING;
    } else {
        if (bCanMove && m_eState != MELEEING && m_pxBrain->m_bHasMeleeAttack &&
            AtMost(fDistanceToTarget, pxMyNPC->m_axWeaponData[0].m_fMinDistance))
            return MELEEING;
        if (bCanMove && m_eState != DASH_ATTACKING && m_pxBrain->m_bHasDashAttack &&
            AtMost(fDistanceToTarget, pxMyNPC->m_axWeaponData[1].m_fMinDistance) &&
            IsDashAttackValidHere(pxMyNPC, pxTargetActor, bDashChecked, bDashValidValue))
            return DASH_ATTACKING;
        if (bCanMove && m_eState != BERSERK_ATTACKING && m_pxBrain->m_bHasBerserkAttack &&
            AtMost(fDistanceToTarget, pxMyNPC->m_axWeaponData[2].m_fMinDistance) &&
            IsBerserkAttackValidHere(pxMyNPC, pxTargetActor, bBerserkChecked, bBerserkValidValue))
            return BERSERK_ATTACKING;
        if (bCanStationaryFire && m_eState != RANGE_ATTACKING && m_pxBrain->m_bHasRangedAttack &&
            AtMost(fDistanceToTarget, pxMyNPC->m_axWeaponData[3].m_fMinDistance))
            return RANGE_ATTACKING;
    }
    return 0;
}

// Is there a route to the target not much longer than the straight line? Tried once per choice with a
// get-to-position probe (1003). The answer is cached in bValid.
bool Axon_Project_BehaviourManager_Grunt::IsDashAttackValidHere(const Simp_ServerEntity_Actor *pxMe,
                                                                const Simp_ServerEntity_Actor *pxTargetActor,
                                                                bool &bChecked, bool &bValid) const
{
    if (bChecked)
        return bValid;
    bChecked = true;
    bValid = false;
    if (pxTargetActor && pxTargetActor->IsTooFarOutsideWaypoints())
        return bValid;

    Asura_Message *pxMessage = Asura_Network::CreateMessage(SIMP_MSGID_CREATE_MOVEMENT_BEHAVIOUR, sizeof(Axon_Msg_Create_Movement_Behaviour), 0, 0);
    if (!pxMessage)
        return bValid;
    Axon_Msg_Create_Movement_Behaviour *pxData = (Axon_Msg_Create_Movement_Behaviour *)pxMessage->m_pData;
    if (pxData) {
        pxData->m_uAllFlags = 0;
        pxData->m_xPosition = *pxTargetActor->GetPosition();
        pxData->m_uTargetGuid = pxTargetActor->GetGuid();
        pxData->m_fRange = Axon_Project_Tactical_System::s_fDefaultReachedTargetRange;
    }
    Axon_Behaviour *pxBehaviour = m_pxBrain->CreateBehaviour(1003, pxMessage);
    Asura_Network::DestroyMessage(pxMessage);
    if (pxBehaviour && pxBehaviour->DoActivate()) {
        bValid = true;
        Axon_Project_Behaviour_Shared_GetToPosition *pxGetTo = (Axon_Project_Behaviour_Shared_GetToPosition *)pxBehaviour;
        const Asura_Vector_3 *pxMyPosition = pxMe->GetPosition();
        Asura_Vector_3 xToDestination = Asura_Vector_3(pxGetTo->m_xFinalDestination) - *pxMyPosition;
        float fStraightLength = xToDestination.Magnitude();
        if (pxGetTo->GetRouteLength() > 1.5f * fStraightLength)
            bValid = false;
        pxBehaviour->DoDeactivate();
    }
    Axon_Behaviour *pxBehaviourToDestroy = pxBehaviour;
    m_pxBrain->DestroyBehaviour(pxBehaviourToDestroy);
    return bValid;
}

// Can the target be reached at all? Tried once per choice with a get-to-position probe (1003).
bool Axon_Project_BehaviourManager_Grunt::IsBerserkAttackValidHere(const Simp_ServerEntity_Actor *pxMe,
                                                                   const Simp_ServerEntity_Actor *pxTargetActor,
                                                                   bool &bChecked, bool &bValid) const
{
    if (bChecked)
        return bValid;
    bChecked = true;
    bValid = false;
    if (pxTargetActor && pxTargetActor->IsTooFarOutsideWaypoints())
        return bValid;

    Asura_Message *pxMessage = Asura_Network::CreateMessage(SIMP_MSGID_CREATE_MOVEMENT_BEHAVIOUR, sizeof(Axon_Msg_Create_Movement_Behaviour), 0, 0);
    if (!pxMessage)
        return bValid;
    Axon_Msg_Create_Movement_Behaviour *pxData = (Axon_Msg_Create_Movement_Behaviour *)pxMessage->m_pData;
    if (pxData) {
        pxData->m_uAllFlags = 0;
        pxData->m_xPosition = *pxTargetActor->GetPosition();
        pxData->m_uTargetGuid = pxTargetActor->GetGuid();
        pxData->m_fRange = Axon_Project_Tactical_System::s_fDefaultReachedTargetRange;
    }
    Axon_Behaviour *pxBehaviour = m_pxBrain->CreateBehaviour(1003, pxMessage);
    Asura_Network::DestroyMessage(pxMessage);
    if (pxBehaviour && pxBehaviour->DoActivate()) {
        bValid = true;
        pxBehaviour->DoDeactivate();
    }
    Axon_Behaviour *pxBehaviourToDestroy = pxBehaviour;
    m_pxBrain->DestroyBehaviour(pxBehaviourToDestroy);
    return bValid;
}

// True if a sense's knowledge list is empty.
static inline bool IsKnowledgeListEmpty(const Asura_Hashed_List<Axon_Knowledge> *pxList)
{
    if (!pxList->m_ppxHeadOfList) return true;
    for (unsigned int i = 0; i < pxList->m_uHashSize; ++i)
        if (pxList->m_ppxHeadOfList[i]) return false;
    return true;
}

// Attacks only while some sense still knows of a threat.
bool Axon_Project_BehaviourManager_Grunt::RequestAttack(const int iAttackType)
{
    bool bHasKnowledge = false;
    Axon_Project_Sense_Vision *pxVision = m_pxBrain->m_pxKnowledgeSystem->m_pxProjectVision;
    if (pxVision && pxVision->GetList() && !IsKnowledgeListEmpty(pxVision->GetList()))
        bHasKnowledge = true;
    Axon_Project_Sense_Hearing *pxHearing = m_pxBrain->m_pxKnowledgeSystem->m_pxProjectHearing;
    if (pxHearing && pxHearing->GetList() && !pxHearing->GetList()->IsEmpty())
        bHasKnowledge = true;
    Axon_Project_Sense_Touch *pxTouch = m_pxBrain->m_pxKnowledgeSystem->m_pxProjectTouch;
    if (pxTouch && pxTouch->GetList() && !IsKnowledgeListEmpty(pxTouch->GetList()))
        bHasKnowledge = true;
    if (!bHasKnowledge)
        return false;

    bool bSuccess = false;
    switch (iAttackType) {
    case MELEEING:
        bSuccess = CreateChildWithType(1000, 0);
        break;
    case DASH_ATTACKING:
        bSuccess = CreateChildWithType(1023, 0);
        break;
    case BERSERK_ATTACKING:
        bSuccess = CreateChildWithType(1024, 0);
        break;
    case RANGE_ATTACKING:
        bSuccess = CreateChildWithType(1015, 0);
        break;
    }
    if (bSuccess)
        ResetStateTo(iAttackType);
    return bSuccess;
}

void Axon_Project_BehaviourManager_Grunt::ResetState()
{
    ResetStateTo(UNSET);
    m_pxBrain->m_uCurrentTargetGuid = ASURA_GUID_UNREGISTERED;
}

// Leaves the current state (destroying its child), stands still and enters the new one.
void Axon_Project_BehaviourManager_Grunt::ResetStateTo(const int iTargetState)
{
    switch (m_eState) {
    case STUNNED:
        DestroyChildWithType(1012);
        break;
    case DAZED:
        DestroyChildWithType(1012);
        break;
    case GUARDING:
        DestroyChildWithType(1004);
        break;
    case INVESTIGATING:
        DestroyChildWithType(1005);
        break;
    case MELEEING:
        DestroyChildWithType(1000);
        break;
    case DASH_ATTACKING:
        DestroyChildWithType(1023);
        break;
    case BERSERK_ATTACKING:
        DestroyChildWithType(1024);
        break;
    case RANGE_ATTACKING:
        DestroyChildWithType(1015);
        break;
    case DODGING:
        DestroyChildWithType(1025);
        break;
    }
    m_pxBrain->StandStill();
    SetState(iTargetState);
}
