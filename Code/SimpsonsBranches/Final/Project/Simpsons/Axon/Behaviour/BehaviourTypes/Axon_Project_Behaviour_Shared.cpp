// Behaviours shared across the game's AI.
// GetToNewGuardPoint: get-to child to the zone's next guard point.
// GetToPosition: follows a waypoint route to a position or a moving target. Path offset to one side, jump links,
// ladders; route refreshed when the target moves or the actor heads away from it; gives up when the actor hasn't
// moved for a while.
// GetAwayFromPosition: route away from a threat. Dazed: holds an actor while it's dazed.
#include "Asura_MemoryManagement_System.h"
#include "Axon_Project_Behaviour_Shared.h"
#include "Axon_Project_Brain.h"
#include "Axon_Project_Tactical_System.h"
#include "Axon_Project_Route_Manager.h"
#include "Axon_Project_Messages.h"
#include "Simp_ServerNode_GuardZone.h"
#include "Simp_ServerEntity_Actor.h"
#include "Simp_ServerEntity_PhysicalObject.h"
#include "Simp_Moves.h"
#include "Asura_AI_Navigation.h"
#include "Asura_Chunk_Attractors.h"
#include "Asura_Physics.h"
#include "Asura_Physics_Object.h"
#include "Asura_Physics_MovementQuery.h"
#include "Asura_OBB.h"
#include "Asura_HashedList.h"
#include "Asura_Maths.h"
#include "Asura_Maths_Scalar.h"
#include "Asura_Network.h"
#include "Asura_Random.h"
#include "Asura_Mem.h"
#include "Simp_Messages.h"
#include "Asura_Guid.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

inline void Axon_Project_Behaviour_Shared_GetToPosition::SetCurrentDestination(const Asura_Vector_3 &xDestination)
{
    m_xCurrentDestination = xDestination;
    Axon_Project_Brain *pxBrain = m_pxBrain;
    pxBrain->m_xCurrentDestination = m_xCurrentDestination;
}

inline void Axon_Project_Behaviour_Shared_GetAwayFromPosition::SetCurrentDestination(const Asura_Vector_3 &xDestination)
{
    m_xCurrentDestination = xDestination;
    Axon_Project_Brain *pxBrain = m_pxBrain;
    pxBrain->m_xCurrentDestination = m_xCurrentDestination;
}

inline void Axon_Project_Behaviour_Shared_GetToPosition::_LadderAttractor_Callback(void *pvThis,
    const Asura_Attractor_Compiled *const pxAttractor)
{
    if (pxAttractor->m_xType == 0xBDD14422)    // "ladder"
        ((Axon_Project_Behaviour_Shared_GetToPosition *)pvThis)->m_uLadderAttractorID = pxAttractor->m_uID;
}

inline void Axon_Project_Behaviour_Shared_GetToPosition::FreeRouteMemory()
{
    if (m_pxRouteMemory) {
        if (m_bWaypointWeightsAdded) {
            for (int i = 0; i < m_iRouteLength - 1; i++)
                Asura_AI_Navigation_System::s_xHandler.RemoveWaypointWeight(m_pxRouteMemory[i],
                    Axon_Project_Route_Manager::s_uRouteWaypointWeightAddition);
            m_bWaypointWeightsAdded = false;
        }
        Axon_Project_Route_Manager::DeallocateMemory(m_pxRouteMemory);
        m_pxRouteMemory = 0;
        m_iRouteLength = 0;
    }
}

inline void Axon_Project_Behaviour_Shared_GetAwayFromPosition::ResetRouteFollowingParameters(const bool bStandingStill)
{
    m_eState = UNSET;
    SetCurrentDestination(Asura_Maths::ZeroVector3);
    m_iRoutePositionIndex = 0;
    m_iRouteLength = 0;
    m_fUnableToMoveTimer = 0.0f;
    if (bStandingStill) {
        m_xPosition4SecsAgo = *m_pxBrain->m_pxMyServerActor->GetPosition();
        m_fTargetRange4SecsAgo = 1e30f;
    }
}

// True when the physics object fits just below a jump waypoint's position.
static inline bool CanLandAt(const Asura_Physics_Object *pxPhysicsObject, const Asura_Vector_3 &xWaypointPosition)
{
    if (!pxPhysicsObject || !pxPhysicsObject->GetCollisionObject())
        return false;
    Asura_Vector_3 xJumpPosition = xWaypointPosition;
    xJumpPosition.y -= 0.2f;
    return Asura_Physics_System::CanPlaceObjectAt(xJumpPosition, *pxPhysicsObject->GetCollisionObject(),
        pxPhysicsObject->GetFlagsOfPolysToIgnore(), pxPhysicsObject->GetHandle(), 0xFFFF, false, true);
}

Axon_Project_Behaviour_Shared_GetToNewGuardPoint::Axon_Project_Behaviour_Shared_GetToNewGuardPoint(
    Axon_Project_Brain *pxBrain)
    : Axon_Project_Behaviour(pxBrain, 1002), m_uCurrentGuardPoint(999), m_uPreviousGuardPoint(999),
      m_uNextGuardPoint(999)
{
}

Axon_Project_Behaviour_Shared_GetToNewGuardPoint::~Axon_Project_Behaviour_Shared_GetToNewGuardPoint()
{
}

// The creating message names the current and previous guard points.
bool Axon_Project_Behaviour_Shared_GetToNewGuardPoint::HandleMessage(const Asura_Message *pxMessage)
{
    switch (pxMessage->GetMsgID()) {
    case SIMP_MSGID_CREATE_GETTONEWGP: {
        const Axon_Msg_Create_GetToNewGP *pxData = (const Axon_Msg_Create_GetToNewGP *)pxMessage->m_pData;
        if (pxData) {
            m_uCurrentGuardPoint = pxData->m_uCurrentGuardPoint;
            m_uPreviousGuardPoint = pxData->m_uPreviousGuardPoint;
        }
        return true;
    }
    }
    return false;
}

// Picks the zone's next guard point, marks it occupied and starts a get-to child towards it.
bool Axon_Project_Behaviour_Shared_GetToNewGuardPoint::Activate()
{
    Simp_ServerNode_GuardZone *pxGuardZone = Simp_ServerNode_GuardZone::FindEntity(m_pxBrain->m_uCurrentGuardZone);
    if (pxGuardZone) {
        Asura_ServerNode_OrientedNode *pxGuardPoint =
            pxGuardZone->GetNextGuardPoint(m_uCurrentGuardPoint, m_uPreviousGuardPoint);
        if (pxGuardPoint) {
            m_uNextGuardPoint = pxGuardPoint->GetGuid();
            pxGuardPoint->m_bIsOccupied = true;
            Asura_Message *pxMessage =
                Asura_Network::CreateMessage(SIMP_MSGID_CREATE_MOVEMENT_BEHAVIOUR, sizeof(Axon_Msg_Create_Movement_Behaviour), 0, 0);
            if (pxMessage) {
                Axon_Msg_Create_Movement_Behaviour *pxData = (Axon_Msg_Create_Movement_Behaviour *)pxMessage->m_pData;
                if (pxData) {
                    pxData->m_uAllFlags = 0;
                    pxData->m_xPosition = pxGuardPoint->m_xPosition;
                    pxData->m_fRange = Axon_Project_Tactical_System::s_fDefaultReachedTargetRange;
                    pxData->m_uTargetGuid = ASURA_GUID_UNREGISTERED;
                    pxData->m_bWalkDontRun = pxGuardZone->m_bWalkToPoints;
                    Axon_Project_Behaviour_Shared_GetToPosition *pxNewBehaviour =
                        (Axon_Project_Behaviour_Shared_GetToPosition *)m_pxBrain->CreateBehaviour(1003, pxMessage);
                    Asura_Network::DestroyMessage(pxMessage);
                    if (pxNewBehaviour) {
                        if (!pxNewBehaviour->SetRoute()) {
                            Axon_Behaviour *pxBehaviourToDestroy = pxNewBehaviour;
                            m_pxBrain->DestroyBehaviour(pxBehaviourToDestroy);
                        } else {
                            pxNewBehaviour->m_bFlee = pxGuardZone->m_bFleeToPoints;
                            m_uCurrentGuardPoint = pxGuardPoint->GetGuid();
                            LinkChild(pxNewBehaviour);
                            return true;
                        }
                    }
                }
            }
            pxGuardPoint->m_bIsOccupied = false;
        }
    }
    return false;
}

// Destroys the children. Unless the guard got there, frees the guard point it was heading for.
void Axon_Project_Behaviour_Shared_GetToNewGuardPoint::Deactivate()
{
    Axon_Behaviour *pxNextChild = m_pxChild;
    Axon_Behaviour *pxChild = pxNextChild;
    while (pxChild) {
        pxNextChild = pxNextChild->m_pxSibling;
        UnlinkChild(pxChild);
        m_pxBrain->DestroyBehaviour(pxChild);
        pxChild = pxNextChild;
    }
    if (!m_bIsFinished) {
        Asura_ServerEntity_Node *pxGuardPoint = Asura_ServerEntity_Node::FindNode(m_uNextGuardPoint);
        if (pxGuardPoint)
            pxGuardPoint->m_bIsOccupied = false;
    }
}

