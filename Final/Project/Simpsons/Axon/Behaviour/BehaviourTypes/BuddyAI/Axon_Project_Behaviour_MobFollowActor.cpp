// Mob follow. Normal follower logic but with random distance bands; steps out of the way of any player within two
// units. After standing still for a while away from the mob centre, walks to a random distance from it (gives up
// after 3s, when the walk ends or fails, or once close enough).
// Dialogue plays once when Marge comes in range, re-armed once she's outside the untrigger range.
#include "Asura_MemoryManagement_System.h"
#include "Axon_Project_Behaviour_MobFollowActor.h"
#include "Axon_Project_Brain.h"
#include "Axon_Project_Tactical_System.h"
#include "Axon_Project_Knowledge_System.h"
#include "Axon_Project_Sense_Touch.h"
#include "Axon_Knowledge.h"
#include "Axon_Project_Messages.h"
#include "Axon_Project_Route_Manager.h"
#include "Asura_Network.h"
#include "Asura_Random.h"
#include "Asura_Maths.h"
#include "Simp_ServerEntity_Homer.h"
#include "Simp_ServerEntity_Marge.h"
#include "Simp_ServerEntity_Bart.h"
#include "Simp_ServerEntity_Lisa.h"
#include "Simp_Messages.h"
#include "Asura_Guid.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

float Axon_Project_Behaviour_MobFollowActor::s_fDialogueMobFollowTriggerRange = 8.0f;
float Axon_Project_Behaviour_MobFollowActor::s_fDialogueMobFollowUntriggerRange = 9.0f;

Axon_Project_Behaviour_MobFollowActor::Axon_Project_Behaviour_MobFollowActor(Axon_Project_Brain *pxBrain)
    : Axon_Project_Behaviour_FollowActor(pxBrain, 1022), m_eMobState(UNSET), m_fIdealDistanceFromMobCentre(0.0f),
      m_fWalkingToMobCentreTimer(0.0f), m_pxWalkToMobCentreBehaviour(0), m_bDialogueTriggered(false),
      m_bWalkToMobCentreFailed(false), m_xFailedMobCentre(Asura_Maths::ZeroVector3)
{
    m_fMaxDistanceSq = Asura_Random::GetFloat(81.0f, 144.0f);
    m_fMinDistanceSq = Asura_Random::GetFloat(4.0f, 16.0f);
    m_fGoodDistanceSq = Asura_Random::GetFloat(20.0f, 72.0f);
}

Axon_Project_Behaviour_MobFollowActor::~Axon_Project_Behaviour_MobFollowActor()
{
}

inline void Axon_Project_Behaviour_MobFollowActor::StopWalkingToMobCentre()
{
    m_eMobState = UNSET;
    UnlinkChild(m_pxWalkToMobCentreBehaviour);
    m_pxWalkToMobCentreBehaviour->DoDeactivate();
    m_pxBrain->DestroyBehaviour(m_pxWalkToMobCentreBehaviour);
}

void Axon_Project_Behaviour_MobFollowActor::ResetState()
{
    if (m_eMobState == WALKING_TO_MOB_CENTRE)
        StopWalkingToMobCentre();
    Axon_Project_Behaviour_FollowActor::ResetState();
}

