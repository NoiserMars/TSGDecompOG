// French man/woman NPCs (Medal of Homer only). Walks the zone's guard points like the normal guard, but runs off
// (get-away child, type 1001) if a player character gets within 5 units.
// Threat from any sense (vision, then hearing, then touch) -> investigate (type 1005, state 4). If that finds a
// target, state 5 attacks it (type 1000) until the child ends, 10s pass, the target disappears or strays too far
// outside the waypoints, or it rejects another attacker. Then: forget the target, go neutral towards its
// allegiance, back to guarding.
#include "Asura_MemoryManagement_System.h"
#include "Axon_Project_Behaviour_LeFrench.h"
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
#include "Simp_ServerNode_GuardZone.h"
#include "Simp_ServerEntity_Actor.h"
#include "Simp_ClientEntity_Actor.h"
#include "Asura_HashedList.h"
#include "Asura_Maths.h"
#include "Asura_Network.h"
#include "Asura_Random.h"
#include "Simp_Messages.h"
#include "Asura_Guid.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Starts with the guard's wait limits and the four player guids.
Axon_Project_Behaviour_LeFrench::Axon_Project_Behaviour_LeFrench(Axon_Project_Brain *pxBrain)
    : Axon_Project_Behaviour(pxBrain, 1019), m_eState(UNSET), m_fStateTimer(0.0f), m_fMinWaitTime(3.0f),
      m_fMaxWaitTime(6.0f), m_fWaitTime(0.0f), m_uCurrentGuardPoint(999), m_uPreviousGuardPoint(999)
{
    for (int i = 0; i < 4; i++) m_auPlayerCharacterGuids[i] = 999;
}

bool Axon_Project_Behaviour_LeFrench::HandleMessage(const Asura_Message *pxMessage)
{
    return false;
}

// Takes the wait limits from the brain's guard zone; fails without one.
bool Axon_Project_Behaviour_LeFrench::Activate()
{
    Simp_ServerNode_GuardZone *pxGuardZone = Simp_ServerNode_GuardZone::FindEntity(m_pxBrain->m_uCurrentGuardZone);
    if (pxGuardZone) {
        m_fMinWaitTime = pxGuardZone->m_fMinWaitTime;
        m_fMaxWaitTime = pxGuardZone->m_fMaxWaitTime;
        int iPlayerIndex = 0;
        for (Asura_Hashed_List_ConstIt<Simp_ServerEntity_Actor> xIt(&Simp_ServerEntity_Actor::s_xList); !xIt.Done();
             xIt.Next()) {
            const Simp_ServerEntity_Actor *pxActor = xIt.GetCurrent();
            if (Simp_ClientEntity_Actor::IsPlayerCharacter(pxActor->m_eCharacterType)) {
                m_auPlayerCharacterGuids[iPlayerIndex] = pxActor->Guid;
                iPlayerIndex++;
            }
        }
        return true;
    }
    return false;
}

void Axon_Project_Behaviour_LeFrench::Deactivate()
{
    Axon_Behaviour *pxNextChild = m_pxChild;
    Axon_Behaviour *pxChild = pxNextChild;
    while (pxChild) {
        pxNextChild = pxNextChild->m_pxSibling;
        UnlinkChild(pxChild);
        m_pxBrain->DestroyBehaviour(pxChild);
        pxChild = pxNextChild;
    }
}

// Frees the current guard point and starts again.
void Axon_Project_Behaviour_LeFrench::ResetState()
{
    if (m_eState == AT_GP) {
        Asura_ServerEntity_Node *pxGuardPoint = Asura_ServerEntity_Node::FindNode(m_uCurrentGuardPoint);
        if (pxGuardPoint) {
            pxGuardPoint->m_bIsOccupied = false;
        }
    }
    SwitchToState(UNSET);
    m_bIsFinished = false;
    m_bIsInError = false;
}

// Threat checks, one per sense. Each fills in the threat's knowledge.
inline bool Axon_Project_Behaviour_LeFrench::CheckVisionKnowledge(Axon_Knowledge *&pxThreatKnowledge)
{
    Axon_Project_Sense_Vision *pxVision = m_pxBrain->m_pxKnowledgeSystem->m_pxProjectVision;
    if (pxVision) {
        pxThreatKnowledge = pxVision->GetClosestThreatKnowledge(999);
        return pxThreatKnowledge != 0;
    }
    return false;
}

inline bool Axon_Project_Behaviour_LeFrench::CheckHearingKnowledge(Axon_Knowledge *&pxThreatKnowledge)
{
    Axon_Project_Sense_Hearing *pxHearing = m_pxBrain->m_pxKnowledgeSystem->m_pxProjectHearing;
    if (pxHearing) {
        pxThreatKnowledge = pxHearing->GetClosestThreatKnowledge(999);
        return pxThreatKnowledge != 0;
    }
    return false;
}

inline bool Axon_Project_Behaviour_LeFrench::CheckTouchKnowledge(Axon_Knowledge *&pxThreatKnowledge)
{
    Axon_Project_Sense_Touch *pxTouch = m_pxBrain->m_pxKnowledgeSystem->m_pxProjectTouch;
    if (pxTouch) {
        pxThreatKnowledge = pxTouch->GetClosestThreatKnowledge();
        return pxThreatKnowledge != 0;
    }
    return false;
}