// Finishes with the get-to child. A missing or failed child is an error.
void Axon_Project_Behaviour_Shared_GetToNewGuardPoint::Update(const float fTimeslice)
{
    if (m_bIsFinished)
        return;
    Axon_Behaviour *pxChild = m_pxChild;
    if (!pxChild || pxChild->m_bIsInError)
        m_bIsInError = true;
    else if (pxChild->m_bIsFinished)
        m_bIsFinished = true;
}

Axon_Project_Behaviour_Shared_GetToPosition::Axon_Project_Behaviour_Shared_GetToPosition(Axon_Project_Brain *pxBrain)
    : Axon_Project_Behaviour(pxBrain, 1003), m_eState(UNSET), m_fStateTimer(0.0f),
      m_xCurrentDestination(Asura_Maths::ZeroVector3), m_xFinalDestination(Asura_Maths::ZeroVector3),
      m_xSidewaysVector(Asura_Maths::ZeroVector3), m_fPathOffset(0.0f), m_usCurrentWaypoint(0), m_usDestWaypoint(0),
      m_usStartWaypoint(0), m_uTargetGuid(ASURA_GUID_UNREGISTERED), m_xInitialTargetPosition(Asura_Maths::ZeroVector3),
      m_fRouteRefreshalTimer(0.0f), m_iRouteLength(0), m_iRoutePositionIndex(0), m_pxRouteMemory(0),
      m_fFollowActorRequiredRangeSq(0.0f), m_fJumpWaitTimer(0.0f), m_fUnableToMoveTimer(0.0f),
      m_fTargetRange4SecsAgo(1e30f), m_xPosition4SecsAgo(Asura_Maths::ZeroVector3), m_fTargetReachedThreshold(1.0f),
      m_uLadderAttractorID(0xFFFFFFFF), m_uGetToFlags(0)
{
}

Axon_Project_Behaviour_Shared_GetToPosition::~Axon_Project_Behaviour_Shared_GetToPosition()
{
    FreeRouteMemory();
}

// The creating movement message gives the destination, target, range and movement flags. A refresh message
// plans the route to the final destination again.
bool Axon_Project_Behaviour_Shared_GetToPosition::HandleMessage(const Asura_Message *pxMessage)
{
    switch (pxMessage->GetMsgID()) {
    case SIMP_MSGID_CREATE_MOVEMENT_BEHAVIOUR: {
        const Axon_Msg_Create_Movement_Behaviour *pxData =
            (const Axon_Msg_Create_Movement_Behaviour *)pxMessage->m_pData;
        if (pxData) {
            m_xFinalDestination = pxData->m_xPosition;
            m_uTargetGuid = pxData->m_uTargetGuid;
            m_bStopAtEnd = pxData->m_bStopAtEnd;
            m_bWalkDontRun = pxData->m_bWalkDontRun;
            m_fTargetReachedThreshold = pxData->m_fRange;
            m_bFollowActorRange = pxData->m_bFollowActorRange;
            m_fFollowActorRequiredRangeSq = pxData->m_fFollowActorRequiredRangeSq;
            m_bStrafe = pxData->m_bStrafe;
            m_bRetryOldDestination = pxData->m_bRetryOldDestination;
            m_bUseWaypointWeights = pxData->m_bUseWaypointWeights;
            Simp_ServerEntity_PhysicalObject *pxEntity = Simp_ServerEntity_PhysicalObject::FindEntity(m_uTargetGuid);
            if (pxEntity)
                m_xInitialTargetPosition = *pxEntity->GetPosition();
        }
        return true;
    }
    case SIMP_MSGID_REFRESH_ROUTE:
        RefreshRoute(m_xFinalDestination);
        return true;
    }
    return false;
}

// Uses the route already planned, or plans one, and picks which side of the path to keep to.
bool Axon_Project_Behaviour_Shared_GetToPosition::Activate()
{
    if (m_iRouteLength == 0) {
        if (SetRoute()) {
            m_xSidewaysVector = Asura_Random::GetSharedGenerator()->m_xGenerator.GetInt() ?
                Asura_Vector_3(0.0f, -1.0f, 0.0f) : Asura_Vector_3(0.0f, 1.0f, 0.0f);
            m_fPathOffset = 0.0f;
            return true;
        }
        return false;
    }
    m_xSidewaysVector = Asura_Random::GetSharedGenerator()->m_xGenerator.GetInt() ?
        Asura_Vector_3(0.0f, -1.0f, 0.0f) : Asura_Vector_3(0.0f, 1.0f, 0.0f);
    m_fPathOffset = 0.0f;
    return true;
}

// Frees the route and gives the tactical system its character avoidance back.
void Axon_Project_Behaviour_Shared_GetToPosition::Deactivate()
{
    FreeRouteMemory();
    m_iRouteLength = 0;
    if (m_bCharAvoidDisabled) {
        m_bCharAvoidDisabled = false;
        m_pxBrain->m_pxTacticalSystem->m_bUseCharAvoid = true;
    }
}

// Plans a route to a new destination. On failure retries the old destination (if allowed); if that fails too,
// the actor stands still in error.
bool Axon_Project_Behaviour_Shared_GetToPosition::RefreshRoute(const Asura_Vector_3 &xNewDest)
{
    m_fRouteRefreshalTimer = 0.0f;
    FreeRouteMemory();
    m_iRouteLength = 0;
    Asura_Vector_3 xOldDest = m_xFinalDestination;
    m_xFinalDestination = xNewDest;
    m_xInitialTargetPosition = xNewDest;
    if (!SetRoute()) {
        if (m_bRetryOldDestination) {
            m_xFinalDestination = xOldDest;
            if (!SetRoute()) {
                m_pxBrain->StandStill();
                m_bIsInError = true;
                return false;
            }
        } else {
            m_bIsInError = true;
            return false;
        }
    }
    m_fStateTimer = 0.0f;
    m_bCharAvoidDisabled = false;
    return true;
}

// Refreshes the route when the target has moved far enough, or when the actor is heading away from its current
// destination.
void Axon_Project_Behaviour_Shared_GetToPosition::Update(const float fTimeslice)
{
    if (!m_pxBrain->m_bCanMove)
        return;
    if (m_bIsInError || m_bIsFinished || m_iRouteLength <= 0)
        return;
    m_fRouteRefreshalTimer += fTimeslice;
    if (m_pxBrain->IsMoveInProgress())
        return;
    Simp_ServerEntity_PhysicalObject *pxEntity = Simp_ServerEntity_PhysicalObject::FindEntity(m_uTargetGuid);
    Asura_Vector_3 xEntityPos;
    if (pxEntity && (xEntityPos = *pxEntity->GetPosition(),
                     !xEntityPos.ApproximatelyEquals(m_xInitialTargetPosition,
                         Axon_Project_Tactical_System::s_fRouteRefreshDistance)) &&
        Asura_AI_Navigation_System::s_xHandler.IsPositionInWaypoint(*m_pxBrain->m_pxMyServerActor->GetPosition())) {
        RefreshRoute(xEntityPos);
    } else if (m_fRouteRefreshalTimer > 1.0f) {
        Simp_ServerEntity_Actor *pxMyActor = m_pxBrain->m_pxMyServerActor;
        Asura_Vector_3 xMyPos = *pxMyActor->GetPosition();
        if (!m_xCurrentDestination.ApproximatelyEquals(Asura_Maths::ZeroVector3, 0.000001f)) {
            Asura_Vector_3 xMyVel = *pxMyActor->GetVelocity();
            xMyVel.Normalise();
            Asura_Vector_3 xActorToDest = m_xCurrentDestination - xMyPos;
            xActorToDest.Normalise();
            if (xMyVel * xActorToDest < -0.5f)
                RefreshRoute(m_xFinalDestination);
        }
    }
}

// Moves along the route while the actor can move and isn't blocking.
void Axon_Project_Behaviour_Shared_GetToPosition::PerFrameUpdate(const float fTimeslice)
{
    if (!m_pxBrain->m_bCanMove)
        return;
    if (m_pxBrain->m_pxMyServerActor->m_bIsBlocking)
        return;
    if (m_bIsInError || m_bIsFinished)
        return;
    MoveAlongRoute(fTimeslice);
}