// Finds the nearest player (the first active one of each character) and steps out of its way while it's within
// two units. When standing still away from the mob centre, keeps turning towards the actor being followed.
void Axon_Project_Behaviour_MobFollowActor::PerFrameUpdate(float fTimeslice)
{
    float fClosestSq = 1e30f;
    Asura_Vector_3 xClosestPosition;
    {
        Asura_Hashed_List_ConstIt<Simp_ServerEntity_Homer> xIt(&Simp_ServerEntity_Homer::s_xList);
        while (!xIt.Done()) {
            const Simp_ServerEntity_Homer *pxPlayer = xIt.GetCurrent();
            if (pxPlayer && pxPlayer->IsActive()) {
                float fDistSq = (*m_pxBrain->m_pxMyServerActor->GetPosition() - *pxPlayer->GetPosition()).MagnitudeSquared();
                if (fDistSq < fClosestSq) {
                    xClosestPosition = *pxPlayer->GetPosition();
                    fClosestSq = fDistSq;
                }
                break;
            }
            xIt.Next();
        }
    }
    {
        Asura_Hashed_List_ConstIt<Simp_ServerEntity_Marge> xIt(&Simp_ServerEntity_Marge::s_xList);
        while (!xIt.Done()) {
            const Simp_ServerEntity_Marge *pxPlayer = xIt.GetCurrent();
            if (pxPlayer && pxPlayer->IsActive()) {
                float fDistSq = (*m_pxBrain->m_pxMyServerActor->GetPosition() - *pxPlayer->GetPosition()).MagnitudeSquared();
                if (fDistSq < fClosestSq) {
                    xClosestPosition = *pxPlayer->GetPosition();
                    fClosestSq = fDistSq;
                }
                break;
            }
            xIt.Next();
        }
    }
    {
        Asura_Hashed_List_ConstIt<Simp_ServerEntity_Bart> xIt(&Simp_ServerEntity_Bart::s_xList);
        while (!xIt.Done()) {
            const Simp_ServerEntity_Bart *pxPlayer = xIt.GetCurrent();
            if (pxPlayer && pxPlayer->IsActive()) {
                float fDistSq = (*m_pxBrain->m_pxMyServerActor->GetPosition() - *pxPlayer->GetPosition()).MagnitudeSquared();
                if (fDistSq < fClosestSq) {
                    xClosestPosition = *pxPlayer->GetPosition();
                    fClosestSq = fDistSq;
                }
                break;
            }
            xIt.Next();
        }
    }
    {
        Asura_Hashed_List_ConstIt<Simp_ServerEntity_Lisa> xIt(&Simp_ServerEntity_Lisa::s_xList);
        while (!xIt.Done()) {
            const Simp_ServerEntity_Lisa *pxPlayer = xIt.GetCurrent();
            if (pxPlayer && pxPlayer->IsActive()) {
                float fDistSq = (*m_pxBrain->m_pxMyServerActor->GetPosition() - *pxPlayer->GetPosition()).MagnitudeSquared();
                if (fDistSq < fClosestSq) {
                    xClosestPosition = *pxPlayer->GetPosition();
                    fClosestSq = fDistSq;
                }
                break;
            }
            xIt.Next();
        }
    }

    if (fClosestSq < 4.0f && m_eState != MOVING_OUT_OF_THE_WAY) {
        if (CreateMovementBehaviour(1001, xClosestPosition))
            SwitchToState(MOVING_OUT_OF_THE_WAY);
    }
    if (fClosestSq >= 4.0f && m_eState == MOVING_OUT_OF_THE_WAY)
        SwitchToState(Axon_Project_Behaviour_FollowActor::UNSET);

    if (m_eState == STANDING_STILL && m_eMobState != WALKING_TO_MOB_CENTRE) {
        Asura_Vector_3 xMyPosition = *m_pxBrain->m_pxMyServerActor->GetPosition();
        Asura_Vector_3 xMobPosition = Axon_Project_Route_Manager::s_xMobCentre;
        Asura_Vector_3 xToCentre = xMobPosition - xMyPosition;
        if (xToCentre.MagnitudeSquared() <= 30.0f || m_fStateTimer <= 2.0f) {
            if (m_fStateTimer <= 0.5f)
                m_pxBrain->m_pxTacticalSystem->m_bUseCharAvoid = false;
            Simp_ServerEntity_Actor *pxActor = Simp_ServerEntity_Actor::FindEntity(m_uActorToFollowGuid);
            if (pxActor) {
                Asura_Vector_3 xActorPosition = *pxActor->GetPosition();
                Asura_Vector_3 xToActor = xActorPosition - *m_pxBrain->m_pxMyServerActor->GetPosition();
                m_pxBrain->m_pxTacticalSystem->RotateToDirection(xToActor, fTimeslice, 1.0f);
            }
        }
    }
}

