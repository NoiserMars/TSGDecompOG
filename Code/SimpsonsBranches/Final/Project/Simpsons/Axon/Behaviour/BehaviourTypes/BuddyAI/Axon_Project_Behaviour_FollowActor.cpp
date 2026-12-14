// AI buddy follow-actor. Too close -> get-away (type 1001, walking). Too far -> get-to the actor (type 1003),
// running until inside the walking buffer. A failed move isn't retried until the actor has moved away from where
// it failed.
#include "Asura_MemoryManagement_System.h"
#include "Axon_Project_Behaviour_FollowActor.h"
#include "Axon_Project_Behaviour_Shared.h"
#include "Axon_Project_Brain.h"
#include "Axon_Project_Tactical_System.h"
#include "Axon_Project_Messages.h"
#include "Asura_Network.h"
#include "Asura_PlatformSqrt.h"
#include "RVL_Mtx.h"
#include "Simp_Messages.h"
#include "Asura_Guid.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

static inline bool IsNearFailedPosition(const Asura_Vector_3 &xPosition, const Asura_Vector_3 &xFailedPosition,
                                        const float fRangeSq)
{
    return PSVECSquareDistance((const Vec *)&xPosition, (const Vec *)&xFailedPosition) < fRangeSq;
}

Axon_Project_Behaviour_FollowActor::Axon_Project_Behaviour_FollowActor(Axon_Project_Brain *pxBrain)
    : Axon_Project_Behaviour(pxBrain, 1007), m_eState(UNSET), m_fStateTimer(0.0f), m_uActorToFollowGuid(ASURA_GUID_UNREGISTERED),
      m_fMaxDistanceSq(144.0f), m_fGoodDistanceSq(36.0f), m_fMinDistanceSq(9.0f), m_fWalkingBufferDistanceSq(25.0f),
      m_bMovementFailed(false), m_xFailedActorPosition(Asura_Maths::ZeroVector3)
{
}

Axon_Project_Behaviour_FollowActor::Axon_Project_Behaviour_FollowActor(Axon_Project_Brain *pxBrain, const unsigned int uType)
    : Axon_Project_Behaviour(pxBrain, uType), m_eState(UNSET), m_fStateTimer(0.0f), m_uActorToFollowGuid(ASURA_GUID_UNREGISTERED),
      m_fMaxDistanceSq(144.0f), m_fGoodDistanceSq(36.0f), m_fMinDistanceSq(9.0f), m_fWalkingBufferDistanceSq(25.0f),
      m_bMovementFailed(false), m_xFailedActorPosition(Asura_Maths::ZeroVector3)
{
}

Axon_Project_Behaviour_FollowActor::~Axon_Project_Behaviour_FollowActor()
{
}

// Takes the actor to follow from the create message.
bool Axon_Project_Behaviour_FollowActor::HandleMessage(const Asura_Message *pxMessage)
{
    switch (pxMessage->m_usMsgID) {
    case SIMP_MSGID_CREATE_BEHAVIOUR_WITHGUID: {
        const Axon_Msg_Create_Behaviour_WithGuid *pxData = (const Axon_Msg_Create_Behaviour_WithGuid *)pxMessage->m_pData;
        if (pxData)
            m_uActorToFollowGuid = pxData->m_uGuid;
        return true;
    }
    }
    return false;
}

bool Axon_Project_Behaviour_FollowActor::Activate()
{
    return m_uActorToFollowGuid != ASURA_GUID_UNREGISTERED;
}

void Axon_Project_Behaviour_FollowActor::Deactivate()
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

void Axon_Project_Behaviour_FollowActor::ResetState()
{
    SwitchToState(STANDING_STILL);
    m_bIsFinished = false;
    m_bIsInError = false;
}