// Route following. Next waypoint counts as reached once the actor is inside it; jump and ladder links go through
// their moves; steers towards the current destination at walk or run.
void Axon_Project_Behaviour_Shared_GetToPosition::MoveAlongRoute(const float fTimeslice)
{
    if (m_iRouteLength <= 0) {
        m_pxBrain->StandStill();
        ResetRouteFollowingParameters(true);
        m_bIsInError = true;
        return;
    }
    const Asura_Vector_3 &xOurPosition = *m_pxBrain->m_pxMyServerActor->GetPosition();
    Axon_Project_Route_Manager::UpdateCurrentWaypoint(xOurPosition, m_usCurrentWaypoint);
    Asura_AI_Navigation_Handler *pxNavHandler = Axon_Project_Route_Manager::GetCurrentNavHandler();
    if (!pxNavHandler) {
        m_pxBrain->StandStill();
        m_bIsInError = true;
        return;
    }
    if (m_eState != MOVING_TO_DESTINATION && m_eState != IN_FINAL_WAYPOINT && m_eState != AT_DESTINATION &&
        pxNavHandler->IsPositionInWaypoint(xOurPosition, m_pxRouteMemory[m_iRouteLength - 1]))
        EnteredFinalWaypoint();

    if (m_eState != START_JUMP && m_eState != JUMPING && m_eState != HEADING_TO_JUMP_NODE &&
        m_iRoutePositionIndex <= m_iRouteLength - 2) {
        const Asura_AI_NavVertex *const pxThisWaypoint = pxNavHandler->GetWaypoint(m_pxRouteMemory[m_iRoutePositionIndex]);
        const Asura_AI_NavVertex *const pxNextWaypoint =
            pxNavHandler->GetWaypoint(m_pxRouteMemory[m_iRoutePositionIndex + 1]);
        if ((pxThisWaypoint->m_usFlags & 0x100) && (pxNextWaypoint->m_usFlags & 0x100)) {
            for (int iConnection = 0; iConnection < pxThisWaypoint->m_ucNumConnections; iConnection++) {
                if (pxThisWaypoint->m_pxConnections[iConnection].m_usIndex ==
                        m_pxRouteMemory[m_iRoutePositionIndex + 1] &&
                    (pxThisWaypoint->m_pxConnections[iConnection].m_usFlags & 0x10)) {
                    SetCurrentDestination(pxThisWaypoint->m_xPosition);
                    m_eState = HEADING_TO_JUMP_NODE;
                    m_fStateTimer = 0.0f;
                }
            }
        }
    }

    bool bForceWalk = false;
    if (m_eState != HEADING_TO_LADDER_NODE && m_eState != GETON_LADDER && m_eState != CLIMBING_LADDER &&
        m_iRoutePositionIndex <= m_iRouteLength - 2) {
        const Asura_AI_NavVertex *const pxThisWaypoint = pxNavHandler->GetWaypoint(m_pxRouteMemory[m_iRoutePositionIndex]);
        const Asura_AI_NavVertex *const pxNextWaypoint =
            pxNavHandler->GetWaypoint(m_pxRouteMemory[m_iRoutePositionIndex + 1]);
        if ((pxThisWaypoint->m_usFlags & 0x200) && (pxNextWaypoint->m_usFlags & 0x200)) {
            for (int iConnection = 0; iConnection < pxThisWaypoint->m_ucNumConnections; iConnection++) {
                if (pxThisWaypoint->m_pxConnections[iConnection].m_usIndex ==
                        m_pxRouteMemory[m_iRoutePositionIndex + 1] &&
                    (pxThisWaypoint->m_pxConnections[iConnection].m_usFlags & 0x200)) {
                    SetCurrentDestination(pxThisWaypoint->m_xPosition);
                    m_eState = HEADING_TO_LADDER_NODE;
                    m_fStateTimer = 0.0f;
                }
            }
        }
    }

    bool bIgnoreHeight = false;
    bool bStandStill = false;
    m_fStateTimer += fTimeslice;
    switch (m_eState) {
    case BEGINNING_ROUTE:
        if (pxNavHandler->IsPositionInWaypoint(xOurPosition, m_pxRouteMemory[m_iRoutePositionIndex])) {
            const Asura_AI_NavVertex *const pxThisWaypoint =
                pxNavHandler->GetWaypoint(m_pxRouteMemory[m_iRoutePositionIndex]);
            const Asura_AI_NavVertex *const pxNextWaypoint =
                pxNavHandler->GetWaypoint(m_pxRouteMemory[m_iRoutePositionIndex + 1]);
            if (pxNavHandler->IsPositionInWaypoint(pxNextWaypoint->m_xPosition,
                                                   m_pxRouteMemory[m_iRoutePositionIndex])) {
                m_iRoutePositionIndex++;
                m_xCurrentDestination = pxNextWaypoint->m_xPosition;
            } else {
                Asura_Vector_3 xToNext = pxNextWaypoint->m_xPosition - pxThisWaypoint->m_xPosition;
                xToNext.Normalise();
                m_xCurrentDestination = pxThisWaypoint->m_xPosition + xToNext * (pxThisWaypoint->m_fRadius - 0.5f);
                m_xCurrentDestination.y = pxThisWaypoint->m_xPosition.y;
            }
            if (!(pxThisWaypoint->m_usFlags & 0x2000) && !(pxNextWaypoint->m_usFlags & 0x2000)) {
                Asura_Vector_3 xToNext = pxNextWaypoint->m_xPosition - xOurPosition;
                xToNext.Normalise();
                Asura_Vector_3 xSideways = xToNext ^ m_xSidewaysVector;
                m_xCurrentDestination = m_xCurrentDestination + xSideways * m_fPathOffset * pxNextWaypoint->m_fRadius;
            }
        } else {
            m_xCurrentDestination = pxNavHandler->GetWaypoint(m_pxRouteMemory[m_iRoutePositionIndex])->m_xPosition;
        }
        m_pxBrain->m_xCurrentDestination = m_xCurrentDestination;
        m_eState = EN_ROUTE;
        m_fStateTimer = 0.0f;
        break;
    case START_JUMP: {
        const Asura_AI_NavVertex *const pxJumpWaypoint =
            pxNavHandler->GetWaypoint(m_pxRouteMemory[m_iRoutePositionIndex + 1]);
        m_pxBrain->StandStill();
        m_fJumpWaitTimer -= fTimeslice;
        if (m_fJumpWaitTimer > 0.0f)
            break;
        if (!CanLandAt(m_pxBrain->m_pxMyServerActor->m_pxDynamicObject, pxJumpWaypoint->m_xPosition)) {
            m_fJumpWaitTimer = 0.2f + 0.3f * Asura_Random::GetFloat();
        } else {
            m_iRoutePositionIndex++;
            Asura_Message *pxMessage = Asura_Network::CreateMessage(SIMP_MSGID_MOVE_START, sizeof(Simp_Msg_Move_Start), 0, 0);
            if (pxMessage) {
                Simp_Msg_Move_Start *pxStart = (Simp_Msg_Move_Start *)pxMessage->m_pData;
                if (pxStart) {
                    pxStart->m_uStartFlags = 0;
                    pxStart->m_uID = 0xE4FED4B8;    // "Simp_NPC_Move_Jump"
                    pxStart->m_uMsgFlags = 0;
                    pxStart->m_bForceAbort = true;
                    pxStart->m_bJumpDown = (unsigned int)pxJumpWaypoint->m_usFlags >> 15;
                    pxStart->m_xTargetPosition = pxJumpWaypoint->m_xPosition;
                }
                pxMessage->To = ASURA_GUID_MY_CLIENT_ENTITIES;
                pxMessage->From = m_pxBrain->m_uOwnerGuid;
                pxMessage->UseGuaranteedDelivery();
                Asura_Network::Send(pxMessage, true, true);
            }
            m_eState = JUMPING;
            m_fStateTimer = 0.0f;
            if (pxJumpWaypoint) {
                SetCurrentDestination(pxJumpWaypoint->m_xPosition);
                break;
            }
            m_pxBrain->StandStill();
            m_bIsInError = true;
            return;
        }
        break;
    }
    case GETON_LADDER: {
        Asura_Bounding_Box xBB = m_pxBrain->m_pxMyServerActor->m_pxDynamicObject->GetBoundingBox();
        Asura_Attractor_System::s_pxInstance->CollectAttractors(xBB, _LadderAttractor_Callback, this);
        if (m_uLadderAttractorID == 0xFFFFFFFF) {
            m_pxBrain->StandStill();
            m_bIsInError = true;
            return;
        }
        m_iRoutePositionIndex++;
        const Asura_AI_NavVertex *const pxLadderWaypoint =
            pxNavHandler->GetWaypoint(m_pxRouteMemory[m_iRoutePositionIndex]);
        m_pxBrain->StandStill();
        Asura_Message *pxMessage = Asura_Network::CreateMessage(SIMP_MSGID_MOVE_START, sizeof(Simp_Msg_Move_Attractor_Start), 0, 0);
        if (pxMessage) {
            Simp_Msg_Move_Attractor_Start *pxStart = (Simp_Msg_Move_Attractor_Start *)pxMessage->m_pData;
            if (pxStart) {
                pxStart->m_uAttractorID = m_uLadderAttractorID;
                pxStart->m_uAttractorHandlerHash = 0;
                pxStart->m_uID = 0xEA7A582C;    // "Simp_NPC_Move_LadderEnter"
                pxStart->m_uMsgFlags = 0;
                pxStart->m_uStartFlags = 0;
                pxStart->m_bForceAbort = true;
            }
            pxMessage->To = ASURA_GUID_MY_CLIENT_ENTITIES;
            pxMessage->From = m_pxBrain->m_uOwnerGuid;
            pxMessage->UseGuaranteedDelivery();
            Asura_Network::Send(pxMessage, true, true);
        }
        m_uLadderAttractorID = 0xFFFFFFFF;
        m_eState = CLIMBING_LADDER;
        m_fStateTimer = 0.0f;
        if (pxLadderWaypoint) {
            SetCurrentDestination(pxLadderWaypoint->m_xPosition);
            break;
        }
        m_pxBrain->StandStill();
        m_bIsInError = true;
        return;
    }
    case HEADING_TO_LADDER_NODE:
        bForceWalk = true;
        if (Axon_Project_Route_Manager::AtTargetPosition(xOurPosition, m_xCurrentDestination,
                Axon_Project_Tactical_System::s_fLadderPositionThreshold, false)) {
            m_eState = GETON_LADDER;
            m_fStateTimer = 0.0f;
            m_pxBrain->StandStill();
            m_pxBrain->m_pxTacticalSystem->m_bUseCharAvoid = false;
            m_bCharAvoidDisabled = true;
        }
        break;
    case HEADING_TO_JUMP_NODE: {
        const Asura_AI_NavVertex *const pxWaypoint = pxNavHandler->GetWaypoint(m_pxRouteMemory[m_iRoutePositionIndex]);
        if (pxWaypoint && (pxWaypoint->m_usFlags & 0x80))
            bIgnoreHeight = true;
        if (Axon_Project_Route_Manager::AtTargetPosition(xOurPosition, m_xCurrentDestination,
                Axon_Project_Tactical_System::s_fJumpPositionThreshold, bIgnoreHeight)) {
            m_eState = START_JUMP;
            m_fStateTimer = 0.0f;
            m_pxBrain->StandStill();
            m_bCharAvoidDisabled = true;
            m_pxBrain->m_pxTacticalSystem->m_bUseCharAvoid = false;
        }
        break;
    }
    case JUMPING:
    case CLIMBING_LADDER:
        if (m_pxBrain->IsMoveInProgress()) {
            m_eState = EN_ROUTE;
            m_fStateTimer = 0.0f;
        } else {
            m_pxBrain->StandStill();
        }
        break;
    case EN_ROUTE: {
        float fThreshold = m_bMakingSharpTurn ? 0.3f : m_fTargetReachedThreshold;
        const Asura_AI_NavVertex *const pxWaypoint = pxNavHandler->GetWaypoint(m_pxRouteMemory[m_iRoutePositionIndex]);
        if (pxWaypoint && (pxWaypoint->m_usFlags & 0x80))
            bIgnoreHeight = true;
        if (!Axon_Project_Route_Manager::AtTargetPosition(xOurPosition, m_xCurrentDestination, fThreshold,
                bIgnoreHeight))
            break;
        if (m_bCharAvoidDisabled) {
            m_bCharAvoidDisabled = false;
            m_pxBrain->m_pxTacticalSystem->m_bUseCharAvoid = true;
        }
        m_bMakingSharpTurn = false;
        if (m_iRoutePositionIndex == m_iRouteLength - 1) {
            EnteredFinalWaypoint();
            break;
        }
        const Asura_AI_NavVertex *const pxThisWaypoint = pxNavHandler->GetWaypoint(m_pxRouteMemory[m_iRoutePositionIndex]);
        m_iRoutePositionIndex++;
        const Asura_AI_NavVertex *const pxNextWaypoint = pxNavHandler->GetWaypoint(m_pxRouteMemory[m_iRoutePositionIndex]);
        if (pxNextWaypoint) {
            if (!(pxThisWaypoint->m_usFlags & 0x2000) && !(pxNextWaypoint->m_usFlags & 0x2000)) {
                Asura_Vector_3 xToNext = pxNextWaypoint->m_xPosition - xOurPosition;
                xToNext.Normalise();
                Asura_Vector_3 xSideways = xToNext ^ m_xSidewaysVector;
                m_xCurrentDestination = pxNextWaypoint->m_xPosition + xSideways * m_fPathOffset * pxNextWaypoint->m_fRadius;
            } else {
                m_xCurrentDestination = pxNextWaypoint->m_xPosition;
            }
            m_pxBrain->m_xCurrentDestination = m_xCurrentDestination;
            if (m_iRoutePositionIndex != m_iRouteLength - 1) {
                const Asura_AI_NavVertex *const pxFollowingWaypoint =
                    pxNavHandler->GetWaypoint(m_pxRouteMemory[m_iRoutePositionIndex + 1]);
                if (pxFollowingWaypoint) {
                    Asura_Vector_3 xToDestination = m_xCurrentDestination - *m_pxBrain->m_pxMyServerActor->GetPosition();
                    Asura_Vector_3 xDestinationToFollowing = pxFollowingWaypoint->m_xPosition - m_xCurrentDestination;
                    xToDestination.Normalise();
                    xDestinationToFollowing.Normalise();
                    if (xToDestination * xDestinationToFollowing < 0.25f)
                        m_bMakingSharpTurn = true;
                }
            }
            break;
        }
        m_pxBrain->StandStill();
        m_bIsInError = true;
        return;
    }
    case MOVING_TO_DESTINATION: {
        const Asura_AI_NavVertex *const pxWaypoint = pxNavHandler->GetWaypoint(m_pxRouteMemory[m_iRoutePositionIndex]);
        if (pxWaypoint && (pxWaypoint->m_usFlags & 0x80))
            bIgnoreHeight = true;
        if (Axon_Project_Route_Manager::AtTargetPosition(xOurPosition, m_xCurrentDestination, m_fTargetReachedThreshold,
                bIgnoreHeight)) {
            m_eState = AT_DESTINATION;
            m_fStateTimer = 0.0f;
            if (m_bStopAtEnd)
                m_pxBrain->StandStill();
            ResetRouteFollowingParameters(true);
            m_bIsFinished = true;
            return;
        }
        if (m_fStateTimer > Axon_Project_Tactical_System::s_fUnableToMoveDuration) {
            bStandStill = true;
            m_fStateTimer = 0.0f;
        }
        break;
    }
    case IN_FINAL_WAYPOINT: {
        const Asura_AI_NavVertex *const pxWaypoint = pxNavHandler->GetWaypoint(m_pxRouteMemory[m_iRoutePositionIndex]);
        if (pxWaypoint && (pxWaypoint->m_usFlags & 0x80))
            bIgnoreHeight = true;
        if (Axon_Project_Route_Manager::AtTargetPosition(xOurPosition, m_xCurrentDestination, m_fTargetReachedThreshold,
                bIgnoreHeight)) {
            SetCurrentDestination(m_xFinalDestination);
            m_eState = MOVING_TO_DESTINATION;
            m_fStateTimer = 0.0f;
        } else if (m_fStateTimer > Axon_Project_Tactical_System::s_fUnableToMoveDuration) {
            bStandStill = true;
            m_fStateTimer = 0.0f;
        }
        break;
    }
    case AT_DESTINATION:
        return;
    default:
        m_pxBrain->StandStill();
        m_bIsInError = true;
        return;
    }

    if (m_pxBrain->IsMoveInProgress() || m_bCharAvoidDisabled)
        return;
    m_fUnableToMoveTimer += fTimeslice;
    if (m_fUnableToMoveTimer > Axon_Project_Tactical_System::s_fUnableToMoveDuration) {
        m_fUnableToMoveTimer = 0.0f;
        float fTargetRange = (xOurPosition - m_xCurrentDestination).Magnitude();
        if (Asura_Maths::Abs(fTargetRange - m_fTargetRange4SecsAgo) < 1.0f &&
            xOurPosition.ApproximatelyEquals(m_xPosition4SecsAgo, 4.0f)) {
            m_pxBrain->StandStill();
            ResetRouteFollowingParameters(true);
            m_bIsInError = true;
            return;
        }
        m_xPosition4SecsAgo = xOurPosition;
        m_fTargetRange4SecsAgo = fTargetRange;
    }

    Asura_Vector_3 xToTarget2D = m_xCurrentDestination - xOurPosition;
    xToTarget2D.y = 0.0f;
    xToTarget2D.Normalise();
    Asura_Matrix_3x3 xOurOrientation = *m_pxBrain->m_pxMyServerActor->GetOrientation();
    Asura_Vector_3 xForwardVector2D(xOurOrientation.e13, 0.0f, xOurOrientation.e33);
    xForwardVector2D.Normalise();
    if (m_bStrafe) {
        m_pxBrain->SetStrafeControl(true, xToTarget2D);
        bStandStill = false;
    } else {
        if (m_bUseLardLadLinks && xForwardVector2D * xToTarget2D < 0.5f) {
            m_pxBrain->m_xCurrentDestination = m_xCurrentDestination;
            m_bIsInError = true;
            return;
        }
        m_pxBrain->m_pxTacticalSystem->RotateToDirection(xToTarget2D, fTimeslice, 1.0f);
        if (!bStandStill) {
            bStandStill = true;
            bool bSlowAndTurning = false;
            if (xForwardVector2D * xToTarget2D < 0.95f) {
                if (m_pxBrain->m_pxMyServerActor->GetVelocity()->MagnitudeSquared() < 0.01f)
                    bSlowAndTurning = true;
            }
            if (!bSlowAndTurning && !(xForwardVector2D * xToTarget2D < -0.9f))
                bStandStill = false;
        }
    }
    if (m_eState == JUMPING) {
        m_pxBrain->SetLinVelocity(Asura_Maths::ZeroVector3);
    } else if (bStandStill) {
        m_pxBrain->StandStill();
    } else if (m_bFlee) {
        m_pxBrain->m_uCodeAnimFlags &= ~4;
        m_pxBrain->m_uCodeAnimFlags &= ~8;
        m_pxBrain->m_uCodeAnimFlags |= 0x1000;
    } else if (m_bWalkDontRun || bForceWalk) {
        m_pxBrain->m_uCodeAnimFlags &= ~4;
        m_pxBrain->m_uCodeAnimFlags &= ~0x1000;
        m_pxBrain->m_uCodeAnimFlags |= 8;
    } else {
        m_pxBrain->m_uCodeAnimFlags &= ~0x1000;
        m_pxBrain->m_uCodeAnimFlags &= ~8;
        m_pxBrain->m_uCodeAnimFlags |= 4;
    }
}

