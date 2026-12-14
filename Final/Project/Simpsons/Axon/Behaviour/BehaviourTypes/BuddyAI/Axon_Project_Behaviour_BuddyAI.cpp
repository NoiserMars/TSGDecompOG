// Buddy AI. Follows the first player with an owner (follow-actor child, type 1007). Known threat within 13 units
// of that player (or, with a ranged attack, in ranged reach and in sight) -> melee (1000) or ranged (1015),
// switching by distance to the target. Back to following once the fight's over or the player is > 15 units away.
// Dazed -> dazed child (1012), nothing else runs. Brain dodge requests start a dodge (1025).
#include "Asura_MemoryManagement_System.h"
#include "Axon_Project_Behaviour_BuddyAI.h"
#include "Axon_Project_Behaviour_FollowActor.h"
#include "Axon_Project_Brain.h"
#include "Axon_Project_Knowledge_System.h"
#include "Axon_Project_Sense_Hearing.h"
#include "Axon_Project_Sense_Touch.h"
#include "Axon_Project_Sense_Vision.h"
#include "Axon_Project_Tactical_System.h"
#include "Axon_Project_Messages.h"
#include "Axon_Knowledge.h"
#include "Simp_ServerEntity_Actor.h"
#include "Simp_ServerEntity_Player.h"
#include "Simp_ServerActor_NPC.h"
#include "Simp_LOS.h"
#include "Asura_LOS.h"
#include "Asura_HashedList.h"
#include "Asura_Network.h"
#include "Simp_Messages.h"
#include "Asura_Guid.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Only the functions declared inline are inlined in this file.
#pragma auto_inline off

Axon_Project_Behaviour_BuddyAI::Axon_Project_Behaviour_BuddyAI(Axon_Project_Brain *pxBrain)
    : Axon_Project_Behaviour(pxBrain, 1006), m_eState(UNSET), m_fStateTimer(0.0f), m_fMinRangedDistanceSq(0.0f),
      m_fMaxRangedDistanceSq(0.0f)
{
}

Axon_Project_Behaviour_BuddyAI::~Axon_Project_Behaviour_BuddyAI()
{
}

bool Axon_Project_Behaviour_BuddyAI::HandleMessage(const Asura_Message *pxMessage)
{
    return false;
}

// Enters a state.
inline void Axon_Project_Behaviour_BuddyAI::SetState(const State eState)
{
    m_fStateTimer = 0.0f;
    m_eState = eState;
}

// Takes the ranged reach from the NPC's ranged weapon and starts following.
bool Axon_Project_Behaviour_BuddyAI::Activate()
{
    const Simp_ServerActor_NPC *pxMyNPC = (const Simp_ServerActor_NPC *)m_pxBrain->m_pxMyServerActor;
    m_fMinRangedDistanceSq = pxMyNPC->m_axWeaponData[3].m_fMinDistance * pxMyNPC->m_axWeaponData[3].m_fMinDistance;
    m_fMaxRangedDistanceSq = pxMyNPC->m_axWeaponData[3].m_fMaxDistance * pxMyNPC->m_axWeaponData[3].m_fMaxDistance;
    if (CreateFollowPlayerBehaviour(0)) {
        SetState(FOLLOWING);
        return true;
    }
    return true;
}

void Axon_Project_Behaviour_BuddyAI::Deactivate()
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

void Axon_Project_Behaviour_BuddyAI::Pause()
{
    m_pxBrain->StandStill();
}

// While the follow child stands still, keeps turning to face the player.
void Axon_Project_Behaviour_BuddyAI::PerFrameUpdate(const float fTimeslice)
{
    if (m_eState == FOLLOWING && m_pxChild &&
        ((Axon_Project_Behaviour_FollowActor *)m_pxChild)->m_eState == Axon_Project_Behaviour_FollowActor::STANDING_STILL) {
        const Simp_ServerEntity_Player *pxPlayer = 0;
        bool bDone = false;
        for (Asura_Hashed_List_ConstIt<Simp_ServerEntity_Player> xIt(&Simp_ServerEntity_Player::s_xList);
             !xIt.Done() && !bDone; xIt.Next()) {
            pxPlayer = xIt.GetCurrent();
            if (pxPlayer->m_uOwnerGUID != ASURA_GUID_UNREGISTERED)
                bDone = true;
        }
        if (pxPlayer) {
            Asura_Vector_3 xToPlayer = *pxPlayer->GetPosition() - *m_pxBrain->m_pxMyServerActor->GetPosition();
            m_pxBrain->m_pxTacticalSystem->RotateToDirection(xToPlayer, fTimeslice, 1.0f);
        }
    }
}