void Axon_Project_Behaviour_LeFrench::Update(const float fTimeslice)
{
    bool bRunAway;
    if (m_bIsFinished)
        return;

    // While guarding or running away, a threat starts an investigation (state 4).
    if ((unsigned int)m_eState <= RUNNING_AWAY) {
        Axon_Knowledge *pxThreatKnowledge = 0;
        if (CheckVisionKnowledge(pxThreatKnowledge) || CheckHearingKnowledge(pxThreatKnowledge) ||
            CheckTouchKnowledge(pxThreatKnowledge)) {
            Asura_Message *pxCreateMessage =
                Asura_Network::CreateMessage(SIMP_MSGID_CREATE_INVESTIGATE_BEHAVIOUR, sizeof(Axon_Msg_Create_Investigate_Behaviour), 0, 0);
            if (pxCreateMessage) {
                Axon_Msg_Create_Investigate_Behaviour *pxData =
                    (Axon_Msg_Create_Investigate_Behaviour *)pxCreateMessage->m_pData;
                pxData->m_iSenseID = pxThreatKnowledge->m_iSenseID;
                pxData->m_uKnowledgeID = pxThreatKnowledge->m_uKnowledgeID;
                pxData->m_uSourceGuid = pxThreatKnowledge->m_uSourceGuid;
                SwitchToState(INVESTIGATING, pxCreateMessage);
                Asura_Network::DestroyMessage(pxCreateMessage);
            }
        }
    }

    // While guarding, a player character nearby makes the French NPC run away.
    if ((unsigned int)m_eState <= HEADING_TO_NEW_GP) {
        Asura_Vector_3 xActorPosition = Asura_Maths::ZeroVector3;
        int iIndex = 0;
        bRunAway = false;
        while (iIndex < 4 && !bRunAway) {
            Simp_ServerEntity_Actor *pxActor = Simp_ServerEntity_Actor::FindEntity(m_auPlayerCharacterGuids[iIndex]);
            if (pxActor) {
                xActorPosition = *pxActor->GetPosition();
                Asura_Vector_3 xToActor = xActorPosition - *m_pxBrain->m_pxMyServerActor->GetPosition();
                float fRangeSq = xToActor.MagnitudeSquared();
                if (fRangeSq < 25.0f)
                    bRunAway = true;
            }
            iIndex++;
        }

        if (bRunAway) {
            Asura_Message *pxCreateMessage =
                Asura_Network::CreateMessage(SIMP_MSGID_CREATE_MOVEMENT_BEHAVIOUR, sizeof(Axon_Msg_Create_Movement_Behaviour), 0, 0);
            if (pxCreateMessage) {
                Axon_Msg_Create_Movement_Behaviour *pxData =
                    (Axon_Msg_Create_Movement_Behaviour *)pxCreateMessage->m_pData;
                if (pxData) {
                    // A cleared flag word with only m_bStopAtEnd set.
                    pxData->m_uAllFlags = 0;
                    pxData->m_bStopAtEnd = true;
                    pxData->m_fRange = 15.0f;
                    pxData->m_uTargetGuid = m_auPlayerCharacterGuids[iIndex - 1];
                    pxData->m_xPosition = xActorPosition;
                    Axon_Behaviour *pxBehaviour = m_pxBrain->CreateBehaviour(1001, pxCreateMessage);
                    Asura_Network::DestroyMessage(pxCreateMessage);
                    if (pxBehaviour && pxBehaviour->DoActivate()) {
                        LinkChild(pxBehaviour);
                        SwitchToState(RUNNING_AWAY);
                    } else if (pxBehaviour) {
                        m_pxBrain->DestroyBehaviour(pxBehaviour);
                    }
                }
            }
        }
    }

    m_fStateTimer += fTimeslice;

    switch (m_eState) {
    case UNSET: {
        Asura_Message *pxCreateMessage = Asura_Network::CreateMessage(SIMP_MSGID_CREATE_GETTONEWGP, sizeof(Axon_Msg_Create_GetToNewGP), 0, 0);
        if (pxCreateMessage) {
            Axon_Msg_Create_GetToNewGP *pxData = (Axon_Msg_Create_GetToNewGP *)pxCreateMessage->m_pData;
            if (pxData) {
                pxData->m_uCurrentGuardPoint = m_uCurrentGuardPoint;
                pxData->m_uPreviousGuardPoint = m_uPreviousGuardPoint;
                if (CreateChildWithType(1002, pxCreateMessage)) {
                    SwitchToState(HEADING_TO_NEW_GP);
                    m_uPreviousGuardPoint = m_uCurrentGuardPoint;
                }
            }
            Asura_Network::DestroyMessage(pxCreateMessage);
        }
        break;
    }
    case AT_GP: {
        Asura_ServerNode_OrientedNode *pxGPNode =
            (Asura_ServerNode_OrientedNode *)Asura_ServerEntity_Node::FindNode(m_uCurrentGuardPoint);
        if (pxGPNode) {
            m_pxBrain->m_pxTacticalSystem->RotateToOrientation(pxGPNode->m_xOrientation, fTimeslice, 1.0f);
        }
        if (m_fStateTimer >= m_fWaitTime) {
            SwitchToState(UNSET);
            Asura_ServerEntity_Node *pxGuardPoint = Asura_ServerEntity_Node::FindNode(m_uCurrentGuardPoint);
            if (pxGuardPoint) {
                pxGuardPoint->m_bIsOccupied = false;
            }
        } else {
            m_pxBrain->StandStill();
        }
        break;
    }
    case HEADING_TO_NEW_GP:
        if (m_pxChild->m_bIsFinished) {
            m_uCurrentGuardPoint = ((Axon_Project_Behaviour_Shared_GetToNewGuardPoint *)m_pxChild)->m_uCurrentGuardPoint;
            SwitchToState(AT_GP);
        } else if (m_pxChild->m_bIsInError) {
            SwitchToState(UNSET);
        }
        break;
    case RUNNING_AWAY:
        if (m_pxChild->m_bIsFinished || m_pxChild->m_bIsInError) {
            SwitchToState(UNSET);
        }
        break;
    case INVESTIGATING: {
        Axon_Project_Behaviour_Investigate *pxInvestigate = (Axon_Project_Behaviour_Investigate *)m_pxChild;
        if (pxInvestigate && pxInvestigate->m_bIsFinished) {
            m_pxBrain->m_uCurrentTargetGuid = pxInvestigate->m_uTargetFoundGuid;
            if (pxInvestigate->m_uTargetFoundGuid != ASURA_GUID_UNREGISTERED)
                SwitchToState(ATTACKING);
            else
                SwitchToState(UNSET);
        }
        break;
    }
    case ATTACKING: {
        const unsigned int uTargetGuid = m_pxBrain->m_uCurrentTargetGuid;
        Simp_ServerEntity_Actor *pxTarget = m_pxBrain->m_uCurrentTargetGuid != ASURA_GUID_UNREGISTERED ?
            Simp_ServerEntity_Actor::FindEntity(m_pxBrain->m_uCurrentTargetGuid) : 0;
        // NOTE: bGiveUp is declared first, as the original build needs.
        bool bGiveUp = false;
        const Simp_ServerEntity_Actor *pxMe = m_pxBrain->GetActor();
        if (m_pxChild && (m_pxChild->m_bIsFinished || m_pxChild->m_bIsInError))
            bGiveUp = true;
        else if (m_fStateTimer > 10.0f)
            bGiveUp = true;
        else if (!pxTarget && uTargetGuid != ASURA_GUID_UNREGISTERED)
            bGiveUp = true;
        else if (pxTarget && pxTarget->IsTooFarOutsideWaypoints())
            bGiveUp = true;
        else if (pxTarget && pxTarget->TooManyAttackersRejection(pxMe))
            bGiveUp = true;
        if (bGiveUp) {
            m_pxBrain->m_pxKnowledgeSystem->DestroyKnowledgeByGuid(uTargetGuid);
            if (pxTarget) {
                m_pxBrain->m_pxMyServerActor->m_aeAllegianceReaction[pxTarget->m_eAllegiance] =
                    SIMP_ALLEGIANCE_REACTION_NEUTRAL;
            }
            SwitchToState(UNSET);
        }
        break;
    }
    }
}