void Axon_Project_Behaviour_Shared_GetToPosition::EnteredFinalWaypoint()
{
    const Asura_Vector_3 *pxOurPosition;
    Asura_AI_Navigation_Handler *pxNavHandler = Axon_Project_Route_Manager::GetCurrentNavHandler();
    pxOurPosition = m_pxBrain->m_pxMyServerActor->GetPosition();
    if (!((!m_bUseWaypointWeights || Asura_Random::GetInt(0, 3) != 0) && m_bUseWaypointWeights) &&
        pxNavHandler->IsPositionInWaypoint(m_xFinalDestination, m_pxRouteMemory[m_iRouteLength - 1])) {
        m_xCurrentDestination = m_xFinalDestination;
        m_eState = MOVING_TO_DESTINATION;
        m_fStateTimer = 0.0f;
    } else {
        if (m_bUseWaypointWeights && Axon_Project_Route_Manager::s_bEnableWaypointWeights) {
            const Asura_AI_NavVertex *pxWaypoint = pxNavHandler->GetWaypoint(m_pxRouteMemory[m_iRouteLength - 1]);
            Asura_Vector_3 xTarget = m_xFinalDestination;
            if (!pxNavHandler->IsPositionInWaypoint(m_xFinalDestination, m_pxRouteMemory[m_iRouteLength - 1]))
                xTarget = pxWaypoint->m_xPosition;
            Asura_Vector_3 xAxis(0.0f, -1.0f, 0.0f);
            float fOffset = Asura_Random::GetFloat(0.5f, 0.9f);
            Asura_Vector_3 xToTarget = xTarget - *pxOurPosition;
            xToTarget.Normalise();
            Asura_Vector_3 xSideways = xToTarget ^ xAxis;
            Asura_Vector_3 xSide1 = xTarget + xSideways * fOffset * pxWaypoint->m_fRadius;
            xAxis = Asura_Vector_3(0.0f, 1.0f, 0.0f);
            xSideways = xToTarget ^ xAxis;
            Asura_Vector_3 xSide2 = xTarget + xSideways * fOffset * pxWaypoint->m_fRadius;
            Asura_Vector_3 xToSide1 = xSide1 - *pxOurPosition;
            float fSide1DistSq = xToSide1.MagnitudeSquared();
            Asura_Vector_3 xToSide2 = xSide2 - *pxOurPosition;
            float fSide2DistSq = xToSide2.MagnitudeSquared();
            if (fSide1DistSq <= fSide2DistSq)
                m_xCurrentDestination = xSide1;
            else
                m_xCurrentDestination = xSide2;
        } else {
            m_xCurrentDestination = pxNavHandler->GetWaypoint(m_pxRouteMemory[m_iRouteLength - 1])->m_xPosition;
        }
        m_eState = IN_FINAL_WAYPOINT;
        m_fStateTimer = 0.0f;
    }
    m_pxBrain->m_xCurrentDestination = m_xCurrentDestination;
}