// True if nothing but actors lies between the buddy (a unit below its position) and a position.
inline bool Axon_Project_Behaviour_BuddyAI::HasLineOfSight(const Asura_Vector_3 &xTargetPosition) const
{
    Asura_Vector_3 xOrigin = *m_pxBrain->m_pxMyServerActor->GetPosition();
    Asura_Vector_3 xDirection = xTargetPosition - xOrigin;
    xOrigin.y -= 1.0f;
    float fRange = xDirection.Normalise();
    Asura_LOS_InputData xInputData;
    xInputData.Initialise(xOrigin, xDirection, m_pxBrain->m_uOwnerGuid, fRange);
    const Asura_LOS_OutputData *pxOutputData = Simp_LOS::TestAgainstEverythingExceptActors(&xInputData);
    if (pxOutputData && !pxOutputData->m_bHitEnvironment && !pxOutputData->m_uHitEntity)
        return true;
    return false;
}

void Axon_Project_Behaviour_BuddyAI::Update(const float fTimeslice)
{
    if (m_bIsFinished)
        return;

    bool bIsDazed = m_pxBrain->m_pxMyServerActor->m_bIsDazed;
    if (bIsDazed) {
        if (m_eState != DAZED) {
            Axon_Behaviour *pxNextChild = m_pxChild;
            Axon_Behaviour *pxChild = pxNextChild;
            while (pxChild) {
                pxNextChild = pxChild->GetSibling();
                pxChild->DoDeactivate();
                UnlinkChild(pxChild);
                m_pxBrain->DestroyBehaviour(pxChild);
                pxChild = pxNextChild;
            }
            if (CreateChildWithType(1012, 0))
                SetState(DAZED);
        }
    } else if (!m_pxBrain->m_bCanMove) {
        ResetState();
        return;
    }

    // A buddy has no guard zone, so it's handed to a guard-zone behaviour (1011) instead.
    if (m_pxBrain->m_uCurrentGuardZone != 999) {
        ResetState();
        Asura_Message *pxMessage = Asura_Network::CreateMessage(SIMP_MSGID_CREATE_BEHAVIOUR_WITHGUID, sizeof(Axon_Msg_Create_Behaviour_WithGuid), 0, 0);
        if (pxMessage) {
            Axon_Msg_Create_Behaviour_WithGuid *pxData = (Axon_Msg_Create_Behaviour_WithGuid *)pxMessage->m_pData;
            unsigned int uGuid = m_pxBrain->m_uOwnerGuid;
            if (pxData) {
                pxData->m_uVersion = 0;
                pxData->m_uBehaviourType = 1011;
                pxData->m_uGuid = uGuid;
            }
            pxMessage->To = uGuid;
            pxMessage->From = uGuid;
            Asura_Network::Send(pxMessage, true, true);
        }
        return;
    }

    if (m_eState != DAZED && m_eState != DODGING) {
        Asura_Vector_3 xDodgeDirection;
        if (m_pxBrain->NeedToDodge(xDodgeDirection, true) && RequestDodgeBehaviour(xDodgeDirection, true)) {
            ResetState();
            SetState(DODGING);
        }
    }

    const Simp_ServerEntity_Player *pxPlayer = 0;
    bool bDone = false;
    for (Asura_Hashed_List_ConstIt<Simp_ServerEntity_Player> xIt(&Simp_ServerEntity_Player::s_xList);
         !xIt.Done() && !bDone; xIt.Next()) {
        pxPlayer = xIt.GetCurrent();
        if (pxPlayer->m_uOwnerGUID != ASURA_GUID_UNREGISTERED)
            bDone = true;
    }

    const Axon_Knowledge *pxTargetThreatKnowledge = 0;
    bool bCanEnterCombat = CanEnterCombat(pxPlayer, pxTargetThreatKnowledge);
    Asura_Vector_3 xToPlayer = *pxPlayer->GetPosition() - *m_pxBrain->m_pxMyServerActor->GetPosition();
    float fRangeToPlayerSq = xToPlayer.MagnitudeSquared();

    m_fStateTimer += fTimeslice;

    switch (m_eState) {
    case UNSET:
        if (!m_pxChild && CreateFollowPlayerBehaviour(pxPlayer)) {
            Axon_Behaviour *pxBehaviour = GetChildWithType(this, 1007, false);
            if (pxBehaviour) {
                pxBehaviour->DoActivate();
                SetState(FOLLOWING);
            }
        }
        break;
    case DAZED:
        if (!bIsDazed) {
            DestroyChildWithType(1012);
            SetState(UNSET);
        }
        break;
    case MELEEING:
        if ((m_pxChild && (m_pxChild->m_bIsFinished || m_pxChild->m_bIsInError)) || fRangeToPlayerSq > 225.0f) {
            DestroyChildWithType(1000);
            m_pxBrain->StandStill();
            if (CreateFollowPlayerBehaviour(pxPlayer)) {
                Axon_Behaviour *pxBehaviour = GetChildWithType(this, 1007, false);
                if (pxBehaviour) {
                    pxBehaviour->DoActivate();
                    SetState(FOLLOWING);
                }
            } else {
                SetState(UNSET);
            }
        } else {
            Simp_ServerEntity_Actor *pxTargetActor = Simp_ServerEntity_Actor::FindEntity(m_pxBrain->m_uCurrentTargetGuid);
            if (pxTargetActor) {
                Asura_Vector_3 xToTarget = *m_pxBrain->m_pxMyServerActor->GetPosition() - *pxTargetActor->GetPosition();
                float fDistanceToTargetSq = xToTarget.MagnitudeSquared();
                if (m_pxBrain->m_bHasRangedAttack && fDistanceToTargetSq > m_fMinRangedDistanceSq &&
                    HasLineOfSight(*pxTargetActor->GetPosition())) {
                    if (CreateChildWithType(1015, 0)) {
                        DestroyChildWithType(1000);
                        m_pxBrain->StandStill();
                        SetState(RANGE_ATTACKING);
                    }
                }
            }
        }
        break;
    case RANGE_ATTACKING:
        if ((m_pxChild && (m_pxChild->m_bIsFinished || m_pxChild->m_bIsInError)) || fRangeToPlayerSq > 225.0f) {
            DestroyChildWithType(1015);
            m_pxBrain->StandStill();
            if (CreateFollowPlayerBehaviour(pxPlayer)) {
                Axon_Behaviour *pxBehaviour = GetChildWithType(this, 1007, false);
                if (pxBehaviour) {
                    pxBehaviour->DoActivate();
                    SetState(FOLLOWING);
                    break;
                }
            }
            SetState(UNSET);
        } else {
            Simp_ServerEntity_Actor *pxTargetActor = Simp_ServerEntity_Actor::FindEntity(m_pxBrain->m_uCurrentTargetGuid);
            if (pxTargetActor) {
                Asura_Vector_3 xToTarget = *m_pxBrain->m_pxMyServerActor->GetPosition() - *pxTargetActor->GetPosition();
                float fDistanceToTargetSq = xToTarget.MagnitudeSquared();
                if (m_pxBrain->m_bHasMeleeAttack && fDistanceToTargetSq < m_fMinRangedDistanceSq) {
                    if (CreateChildWithType(1000, 0)) {
                        DestroyChildWithType(1015);
                        m_pxBrain->StandStill();
                        SetState(MELEEING);
                    }
                }
            }
        }
        break;
    case FOLLOWING:
        if (bCanEnterCombat && fRangeToPlayerSq <= 225.0f) {
            Simp_ServerEntity_Actor *pxTargetActor = Simp_ServerEntity_Actor::FindEntity(pxTargetThreatKnowledge->m_uSourceGuid);
            if (pxTargetActor) {
                Asura_Vector_3 xToTarget = *m_pxBrain->m_pxMyServerActor->GetPosition() - *pxTargetActor->GetPosition();
                float fDistanceToTargetSq = xToTarget.MagnitudeSquared();
                DestroyChildWithType(1007);
                SetState(UNSET);
                bool bHasRangedAttack = m_pxBrain->m_bHasRangedAttack;
                if ((bHasRangedAttack && fDistanceToTargetSq < m_fMinRangedDistanceSq) ||
                    (!bHasRangedAttack && m_pxBrain->m_bHasMeleeAttack)) {
                    if (CreateChildWithType(1000, 0))
                        SetState(MELEEING);
                } else if (bHasRangedAttack && HasLineOfSight(*pxTargetActor->GetPosition())) {
                    if (CreateChildWithType(1015, 0))
                        SetState(RANGE_ATTACKING);
                }
            }
        }
        break;
    case DODGING:
        if (m_pxChild && (m_pxChild->m_bIsFinished || m_pxChild->m_bIsInError))
            ResetState();
        break;
    }
}

