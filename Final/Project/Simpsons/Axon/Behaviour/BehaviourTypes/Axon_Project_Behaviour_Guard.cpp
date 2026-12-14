// Guard. Walks between the zone's guard points: get-to-new-guard-point child (type 1002) to a new point, then
// faces the point's orientation for a random wait between the zone's limits. Reset message -> back to picking a
// new point.
#include "Asura_MemoryManagement_System.h"
#include "Axon_Project_Behaviour_Guard.h"
#include "Axon_Project_Behaviour_Shared.h"
#include "Axon_Project_Brain.h"
#include "Axon_Project_Tactical_System.h"
#include "Axon_Project_Messages.h"
#include "Simp_ServerNode_GuardZone.h"
#include "Asura_Network.h"
#include "Asura_Random.h"
#include "Simp_Messages.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Leaving the heading state destroys the movement child. Arriving at a point draws the wait time.
static inline void SetState(Axon_Project_Behaviour_Guard *pxThis, Axon_Project_Behaviour_Guard::State eState)
{
    if (pxThis->m_eState == Axon_Project_Behaviour_Guard::HEADING_TO_NEW_GP)
        pxThis->DestroyChildWithType(1002);
    if (eState == Axon_Project_Behaviour_Guard::AT_GP)
        pxThis->m_fWaitTime = Asura_Random::GetSeededFloat(pxThis->m_fMinWaitTime, pxThis->m_fMaxWaitTime);
    pxThis->m_eState = eState;
    pxThis->m_fStateTimer = 0.0f;
}

Axon_Project_Behaviour_Guard::Axon_Project_Behaviour_Guard(Axon_Project_Brain *pxBrain)
    : Axon_Project_Behaviour(pxBrain, 1004), m_eState(UNSET), m_fStateTimer(0.0f), m_fMinWaitTime(3.0f),
      m_fMaxWaitTime(6.0f), m_fWaitTime(0.0f), m_uCurrentGuardPoint(999), m_uPreviousGuardPoint(999)
{
}

Axon_Project_Behaviour_Guard::~Axon_Project_Behaviour_Guard()
{
}

bool Axon_Project_Behaviour_Guard::HandleMessage(const Asura_Message *pxMessage)
{
    if (pxMessage->m_usMsgID == SIMP_MSGID_SET_GUARD_ZONE) {
        ResetState();
        return true;
    }
    return false;
}

// Takes the wait limits from the brain's current guard zone. Fails without one.
bool Axon_Project_Behaviour_Guard::Activate()
{
    Simp_ServerNode_GuardZone *pxGuardZone = Simp_ServerNode_GuardZone::FindEntity(m_pxBrain->m_uCurrentGuardZone);
    if (pxGuardZone) {
        m_fMinWaitTime = pxGuardZone->m_fMinWaitTime;
        m_fMaxWaitTime = pxGuardZone->m_fMaxWaitTime;
        return true;
    }
    return false;
}

void Axon_Project_Behaviour_Guard::Deactivate()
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

void Axon_Project_Behaviour_Guard::Update(const float fTimeslice)
{
    if (m_bIsFinished)
        return;

    m_fStateTimer += fTimeslice;

    switch (m_eState) {
    case UNSET: {
        m_pxBrain->StandStill();
        Asura_Message *pxCreateMessage = Asura_Network::CreateMessage(SIMP_MSGID_CREATE_GETTONEWGP, 8, 0, 0);
        if (pxCreateMessage) {
            Axon_Msg_Create_GetToNewGP *pxData = (Axon_Msg_Create_GetToNewGP *)pxCreateMessage->m_pData;
            if (pxData) {
                pxData->m_uCurrentGuardPoint = m_uCurrentGuardPoint;
                pxData->m_uPreviousGuardPoint = m_uPreviousGuardPoint;
                if (CreateChildWithType(1002, pxCreateMessage)) {
                    SetState(this, HEADING_TO_NEW_GP);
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
            SetState(this, UNSET);
            Asura_ServerEntity_Node *pxNode = Asura_ServerEntity_Node::FindNode(m_uCurrentGuardPoint);
            if (pxNode) {
                pxNode->m_bIsOccupied = false;
            }
        } else {
            m_pxBrain->StandStill();
        }
        break;
    }
    case HEADING_TO_NEW_GP:
        if (m_pxChild->m_bIsFinished) {
            m_uCurrentGuardPoint = ((Axon_Project_Behaviour_Shared_GetToNewGuardPoint *)m_pxChild)->m_uCurrentGuardPoint;
            SetState(this, AT_GP);
        } else if (m_pxChild->m_bIsInError) {
            SetState(this, UNSET);
        }
        break;
    }
}

// Re-reads the zone's wait limits, frees the current guard point and starts again.
void Axon_Project_Behaviour_Guard::ResetState()
{
    Simp_ServerNode_GuardZone *pxGuardZone = Simp_ServerNode_GuardZone::FindEntity(m_pxBrain->m_uCurrentGuardZone);
    if (pxGuardZone) {
        m_fMinWaitTime = pxGuardZone->m_fMinWaitTime;
        m_fMaxWaitTime = pxGuardZone->m_fMaxWaitTime;
    }
    Asura_ServerEntity_Node *pxNode = Asura_ServerEntity_Node::FindNode(m_uCurrentGuardPoint);
    if (pxNode) {
        pxNode->m_bIsOccupied = false;
    }
    m_uCurrentGuardPoint = 999;
    m_uPreviousGuardPoint = 999;
    SetState(this, UNSET);
}