void Axon_Project_Behaviour_Shared_GetToPosition::ResetRouteFollowingParameters(const bool bStandingStill)
{
    m_eState = UNSET;
    SetCurrentDestination(Asura_Maths::ZeroVector3);
    m_iRoutePositionIndex = 0;
    m_fUnableToMoveTimer = 0.0f;
    if (bStandingStill) {
        m_xPosition4SecsAgo = *m_pxBrain->m_pxMyServerActor->GetPosition();
        m_fTargetRange4SecsAgo = 1e30f;
    }
}

// Route plan: actor's current waypoint (or the first neighbour it can reach) -> destination's waypoint, or the
// first connected non-ladder one. Destination inside the actor's own waypoint and directly reachable: one-waypoint
// route.
bool Axon_Project_Behaviour_Shared_GetToPosition::SetRoute()
{
    unsigned short *pxMemory = (unsigned short *)Axon_Project_Route_Manager::s_pxPreAllocatedRouteBuffer;
    if (!pxMemory)
        return false;
    FreeRouteMemory();

    Asura_Vector_3 xOurVelocity = Asura_Maths::ZeroVector3;
    m_pxBrain->GetActorVelocity(xOurVelocity);
    ResetRouteFollowingParameters(xOurVelocity.MagnitudeSquared() < 0.01f);
    m_eState = BEGINNING_ROUTE;
    unsigned short usDestWaypoint =
        Asura_AI_Navigation_System::s_xHandler.FindWaypointNearestTo(m_xFinalDestination, 251, false, true, true);
    const Asura_Vector_3 &xOurPosition = *m_pxBrain->m_pxMyServerActor->GetPosition();
    Axon_Project_Route_Manager::UpdateCurrentWaypoint(xOurPosition, m_usCurrentWaypoint);
    const Asura_AI_NavVertex *pxCurrentWaypoint =
        Asura_AI_Navigation_System::s_xHandler.GetWaypoint(m_usCurrentWaypoint);
    if (!pxCurrentWaypoint)
        return false;
    if ((pxCurrentWaypoint->m_xPosition - xOurPosition).MagnitudeSquared() >=
        Axon_Project_Tactical_System::s_fTooFarFromWaypointsSq)
        return false;

    if (Asura_AI_Navigation_System::s_xHandler.IsPositionInWaypoint(m_xFinalDestination, m_usCurrentWaypoint)) {
        Asura_Vector_3 xToDest = m_xFinalDestination - xOurPosition;
        Asura_Physics_Object *pxActorPhysicsObject = m_pxBrain->m_pxMyServerActor->m_pxDynamicObject;
        Asura_OBB xOBB(pxActorPhysicsObject->GetCollisionObject()->GetBoundingBox());
        Asura_AVector3 xFromPosition(xOurPosition + Asura_Vector_3(0.0f, -xOBB.GetHalfExtentY(), 0.0f));
        Asura_AVector3 xPositionOffset(xToDest);
        Asura_Physics_MovementQuery xMQInput(xFromPosition, xPositionOffset, xOBB,
            Asura_Physics_MovementQuery::ASURA_PMQCP_OBB, pxActorPhysicsObject->GetFlagsOfPolysToIgnore(), false,
            true, true, false, true, false, 0xFFFFFFFF, 0xFFFFFFFF);
        xMQInput.SetHandleToIgnore(m_pxBrain->m_pxMyServerActor->GetPhysicsObjectHandle());
        Asura_Physics_MovementQuery_Results xResults(xMQInput);
        Asura_AVector3 xToPosition(m_xFinalDestination + Asura_Vector_3(0.0f, -xOBB.GetHalfExtentY(), 0.0f));
        if (!xResults.GetEndPosition().ApproximatelyEquals(xToPosition, 0.3f))
            return false;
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
        if (Axon_Project_Route_Manager::s_bEnableWaypointWeights) {
            for (int i = 0; i < m_iRouteLength - 1; i++)
                Asura_AI_Navigation_System::s_xHandler.AddWaypointWeight(m_pxRouteMemory[i],
                    Axon_Project_Route_Manager::s_uRouteWaypointWeightAddition);
            m_bWaypointWeightsAdded = true;
        }
        return true;
    }

    const Asura_AI_NavVertex *pxDestWaypoint = Asura_AI_Navigation_System::s_xHandler.GetWaypoint(usDestWaypoint);
    if (!pxDestWaypoint)
        return false;
    m_usDestWaypoint = usDestWaypoint;
    if (!Asura_AI_Navigation_System::s_xHandler.IsPositionInWaypoint(m_xFinalDestination)) {
        Asura_Vector_3 xDirection = m_xFinalDestination - pxDestWaypoint->m_xPosition;
        xDirection.Normalise();
        m_xFinalDestination = pxDestWaypoint->m_xPosition + xDirection * (pxDestWaypoint->m_fRadius - 0.5f);
    }
    m_xFinalDestination.y = pxDestWaypoint->m_xPosition.y;
    m_usStartWaypoint = Asura_AI_Navigation_System::s_xHandler.FindWaypointNearestTo(xOurPosition, 251, false, true, true);
    m_iRoutePositionIndex = 0;
    Asura_Physics_Object *pxActorPhysicsObject = m_pxBrain->m_pxMyServerActor->m_pxDynamicObject;
    const Asura_AI_NavVertex *pxOurCurrentWaypoint = Asura_AI_Navigation_System::s_xHandler.GetWaypoint(m_usStartWaypoint);
    const Asura_AI_NavVertex *pxOurStartWaypoint = Asura_AI_Navigation_System::s_xHandler.GetWaypoint(m_usStartWaypoint);
    unsigned int uNumConnections = pxOurStartWaypoint->m_ucNumConnections;
    unsigned int uConnectionIndex = 0;
    bool bModifiedStartingWaypoint = false;
    bool bWaypointInvalid = false;
    while ((pxOurStartWaypoint->m_usFlags & 0x400) || bWaypointInvalid) {
        bModifiedStartingWaypoint = true;
        bWaypointInvalid = false;
        if (uConnectionIndex == uNumConnections)
            return false;
        m_usStartWaypoint = pxOurCurrentWaypoint->m_pxConnections[uConnectionIndex++].m_usIndex;
        pxOurStartWaypoint = Asura_AI_Navigation_System::s_xHandler.GetWaypoint(m_usStartWaypoint);
        Asura_Vector_3 xToWaypoint = pxOurStartWaypoint->m_xPosition - xOurPosition;
        Asura_Bounding_Box xBB;
        xBB.SetToPoint(Asura_Vector_3(0.0f, 0.0f, 0.0f));
        xBB.Grow(0.01f);
        Asura_OBB xOBB(xBB);
        Asura_AVector3 xFromPosition(xOurPosition + Asura_Vector_3(0.0f, -0.1f, 0.0f));
        Asura_AVector3 xPositionOffset(xToWaypoint);
        Asura_Physics_MovementQuery xMQInput(xFromPosition, xPositionOffset, xOBB,
            Asura_Physics_MovementQuery::ASURA_PMQCP_OBB, pxActorPhysicsObject->GetFlagsOfPolysToIgnore(), true,
            true, true, false, true, false, 0xFFFFFFFF, 0xFFFFFFFF);
        xMQInput.SetHandleToIgnore(m_pxBrain->m_pxMyServerActor->GetPhysicsObjectHandle());
        Asura_Physics_MovementQuery_Results xResults(xMQInput);
        Asura_AVector3 xToPosition(pxOurStartWaypoint->m_xPosition);
        if (!xResults.GetEndPosition().ApproximatelyEquals(xToPosition, 0.1f))
            bWaypointInvalid = true;
    }
    if (m_bUseLardLadLinks && !CheckStartingWaypointForLardLadLinks())
        bModifiedStartingWaypoint = true;

    unsigned int uPathFindingFlags = 0;
    m_pxBrain->SetPathFindingFlags(uPathFindingFlags);
    Axon_Project_Route_Manager::SetRouteDestination(m_usDestWaypoint);
    if (m_bUseLardLadLinks) {
        Asura_AI_Navigation_System::s_xHandler.FindRouteCustom(pxMemory, m_iRouteLength,
            Axon_Project_Route_Manager::s_iLargestRouteLength, m_usStartWaypoint, m_usDestWaypoint, uPathFindingFlags,
            Axon_Project_Route_Manager::GoalCostEstimateFunction, Asura_AI_Navigation_System::DefaultTraversalCostFunction,
            Axon_Project_Route_Manager::GoalAchievedFunction, Axon_Project_Route_Manager::LardLadLinkFlagsTestFunction);
    } else if (m_bFollowActorRange) {
        Axon_Project_Route_Manager::SetFollowActorRequiredRangeSq(m_fFollowActorRequiredRangeSq);
        Asura_AI_Navigation_System::s_xHandler.FindRouteCustom(pxMemory, m_iRouteLength,
            Axon_Project_Route_Manager::s_iLargestRouteLength, m_usStartWaypoint, m_usDestWaypoint, uPathFindingFlags,
            Axon_Project_Route_Manager::GoalCostEstimateFunction, Asura_AI_Navigation_System::DefaultTraversalCostFunction,
            Axon_Project_Route_Manager::FollowActorGoalAchievedFunction, Axon_Project_Route_Manager::LinkFlagsTestFunction);
        if (m_iRouteLength > 0)
            m_xFinalDestination = Asura_AI_Navigation_System::s_xHandler.GetWaypoint(pxMemory[m_iRouteLength - 1])->m_xPosition;
    } else {
        Asura_AI_Navigation_System::s_xHandler.FindRouteCustom(pxMemory, m_iRouteLength,
            Axon_Project_Route_Manager::s_iLargestRouteLength, m_usStartWaypoint, m_usDestWaypoint, uPathFindingFlags,
            Axon_Project_Route_Manager::GoalCostEstimateFunction, Asura_AI_Navigation_System::DefaultTraversalCostFunction,
            Axon_Project_Route_Manager::GoalAchievedFunction, Axon_Project_Route_Manager::LinkFlagsTestFunction);
    }
    Axon_Project_Route_Manager::ResetRouteDestination();
    if (!m_bUseWaypointWeights)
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
        m_pxRouteMemory = (unsigned short *)Axon_Project_Route_Manager::AllocateMemory(m_iRouteLength, iSizeAllocated);
        if (!m_pxRouteMemory)
            return false;
        Asura_Mem::Platform_Copy(m_pxRouteMemory, pxMemory, iSizeAllocated);
        if (Axon_Project_Route_Manager::s_bEnableWaypointWeights) {
            for (int i = 0; i < m_iRouteLength - 1; i++)
                Asura_AI_Navigation_System::s_xHandler.AddWaypointWeight(m_pxRouteMemory[i],
                    Axon_Project_Route_Manager::s_uRouteWaypointWeightAddition);
            m_bWaypointWeightsAdded = true;
        }
        return true;
    }
    return false;
}