void Axon_Project_Behaviour_MobFollowActor::Update(float fTimeslice)
{
    if (!m_pxBrain->m_bCanMove)
        return;
    m_pxBrain->m_pxTacticalSystem->m_bUseCharAvoid = true;
    Asura_Vector_3 xActorPosition = Asura_Maths::ZeroVector3;

    Axon_Knowledge *pxThreat = m_pxBrain->m_pxKnowledgeSystem->m_pxProjectTouch->GetClosestThreatKnowledge();
    if (pxThreat ? m_pxBrain->HandleMobOrder(pxThreat->GetGuid()) : false)
        return;

    if (m_eMobState == WALKING_TO_MOB_CENTRE) {
        Simp_ServerEntity_Actor *pxActor = Simp_ServerEntity_Actor::FindEntity(m_uActorToFollowGuid);
        if (pxActor) {
            xActorPosition = *pxActor->GetPosition();
            Asura_Vector_3 xToActor = xActorPosition - *m_pxBrain->m_pxMyServerActor->GetPosition();
            float fRangeSq = xToActor.MagnitudeSquared();
            if (fRangeSq > m_fMaxDistanceSq)
                Axon_Project_Behaviour_FollowActor::Update(fTimeslice);
        }
    } else {
        Axon_Project_Behaviour_FollowActor::Update(fTimeslice);
    }

    if (m_eState == STANDING_STILL && m_eMobState != WALKING_TO_MOB_CENTRE) {
        Asura_Vector_3 xMyPosition = *m_pxBrain->m_pxMyServerActor->GetPosition();
        Asura_Vector_3 xMobPosition = Axon_Project_Route_Manager::s_xMobCentre;
        Asura_Vector_3 xToCentre = xMobPosition - xMyPosition;
        float fDistToCentre = xToCentre.MagnitudeSquared();
        if (fDistToCentre > 30.0f && m_fStateTimer > 2.0f &&
            !(m_bWalkToMobCentreFailed && xMobPosition.ApproximatelyEquals(m_xFailedMobCentre, 5.0f))) {
            m_bMovementFailed = false;
            m_xMobCentreWeAreHeadingTo = xMobPosition;
            m_fIdealDistanceFromMobCentre = Asura_Random::GetFloat(1.0f, 30.0f);
            if (m_pxBrain->m_bFollowMovementEnabled && WalkToMobCentre()) {
                m_eMobState = WALKING_TO_MOB_CENTRE;
                m_fWalkingToMobCentreTimer = 0.0f;
                m_pxBrain->m_uCodeAnimFlags &= ~0x10;
            } else {
                m_bWalkToMobCentreFailed = true;
                m_xFailedMobCentre = xMobPosition;
            }
        }
    } else if (m_eState != STANDING_STILL && m_eMobState == WALKING_TO_MOB_CENTRE) {
        StopWalkingToMobCentre();
    } else if (m_eMobState == WALKING_TO_MOB_CENTRE) {
        if (!m_pxBrain->m_bFollowMovementEnabled) {
            StopWalkingToMobCentre();
            return;
        }
        Asura_Vector_3 xMyPosition = *m_pxBrain->m_pxMyServerActor->GetPosition();
        Asura_Vector_3 xToCentre = m_xMobCentreWeAreHeadingTo - xMyPosition;
        float fDistToCentre = xToCentre.MagnitudeSquared();
        m_fWalkingToMobCentreTimer += fTimeslice;
        if (fDistToCentre <= m_fIdealDistanceFromMobCentre || m_pxChild->m_bIsFinished || m_pxChild->m_bIsInError ||
            m_fWalkingToMobCentreTimer >= 3.0f) {
            StopWalkingToMobCentre();
            m_pxBrain->m_pxTacticalSystem->m_bUseCharAvoid = false;
        } else {
            m_pxBrain->m_uCodeAnimFlags &= ~0x10;
        }
    }

    const Simp_ServerEntity_Marge *pxMarge;
    Simp_ServerEntity_Actor *pxMyActor;
    if (m_bDialogueTriggered) {
        pxMyActor = m_pxBrain->m_pxMyServerActor;
        if (!pxMyActor)
            return;
        pxMarge = 0;
        {
            Asura_Hashed_List_ConstIt<Simp_ServerEntity_Marge> xIt(&Simp_ServerEntity_Marge::s_xList);
            while (!xIt.Done()) {
                pxMarge = xIt.GetCurrent();
                if (pxMarge && pxMarge->IsActive())
                    break;
                pxMarge = 0;
                xIt.Next();
            }
        }
        if (pxMarge) {
            if ((*pxMyActor->GetPosition() - *pxMarge->GetPosition()).MagnitudeSquared() >
                s_fDialogueMobFollowUntriggerRange * s_fDialogueMobFollowUntriggerRange)
                m_bDialogueTriggered = false;
        }
    } else {
        pxMyActor = m_pxBrain->m_pxMyServerActor;
        if (!pxMyActor)
            return;
        pxMarge = 0;
        {
            Asura_Hashed_List_ConstIt<Simp_ServerEntity_Marge> xIt(&Simp_ServerEntity_Marge::s_xList);
            while (!xIt.Done()) {
                pxMarge = xIt.GetCurrent();
                if (pxMarge && pxMarge->IsActive())
                    break;
                pxMarge = 0;
                xIt.Next();
            }
        }
        if (pxMarge) {
            if ((*pxMyActor->GetPosition() - *pxMarge->GetPosition()).MagnitudeSquared() <
                s_fDialogueMobFollowTriggerRange * s_fDialogueMobFollowTriggerRange) {
                pxMyActor->PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_MOBMEMBER_FOLLOW);
                m_bDialogueTriggered = true;
            }
        }
    }
}

// Starts a walk-to-position child towards the mob centre we're heading to.
bool Axon_Project_Behaviour_MobFollowActor::WalkToMobCentre()
{
    Asura_Message *pxCreateMessage = Asura_Network::CreateMessage(SIMP_MSGID_CREATE_MOVEMENT_BEHAVIOUR, sizeof(Axon_Msg_Create_Movement_Behaviour), 0, 0);
    if (pxCreateMessage) {
        Axon_Msg_Create_Movement_Behaviour *pxData = (Axon_Msg_Create_Movement_Behaviour *)pxCreateMessage->m_pData;
        if (pxData) {
            pxData->m_uAllFlags = 0;
            pxData->m_fRange = 0.01f;
            pxData->m_xPosition = m_xMobCentreWeAreHeadingTo;
            pxData->m_uTargetGuid = ASURA_GUID_UNREGISTERED;
            pxData->m_bStopAtEnd = true;
            pxData->m_bWalkDontRun = true;
            Axon_Behaviour *pxBehaviour = m_pxBrain->CreateBehaviour(1003, pxCreateMessage);
            Asura_Network::DestroyMessage(pxCreateMessage);
            if (!pxBehaviour)
                return false;
            if (pxBehaviour->DoActivate()) {
                LinkChild(pxBehaviour);
                m_pxWalkToMobCentreBehaviour = pxBehaviour;
                return true;
            }
            m_pxBrain->DestroyBehaviour(pxBehaviour);
        }
    }
    return false;
}