// Known threat close enough to the player to fight? Within 13 units of the player, or within ranged reach and in
// sight. Returns the threat found.
bool Axon_Project_Behaviour_BuddyAI::CanEnterCombat(const Simp_ServerEntity_Player *const pxPlayer,
                                                    const Axon_Knowledge *&pxTargetThreatKnowledge) const
{
    if (!pxPlayer)
        return false;
    Axon_Project_Sense_Vision *pxVision = m_pxBrain->m_pxKnowledgeSystem->m_pxProjectVision;
    Axon_Project_Sense_Hearing *pxHearing = m_pxBrain->m_pxKnowledgeSystem->m_pxProjectHearing;
    Axon_Project_Sense_Touch *pxTouch = m_pxBrain->m_pxKnowledgeSystem->m_pxProjectTouch;
    if (pxVision) {
        pxTargetThreatKnowledge = pxVision->GetClosestThreatKnowledge(999);
        if (pxTargetThreatKnowledge) {
            float fDistanceSq = (pxTargetThreatKnowledge->m_xPosition - *pxPlayer->GetPosition()).MagnitudeSquared();
            if (fDistanceSq <= 169.0f)
                return true;
            if (m_pxBrain->m_bHasRangedAttack && fDistanceSq <= m_fMaxRangedDistanceSq &&
                HasLineOfSight(pxTargetThreatKnowledge->m_xPosition))
                return true;
        }
    }
    if (pxHearing) {
        pxTargetThreatKnowledge = pxHearing->GetClosestThreatKnowledge(999);
        if (pxTargetThreatKnowledge) {
            float fDistanceSq = (pxTargetThreatKnowledge->m_xPosition - *pxPlayer->GetPosition()).MagnitudeSquared();
            if (fDistanceSq <= 169.0f)
                return true;
            if (m_pxBrain->m_bHasRangedAttack && fDistanceSq <= m_fMaxRangedDistanceSq &&
                HasLineOfSight(pxTargetThreatKnowledge->m_xPosition))
                return true;
        }
    }
    if (pxTouch) {
        pxTargetThreatKnowledge = pxTouch->GetClosestThreatKnowledge();
        if (pxTargetThreatKnowledge) {
            float fDistanceSq = (pxTargetThreatKnowledge->m_xPosition - *pxPlayer->GetPosition()).MagnitudeSquared();
            if (fDistanceSq <= 169.0f)
                return true;
            if (m_pxBrain->m_bHasRangedAttack && fDistanceSq <= m_fMaxRangedDistanceSq &&
                HasLineOfSight(pxTargetThreatKnowledge->m_xPosition))
                return true;
        }
    }
    return false;
}