// Leaves the old state (destroying its child), then enters the new one. Running away plays the flee line.
void Axon_Project_Behaviour_LeFrench::SwitchToState(const unsigned int uState, Asura_Message *pxMessage)
{
    switch (m_eState) {
    case HEADING_TO_NEW_GP:
        DestroyChildWithType(1002);
        break;
    case RUNNING_AWAY:
        DestroyChildWithType(1001);
        break;
    case INVESTIGATING:
        DestroyChildWithType(1005);
        break;
    case ATTACKING:
        DestroyChildWithType(1000);
        break;
    }

    m_eState = (State)uState;
    m_fStateTimer = 0.0f;

    switch (uState) {
    case AT_GP:
        m_fWaitTime = Asura_Random::GetSeededFloat(m_fMinWaitTime, m_fMaxWaitTime);
        break;
    case RUNNING_AWAY: {
        Asura_ServerEntity_Node *pxGuardPoint = Asura_ServerEntity_Node::FindNode(m_uCurrentGuardPoint);
        if (pxGuardPoint) {
            pxGuardPoint->m_bIsOccupied = false;
        }
        if (m_pxBrain->m_pxMyServerActor) {
            m_pxBrain->m_pxMyServerActor->PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_REACT_FLEE);
        }
        break;
    }
    case INVESTIGATING: {
        Asura_ServerEntity_Node *pxGuardPoint = Asura_ServerEntity_Node::FindNode(m_uCurrentGuardPoint);
        if (pxGuardPoint) {
            pxGuardPoint->m_bIsOccupied = false;
        }
        CreateChildWithType(1005, pxMessage);
        break;
    }
    case ATTACKING:
        CreateChildWithType(1000, 0);
        break;
    }
}