void Axon_Project_Behaviour_FollowActor::Update(const float fTimeslice)
{
    if (m_bIsFinished || !m_pxBrain->m_bCanMove)
        return;

    Asura_Vector_3 xActorPosition;
    Asura_Vector_3 xToActor;
    float fRangeSq = 1e30f;

    Simp_ServerEntity_Actor *pxActor = Simp_ServerEntity_Actor::FindEntity(m_uActorToFollowGuid);
    if (pxActor) {
        xActorPosition = *pxActor->GetPosition();
        xToActor = xActorPosition - *m_pxBrain->m_pxMyServerActor->GetPosition();
        fRangeSq = xToActor.MagnitudeSquared();
    } else {
        m_bIsPaused = false;
        m_bIsFinished = true;
        m_bIsInError = true;
    }

    if (fRangeSq < m_fMinDistanceSq && m_eState != MOVING_AWAY) {
        if (m_pxBrain->m_bFollowMovementEnabled) {
            if (!m_bMovementFailed || !IsNearFailedPosition(xActorPosition, m_xFailedActorPosition, 2.0f)) {
                if (CreateMovementBehaviour(1001, xActorPosition)) {
                    SwitchToState(MOVING_AWAY);
                    Axon_Project_Behaviour_Shared_GetAwayFromPosition *pxGetAwayChild =
                        (Axon_Project_Behaviour_Shared_GetAwayFromPosition *)GetChildWithType(this, 1001, false);
                    if (pxGetAwayChild)
                        pxGetAwayChild->m_bWalkDontRun = true;
                } else {
                    m_bMovementFailed = true;
                    m_xFailedActorPosition = xActorPosition;
                    SwitchToState(STANDING_STILL);
                }
            }
        }
    } else if (fRangeSq > m_fMaxDistanceSq && m_eState != MOVING_CLOSER) {
        if (m_pxBrain->m_bFollowMovementEnabled) {
            if (!m_bMovementFailed || !IsNearFailedPosition(xActorPosition, m_xFailedActorPosition, 4.0f)) {
                if (CreateMovementBehaviour(1003, xActorPosition)) {
                    SwitchToState(MOVING_CLOSER);
                } else {
                    m_bMovementFailed = true;
                    m_xFailedActorPosition = xActorPosition;
                    SwitchToState(STANDING_STILL);
                }
            }
        }
    }

    m_fStateTimer += fTimeslice;

    switch (m_eState) {
    case MOVING_AWAY:
        if (!m_pxBrain->m_bFollowMovementEnabled) {
            SwitchToState(STANDING_STILL);
        } else if (fRangeSq > 4.0f + m_fMinDistanceSq) {
            SwitchToState(STANDING_STILL);
        } else if (m_pxChild) {
            if (m_pxChild->m_bIsFinished) {
                SwitchToState(STANDING_STILL);
            } else if (m_pxChild->m_bIsInError) {
                m_bMovementFailed = true;
                m_xFailedActorPosition = xActorPosition;
                SwitchToState(STANDING_STILL);
            }
        } else {
            SwitchToState(STANDING_STILL);
        }
        break;
    case MOVING_CLOSER:
        if (!m_pxBrain->m_bFollowMovementEnabled) {
            SwitchToState(STANDING_STILL);
        } else if (fRangeSq < m_fGoodDistanceSq) {
            SwitchToState(STANDING_STILL);
        } else if (fRangeSq <= m_fGoodDistanceSq + m_fWalkingBufferDistanceSq) {
            Axon_Project_Behaviour_Shared_GetToPosition *pxGetToChild =
                (Axon_Project_Behaviour_Shared_GetToPosition *)GetChildWithType(this, 1003, false);
            if (pxGetToChild) {
                pxGetToChild->m_bWalkDontRun = true;
                if (pxGetToChild->m_bIsFinished) {
                    SwitchToState(STANDING_STILL);
                } else if (pxGetToChild->m_bIsInError) {
                    m_bMovementFailed = true;
                    m_xFailedActorPosition = xActorPosition;
                    SwitchToState(STANDING_STILL);
                }
            }
        } else {
            Axon_Project_Behaviour_Shared_GetToPosition *pxGetToChild =
                (Axon_Project_Behaviour_Shared_GetToPosition *)GetChildWithType(this, 1003, false);
            if (m_pxChild) {
                if (m_pxChild->m_bIsFinished) {
                    SwitchToState(STANDING_STILL);
                } else if (m_pxChild->m_bIsInError) {
                    m_bMovementFailed = true;
                    m_xFailedActorPosition = xActorPosition;
                    SwitchToState(STANDING_STILL);
                }
            } else {
                SwitchToState(STANDING_STILL);
            }
            pxGetToChild->m_bWalkDontRun = false;
        }
        break;
    case STANDING_STILL:
        m_pxBrain->StandStill();
        break;
    case UNSET:
        m_eState = STANDING_STILL;
        m_fStateTimer = 0.0f;
        break;
    case MOVING_OUT_OF_THE_WAY:
        break;
    default:
        DestroyChildWithType(1003);
        DestroyChildWithType(1001);
        m_eState = STANDING_STILL;
        m_fStateTimer = 0.0f;
        break;
    }
}

// Getting to the actor runs to the default reached-target range. Getting away walks out to the good distance.
bool Axon_Project_Behaviour_FollowActor::CreateMovementBehaviour(const int iBehaviourID, const Asura_Vector_3 &xActorPosition)
{
    Asura_Message *pxCreateMessage =
        Asura_Network::CreateMessage(SIMP_MSGID_CREATE_MOVEMENT_BEHAVIOUR, sizeof(Axon_Msg_Create_Movement_Behaviour), 0, 0);
    if (pxCreateMessage) {
        Axon_Msg_Create_Movement_Behaviour *pxData = (Axon_Msg_Create_Movement_Behaviour *)pxCreateMessage->m_pData;
        if (pxData) {
            pxData->m_uAllFlags = 0;
            if (iBehaviourID == 1003) {
                pxData->m_fRange = Axon_Project_Tactical_System::s_fDefaultReachedTargetRange;
                pxData->m_bWalkDontRun = false;
            } else {
                pxData->m_fRange = AsuraPlatformSqrt(m_fGoodDistanceSq);
                pxData->m_bWalkDontRun = true;
            }
            pxData->m_xPosition = xActorPosition;
            pxData->m_uTargetGuid = m_uActorToFollowGuid;
            pxData->m_bFollowActorRange = true;
            pxData->m_fFollowActorRequiredRangeSq = m_fGoodDistanceSq;

            Axon_Behaviour *pxBehaviour = m_pxBrain->CreateBehaviour(iBehaviourID, pxCreateMessage);
            Asura_Network::DestroyMessage(pxCreateMessage);
            if (!pxBehaviour)
                return false;
            if (pxBehaviour->DoActivate()) {
                LinkChild(pxBehaviour);
                return true;
            }
            m_pxBrain->DestroyBehaviour(pxBehaviour);
        }
    }
    return false;
}

// Leaving a moving state destroys its movement child. Entering one clears the failed-movement flag.
void Axon_Project_Behaviour_FollowActor::SwitchToState(const unsigned int uState)
{
    switch (m_eState) {
    case MOVING_CLOSER:
        DestroyChildWithType(1003);
        break;
    case MOVING_OUT_OF_THE_WAY:
    case MOVING_AWAY:
        DestroyChildWithType(1001);
        break;
    }
    switch (uState) {
    case STANDING_STILL:
        m_pxBrain->StandStill();
        break;
    case MOVING_AWAY:
    case MOVING_CLOSER:
        m_bMovementFailed = false;
        break;
    }
    m_eState = (State)uState;
    m_fStateTimer = 0.0f;
}