// Creates a follow-actor child for the player given, or else for the first player that has an owner.
bool Axon_Project_Behaviour_BuddyAI::CreateFollowPlayerBehaviour(const Simp_ServerEntity_Player *const pxPlayer)
{
    Axon_Project_Behaviour_FollowActor *pxFollowBehaviour =
        (Axon_Project_Behaviour_FollowActor *)m_pxBrain->CreateBehaviour(1007, 0);
    if (pxFollowBehaviour) {
        if (!pxPlayer) {
            const Simp_ServerEntity_Player *pxFoundPlayer = 0;
            bool bDone = false;
            for (Asura_Hashed_List_It<Simp_ServerEntity_Player> xIt(&Simp_ServerEntity_Player::s_xList);
                 !xIt.Done() && !bDone; xIt.Next()) {
                pxFoundPlayer = xIt.GetCurrent();
                if (pxFoundPlayer->m_uOwnerGUID != ASURA_GUID_UNREGISTERED)
                    bDone = true;
            }
            if (pxFoundPlayer) {
                pxFollowBehaviour->m_uActorToFollowGuid = pxFoundPlayer->GetGuid();
                LinkChild(pxFollowBehaviour);
            } else {
                Axon_Behaviour *pxBehaviour = pxFollowBehaviour;
                m_pxBrain->DestroyBehaviour(pxBehaviour);
                return false;
            }
        } else {
            pxFollowBehaviour->m_uActorToFollowGuid = pxPlayer->GetGuid();
            LinkChild(pxFollowBehaviour);
        }
    }
    return true;
}

void Axon_Project_Behaviour_BuddyAI::ResetState()
{
    switch (m_eState) {
    case DAZED:
        DestroyChildWithType(1012);
        break;
    case FOLLOWING:
        DestroyChildWithType(1007);
        break;
    case MELEEING:
        DestroyChildWithType(1000);
        break;
    case RANGE_ATTACKING:
        DestroyChildWithType(1015);
        break;
    case DODGING:
        DestroyChildWithType(1025);
        break;
    }
    m_pxBrain->StandStill();
    SetState(UNSET);
}