// Distance along the route from the actor to the final destination.
float Axon_Project_Behaviour_Shared_GetToPosition::GetRouteLength() const
{
    float fLength = 0.0f;
    if (m_iRouteLength <= 0)
        return 0.0f;
    Asura_AI_Navigation_Handler *pxNavHandler = Axon_Project_Route_Manager::GetCurrentNavHandler();
    if (!pxNavHandler)
        return fLength;
    int i = 0;
    Asura_Vector_3 xCurrentPosition = *m_pxBrain->m_pxMyServerActor->GetPosition();
    Asura_Vector_3 xPreviousPosition = xCurrentPosition;
    for (; i < m_iRouteLength - 1; i++) {
        if (i > 0 || !pxNavHandler->IsPositionInWaypoint(xCurrentPosition, m_pxRouteMemory[i])) {
            xCurrentPosition = Asura_AI_Navigation_System::s_xHandler.GetWaypoint(m_pxRouteMemory[i])->m_xPosition;
            fLength += (xCurrentPosition - xPreviousPosition).Magnitude();
            xPreviousPosition = xCurrentPosition;
        }
    }
    fLength += (m_xFinalDestination - xPreviousPosition).Magnitude();
    return fLength;
}

bool Axon_Project_Behaviour_Shared_GetToPosition::CheckStartingWaypointForLardLadLinks()
{
    const Asura_AI_NavVertex *const pxStartWaypoint = Asura_AI_Navigation_System::s_xHandler.GetWaypoint(m_usStartWaypoint);
    unsigned int uNumConnections = pxStartWaypoint->m_ucNumConnections;
    for (unsigned int i = 0; i < uNumConnections; i++) {
        if (!Axon_Project_Route_Manager::LardLadLinkFlagsTestFunction(pxStartWaypoint->m_pxConnections[i].m_usFlags, 0))
            return true;
    }
    for (unsigned int i = 0; i < uNumConnections; i++) {
        const Asura_AI_NavVertex *pxNeighbour =
            Asura_AI_Navigation_System::s_xHandler.GetWaypoint(pxStartWaypoint->m_pxConnections[i].m_usIndex);
        if (pxNeighbour) {
            unsigned int uNumNeighbourConnections = pxNeighbour->m_ucNumConnections;
            for (unsigned int j = 0; j < uNumNeighbourConnections; j++) {
                if (!Axon_Project_Route_Manager::LardLadLinkFlagsTestFunction(
                        pxNeighbour->m_pxConnections[j].m_usFlags, 0)) {
                    m_usStartWaypoint = pxStartWaypoint->m_pxConnections[i].m_usIndex;
                    return false;
                }
            }
        }
    }
    m_bIsInError = true;
    return true;
}

Axon_Project_Behaviour_Shared_GetAwayFromPosition::Axon_Project_Behaviour_Shared_GetAwayFromPosition(
    Axon_Project_Brain *pxBrain)
    : Axon_Project_Behaviour(pxBrain, 1001), m_eState(UNSET), m_xAwayFromPosition(Asura_Maths::ZeroVector3),
      m_xCurrentDestination(Asura_Maths::ZeroVector3), m_xFinalDestination(Asura_Maths::ZeroVector3), m_fRange(0.0f),
      m_usCurrentWaypoint(0), m_uTargetGuid(ASURA_GUID_UNREGISTERED), m_xInitialTargetPosition(Asura_Maths::ZeroVector3),
      m_fRouteRefreshalTimer(0.0f), m_uGetAwayFlags(0), m_iRouteLength(0), m_iRoutePositionIndex(0),
      m_pxRouteMemory(0), m_fUnableToMoveTimer(0.0f), m_fTargetRange4SecsAgo(1e30f),
      m_xPosition4SecsAgo(Asura_Maths::ZeroVector3)
{
}

Axon_Project_Behaviour_Shared_GetAwayFromPosition::~Axon_Project_Behaviour_Shared_GetAwayFromPosition()
{
    if (m_pxRouteMemory)
        Axon_Project_Route_Manager::DeallocateMemory(m_pxRouteMemory);
}

// The creating movement message gives the position to get away from, the range and the movement flags.
bool Axon_Project_Behaviour_Shared_GetAwayFromPosition::HandleMessage(const Asura_Message *pxMessage)
{
    switch (pxMessage->GetMsgID()) {
    case SIMP_MSGID_CREATE_MOVEMENT_BEHAVIOUR: {
        const Axon_Msg_Create_Movement_Behaviour *pxData =
            (const Axon_Msg_Create_Movement_Behaviour *)pxMessage->m_pData;
        if (pxData) {
            m_xAwayFromPosition = pxData->m_xPosition;
            m_fRange = pxData->m_fRange;
            m_uTargetGuid = pxData->m_uTargetGuid;
            m_bStopAtEnd = pxData->m_bStopAtEnd;
            m_bWalkDontRun = pxData->m_bWalkDontRun;
            m_bStrafe = pxData->m_bStrafe;
            Simp_ServerEntity_PhysicalObject *pxEntity = Simp_ServerEntity_PhysicalObject::FindEntity(m_uTargetGuid);
            if (pxEntity)
                m_xInitialTargetPosition = *pxEntity->GetPosition();
        }
        return true;
    }
    }
    return false;
}

// Plans a route from the actor's current waypoint to one far enough from the threat.
bool Axon_Project_Behaviour_Shared_GetAwayFromPosition::SetRoute()
{
    unsigned short *pxMemory = (unsigned short *)Axon_Project_Route_Manager::s_pxPreAllocatedRouteBuffer;
    if (!pxMemory)
        return false;
    Axon_Project_Route_Manager::UpdateCurrentWaypoint(*m_pxBrain->m_pxMyServerActor->GetPosition(), m_usCurrentWaypoint);
    Asura_AI_Navigation_Handler *pxNavHandler = Axon_Project_Route_Manager::GetCurrentNavHandler();
    if (!pxNavHandler)
        return false;
    const Asura_Vector_3 *pxOurPosition = m_pxBrain->m_pxMyServerActor->GetPosition();
    if ((pxNavHandler->GetWaypoint(m_usCurrentWaypoint)->m_xPosition - *pxOurPosition).MagnitudeSquared() >=
        Axon_Project_Tactical_System::s_fTooFarFromWaypointsSq)
        return false;
    Asura_Vector_3 xOurVelocity = Asura_Maths::ZeroVector3;
    m_pxBrain->GetActorVelocity(xOurVelocity);
    ResetRouteFollowingParameters(xOurVelocity.MagnitudeSquared() < 0.01f);
    m_eState = BEGINNING_ROUTE;
    unsigned int uPathFindingFlags = 0;
    if (m_pxBrain->m_bCanFall)
        uPathFindingFlags |= 1;
    if (m_pxBrain->m_bCanFallFar)
        uPathFindingFlags |= 2;
    Axon_Project_Route_Manager::SetThreatPositionAndRequiredRange(m_xAwayFromPosition, m_fRange);
    Axon_Project_Route_Manager::SetAIPosition(*m_pxBrain->m_pxMyServerActor->GetPosition());
    pxNavHandler->FindRouteCustom(pxMemory, m_iRouteLength, Axon_Project_Route_Manager::s_iLargestRouteLength,
        m_usCurrentWaypoint, uPathFindingFlags, Axon_Project_Route_Manager::AwayFromThreatGoalCostEstimate,
        Axon_Project_Route_Manager::AwayFromTraversalCostFunction,
        Axon_Project_Route_Manager::AwayFromThreatGoalAchievedFunction, Axon_Project_Route_Manager::LinkFlagsTestFunction);
    Axon_Project_Route_Manager::ResetThreatPositionAndRequiredRange();
    Axon_Project_Route_Manager::ResetAIPosition();
    Axon_Project_Route_Manager::RemoveRedundantWaypointsFromRoute(pxMemory, m_iRouteLength);
    if (m_iRouteLength > 0) {
        if (m_iRouteLength == 1) {
            Asura_Vector_3 xWaypointPosition = pxNavHandler->GetWaypoint(pxMemory[0])->m_xPosition;
            if (Axon_Project_Route_Manager::AtTargetPosition(*m_pxBrain->m_pxMyServerActor->GetPosition(),
                    xWaypointPosition, 1.0f, false))
                return false;
        }
        int iSizeAllocated = 0;
        if (m_pxRouteMemory) {
            Axon_Project_Route_Manager::DeallocateMemory(m_pxRouteMemory);
            m_pxRouteMemory = 0;
        }
        m_pxRouteMemory = (unsigned short *)Axon_Project_Route_Manager::AllocateMemory(m_iRouteLength, iSizeAllocated);
        if (!m_pxRouteMemory)
            return false;
        Asura_Mem::Platform_Copy(m_pxRouteMemory, pxMemory, iSizeAllocated);
        m_xFinalDestination = pxNavHandler->GetWaypoint(m_pxRouteMemory[m_iRouteLength - 1])->m_xPosition;
        return true;
    }
    m_xFinalDestination = *m_pxBrain->m_pxMyServerActor->GetPosition();
    return false;
}

bool Axon_Project_Behaviour_Shared_GetAwayFromPosition::Activate()
{
    if (m_iRouteLength == 0) {
        return SetRoute();
    }
    return true;
}

void Axon_Project_Behaviour_Shared_GetAwayFromPosition::Deactivate()
{
    if (m_pxRouteMemory) {
        Axon_Project_Route_Manager::DeallocateMemory(m_pxRouteMemory);
        m_pxRouteMemory = 0;
    }
}

// Plans the route again when the threat has moved far enough.
void Axon_Project_Behaviour_Shared_GetAwayFromPosition::Update(const float fTimeslice)
{
    if (!m_pxBrain->m_bCanMove)
        return;
    if (m_bIsInError || m_bIsFinished || m_iRouteLength <= 0)
        return;
    m_fRouteRefreshalTimer += fTimeslice;
    if (m_pxBrain->IsMoveInProgress())
        return;
    Simp_ServerEntity_PhysicalObject *pxEntity = Simp_ServerEntity_PhysicalObject::FindEntity(m_uTargetGuid);
    if (pxEntity) {
        Asura_Vector_3 xEntityPos = *pxEntity->GetPosition();
        if (!xEntityPos.ApproximatelyEquals(m_xInitialTargetPosition, Axon_Project_Tactical_System::s_fRouteRefreshDistance) &&
            Asura_AI_Navigation_System::s_xHandler.IsPositionInWaypoint(*m_pxBrain->m_pxMyServerActor->GetPosition())) {
            m_fRouteRefreshalTimer = 0.0f;
            if (m_pxRouteMemory) {
                Axon_Project_Route_Manager::DeallocateMemory(m_pxRouteMemory);
                m_pxRouteMemory = 0;
            }
            m_iRouteLength = 0;
            m_xAwayFromPosition = xEntityPos;
            m_xInitialTargetPosition = xEntityPos;
            if (!SetRoute()) {
                m_pxBrain->StandStill();
                m_bIsInError = true;
            }
        }
    }
}

void Axon_Project_Behaviour_Shared_GetAwayFromPosition::PerFrameUpdate(const float fTimeslice)
{
    if (!m_pxBrain->m_bCanMove)
        return;
    if (m_bIsInError || m_bIsFinished)
        return;
    MoveAlongRoute(fTimeslice);
}

// Follows the route away from the threat and steers the actor towards the current destination.
void Axon_Project_Behaviour_Shared_GetAwayFromPosition::MoveAlongRoute(const float fTimeslice)
{
    if (m_iRouteLength <= 0) {
        m_pxBrain->StandStill();
        ResetRouteFollowingParameters(true);
        m_bIsInError = true;
        return;
    }
    const Asura_Vector_3 &xOurPosition = *m_pxBrain->m_pxMyServerActor->GetPosition();
    Axon_Project_Route_Manager::UpdateCurrentWaypoint(xOurPosition, m_usCurrentWaypoint);
    Asura_AI_Navigation_Handler *pxNavHandler = Axon_Project_Route_Manager::GetCurrentNavHandler();
    if (!pxNavHandler) {
        m_pxBrain->StandStill();
        m_bIsInError = true;
        return;
    }
    if (m_eState != MOVING_TO_DESTINATION && m_eState != IN_FINAL_WAYPOINT && m_eState != AT_DESTINATION &&
        pxNavHandler->IsPositionInWaypoint(xOurPosition, m_pxRouteMemory[m_iRouteLength - 1])) {
        if (pxNavHandler->IsPositionInWaypoint(m_xFinalDestination, m_pxRouteMemory[m_iRouteLength - 1])) {
            m_xCurrentDestination = m_xFinalDestination;
            m_eState = MOVING_TO_DESTINATION;
        } else {
            m_xCurrentDestination = pxNavHandler->GetWaypoint(m_pxRouteMemory[m_iRouteLength - 1])->m_xPosition;
            m_eState = IN_FINAL_WAYPOINT;
        }
        m_pxBrain->m_xCurrentDestination = m_xCurrentDestination;
    }

    bool bIgnoreHeight = false;
    switch (m_eState) {
    case BEGINNING_ROUTE:
        if (pxNavHandler->IsPositionInWaypoint(xOurPosition, m_pxRouteMemory[m_iRoutePositionIndex])) {
            const Asura_AI_NavVertex *pxThisWaypoint =
                pxNavHandler->GetWaypoint(m_pxRouteMemory[m_iRoutePositionIndex]);
            const Asura_AI_NavVertex *pxNextWaypoint =
                pxNavHandler->GetWaypoint(m_pxRouteMemory[m_iRoutePositionIndex + 1]);
            if (pxNavHandler->IsPositionInWaypoint(pxNextWaypoint->m_xPosition,
                                                   m_pxRouteMemory[m_iRoutePositionIndex])) {
                m_iRoutePositionIndex++;
                m_xCurrentDestination = pxNextWaypoint->m_xPosition;
            } else {
                Asura_Vector_3 xLinkDirection = pxNextWaypoint->m_xPosition - pxThisWaypoint->m_xPosition;
                xLinkDirection.Normalise();
                m_xCurrentDestination = pxThisWaypoint->m_xPosition + xLinkDirection * (pxThisWaypoint->m_fRadius - 0.5f);
                m_xCurrentDestination.y = pxThisWaypoint->m_xPosition.y;
            }
        } else {
            m_xCurrentDestination = pxNavHandler->GetWaypoint(m_pxRouteMemory[m_iRoutePositionIndex])->m_xPosition;
        }
        m_pxBrain->m_xCurrentDestination = m_xCurrentDestination;
        m_eState = EN_ROUTE;
        break;
    case EN_ROUTE: {
        const Asura_AI_NavVertex *pxWaypoint = pxNavHandler->GetWaypoint(m_pxRouteMemory[m_iRoutePositionIndex]);
        if (pxWaypoint && (pxWaypoint->m_usFlags & 0x80))
            bIgnoreHeight = true;
        if (Axon_Project_Route_Manager::AtTargetPosition(xOurPosition, m_xCurrentDestination, 1.0f, bIgnoreHeight)) {
            if (m_iRoutePositionIndex == m_iRouteLength - 1) {
                if (pxNavHandler->IsPositionInWaypoint(m_xFinalDestination, m_pxRouteMemory[m_iRouteLength - 1])) {
                    m_xCurrentDestination = m_xFinalDestination;
                    m_eState = MOVING_TO_DESTINATION;
                } else {
                    m_xCurrentDestination =
                        pxNavHandler->GetWaypoint(m_pxRouteMemory[m_iRouteLength - 1])->m_xPosition;
                    m_eState = IN_FINAL_WAYPOINT;
                }
                m_pxBrain->m_xCurrentDestination = m_xCurrentDestination;
            } else {
                m_iRoutePositionIndex++;
                m_xCurrentDestination = pxNavHandler->GetWaypoint(m_pxRouteMemory[m_iRoutePositionIndex])->m_xPosition;
                m_pxBrain->m_xCurrentDestination = m_xCurrentDestination;
            }
        }
        break;
    }
    case MOVING_TO_DESTINATION: {
        const Asura_AI_NavVertex *pxWaypoint = pxNavHandler->GetWaypoint(m_pxRouteMemory[m_iRoutePositionIndex]);
        if (pxWaypoint && (pxWaypoint->m_usFlags & 0x80))
            bIgnoreHeight = true;
        if (Axon_Project_Route_Manager::AtTargetPosition(xOurPosition, m_xCurrentDestination, 1.0f, bIgnoreHeight)) {
            m_eState = AT_DESTINATION;
            if (m_bStopAtEnd)
                m_pxBrain->StandStill();
            ResetRouteFollowingParameters(true);
            m_bIsFinished = true;
            return;
        }
        break;
    }
    case IN_FINAL_WAYPOINT: {
        const Asura_AI_NavVertex *pxWaypoint = pxNavHandler->GetWaypoint(m_pxRouteMemory[m_iRoutePositionIndex]);
        if (pxWaypoint && (pxWaypoint->m_usFlags & 0x80))
            bIgnoreHeight = true;
        if (Axon_Project_Route_Manager::AtTargetPosition(xOurPosition, m_xCurrentDestination, 1.0f, bIgnoreHeight)) {
            SetCurrentDestination(m_xFinalDestination);
            m_eState = MOVING_TO_DESTINATION;
        }
        break;
    }
    case AT_DESTINATION:
        return;
    default:
        m_pxBrain->StandStill();
        m_bIsInError = true;
        return;
    }

    m_fUnableToMoveTimer += fTimeslice;
    if (m_fUnableToMoveTimer > Axon_Project_Tactical_System::s_fUnableToMoveDuration) {
        m_fUnableToMoveTimer = 0.0f;
        float fTargetRange = (xOurPosition - m_xCurrentDestination).Magnitude();
        if (Asura_Maths::Abs(fTargetRange - m_fTargetRange4SecsAgo) < 1.0f &&
            xOurPosition.ApproximatelyEquals(m_xPosition4SecsAgo, 4.0f)) {
            m_pxBrain->StandStill();
            ResetRouteFollowingParameters(true);
            m_bIsInError = true;
            return;
        }
        m_xPosition4SecsAgo = xOurPosition;
        m_fTargetRange4SecsAgo = fTargetRange;
    }
    Asura_Vector_3 xToTarget2D = m_xCurrentDestination - xOurPosition;
    xToTarget2D.y = 0.0f;
    xToTarget2D.Normalise();
    if (m_bStrafe)
        m_pxBrain->SetStrafeControl(true, xToTarget2D);
    else
        m_pxBrain->m_pxTacticalSystem->RotateToDirection(xToTarget2D, fTimeslice, 1.0f);
    if (m_bFlee) {
        m_pxBrain->m_uCodeAnimFlags &= ~4;
        m_pxBrain->m_uCodeAnimFlags &= ~8;
        m_pxBrain->m_uCodeAnimFlags |= 0x1000;
    } else if (m_bWalkDontRun) {
        m_pxBrain->m_uCodeAnimFlags &= ~4;
        m_pxBrain->m_uCodeAnimFlags &= ~0x1000;
        m_pxBrain->m_uCodeAnimFlags |= 8;
    } else {
        m_pxBrain->m_uCodeAnimFlags &= ~8;
        m_pxBrain->m_uCodeAnimFlags &= ~0x1000;
        m_pxBrain->m_uCodeAnimFlags |= 4;
    }
}

Axon_Project_Behaviour_Shared_Dazed::Axon_Project_Behaviour_Shared_Dazed(Axon_Project_Brain *pxBrain)
    : Axon_Project_Behaviour(pxBrain, 1012)
{
}

Axon_Project_Behaviour_Shared_Dazed::~Axon_Project_Behaviour_Shared_Dazed()
{
}
