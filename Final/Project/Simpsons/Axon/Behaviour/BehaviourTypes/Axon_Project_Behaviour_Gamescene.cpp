// Gamescene behaviour. Drives the brain's actor for the engine gamescene behaviour; threats come from the brain's
// knowledge; a ranged NPC can fire from its node; adds the game's exit conditions.
#include "Axon_Project_Behaviour_Gamescene.h"
#include "Asura_MemoryManagement_System.h"
#include "Asura_Message.h"
#include "Asura_Network.h"
#include "Asura_Maths.h"
#include "Asura_Timers.h"
#include "Asura_Animation.h"
#include "Asura_Bounding_Box.h"
#include "Asura_Collision_Object.h"
#include "Asura_ServerEntity_Node.h"
#include "Asura_ServerNode_GamesceneSpline.h"
#include "Asura_Gamescene_Node_Base.h"
#include "Axon_System.h"
#include "Axon_Sound_Registry.h"
#include "Axon_Knowledge.h"
#include "Axon_Project_Knowledge_System.h"
#include "Axon_Project_Sense_Vision.h"
#include "Axon_Project_Sense_Hearing.h"
#include "Axon_Project_Tactical_System.h"
#include "Axon_Project_Messages.h"
#include "Simp_ServerEntity_Actor.h"
#include "Simp_ServerActor_NPC.h"
#include "Simp_ServerEntity_Player.h"
#include "Simp_ServerEntity_PhysicalObject.h"
#include "Simp_ClientEntity_Actor.h"
#include "Simp_Movement_System.h"
#include "Simp_Moves.h"
#include "Simp_Entity_Classification.h"
#include "Simp_Messages.h"
#include "Asura_Guid.h"
#include "Simp_GUIDs.h"

static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Axon_Project_Behaviour_Gamescene::Axon_Project_Behaviour_Gamescene(Axon_Project_Brain *pxProjectBrain)
    : Axon_Behaviour_Gamescene(pxProjectBrain), m_pxProjectBrain(pxProjectBrain), m_uThreatGuid(ASURA_GUID_UNREGISTERED),
      m_uLookAtGuid(ASURA_GUID_UNREGISTERED), m_fThreatFacingTimer(0.0f), m_bPathBlocked(false), m_bTurningToNode(false)
{
}

Axon_Project_Behaviour_Gamescene::~Axon_Project_Behaviour_Gamescene()
{
}

bool Axon_Project_Behaviour_Gamescene::Activate()
{
    if (Axon_Behaviour_Gamescene::Activate()) {
        m_pxProjectBrain->SetStrafeControl(false, Asura_Maths::ZeroVector3);
        return true;
    }
    return false;
}

void Axon_Project_Behaviour_Gamescene::Deactivate()
{
    Axon_Behaviour_Gamescene::Deactivate();
    SetThreatGuid(999);
}

// A Selmatty actor coming back from a pause asks for its code animation.
void Axon_Project_Behaviour_Gamescene::Unpause()
{
    Axon_Behaviour_Gamescene::Unpause();
    Simp_ServerEntity_Actor *pxActor = m_pxProjectBrain->m_pxMyServerActor;
    if (pxActor && pxActor->GetClassification() == SIMP_ENTITYCLASS_SELMATTY)
        m_pxProjectBrain->m_uCodeAnimFlags |= 0x100;
}

bool Axon_Project_Behaviour_Gamescene::HandleMessage(const Asura_Message *pxMessage)
{
    switch (pxMessage->m_usMsgID) {
    case SIMP_MSGID_SET_LOOK_AT: {
        const unsigned int *puLookAtGuid = (const unsigned int *)pxMessage->m_pData;
        if (puLookAtGuid)
            m_uLookAtGuid = *puLookAtGuid;
        return true;
    }
    }
    return Axon_Behaviour_Gamescene::HandleMessage(pxMessage);
}

// Ranged NPC that can fire from a gamescene: turns to a threat in range, and once it's faced it long enough, sets
// it as the brain's target and asks to fire.
void Axon_Project_Behaviour_Gamescene::Update(const float fTimeslice)
{
    Simp_ServerEntity_Actor *pxMyActor = m_pxProjectBrain->m_pxMyServerActor;
    if (pxMyActor->IsDead()) {
        m_bIsFinished = true;
        return;
    }
    if (pxMyActor->IsFlinching()) {
        Simp_ClientEntity_Actor *pxClientActor = m_pxProjectBrain->m_pxMyClientActor;
        Simp_Movement_System *pxMovementSystem = pxClientActor ? pxClientActor->m_pxMovementSystem : 0;
        Simp_Move *pxMove = pxMovementSystem ? pxMovementSystem->m_pxCurrentMove : 0;
        if (pxMove && pxMove->m_uHash != 0xc6b8b83e)    // "Simp_Move_LightFlinch"
            return;
    }
    if (m_bIsFinished)
        return;
    if (!m_pxProjectBrain->m_bCanGamesceneFire)
        return;
    if (!m_pxProjectBrain->m_bHasRangedAttack)
        return;
    if (!HasSpottedEnemy())
        return;

    Simp_ServerActor_NPC *pxNPC = (Simp_ServerActor_NPC *)m_pxProjectBrain->m_pxMyServerActor;
    pxNPC->m_bMobRangedAttackRequested = true;
    if (pxNPC && !pxNPC->IsUsingRangedWeapon())
        return;

    Simp_ServerEntity_Actor *pxThreat = Simp_ServerEntity_Actor::FindEntity(m_uThreatGuid);
    if (!pxThreat || pxThreat->IsDead() || !pxThreat->IsActive() || pxThreat->m_bIsDazed) {
        SetThreatGuid(999);
        return;
    }

    float fMaxDistanceSq = pxNPC->GetWeaponData(3)->m_fMaxDistance * pxNPC->GetWeaponData(3)->m_fMaxDistance;
    float fMinDistanceSq = pxNPC->GetWeaponData(3)->m_fMinDistance * pxNPC->GetWeaponData(3)->m_fMinDistance;
    float fDistSq = (*pxThreat->GetPosition() - *m_pxProjectBrain->m_pxMyServerActor->GetPosition()).MagnitudeSquared();
    if (fDistSq > fMinDistanceSq && fDistSq < fMaxDistanceSq) {
        Asura_Vector_3 xToThreat = *pxThreat->GetPosition() - *pxNPC->GetPosition();
        xToThreat.y = 0.0f;
        xToThreat.Normalise();
        m_pxProjectBrain->m_pxTacticalSystem->RotateToDirection(xToThreat, fTimeslice, 1.0f);
        Asura_Matrix_3x3 xOurOri = *pxNPC->GetOrientation();
        Asura_Vector_3 xUsFwd(xOurOri.e13, 0.0f, xOurOri.e33);
        if (!(xUsFwd * xToThreat >= 0.9f))
            return;

        float fFiringRate = pxNPC->GetWeaponData(3)->m_fFireDelay;
        m_fThreatFacingTimer += fTimeslice;
        if (m_fThreatFacingTimer > fFiringRate) {
            m_pxProjectBrain->m_uCurrentTargetGuid = m_uThreatGuid;
            m_pxProjectBrain->m_uCodeAnimFlags |= 0x20;
            m_fThreatFacingTimer = 0.0f;
        }
    }
}

// Finishes when the actor dies. Turning to its node: must face the node before moving on. Otherwise the brain
// stands still or walks/runs along the current link.
void Axon_Project_Behaviour_Gamescene::PerFrameUpdate(const float fTimeslice)
{
    Simp_ServerEntity_Actor *pxActor = m_pxProjectBrain->m_pxMyServerActor;
    if (!m_pxProjectBrain->m_bCanMove)
        return;
    if (pxActor->IsDead()) {
        if (!m_bIsFinished) {
            m_bIsFinished = true;
            InformActorOfSequenceEnd();
        }
        return;
    }
    if (pxActor->IsFlinching()) {
        Simp_ClientEntity_Actor *pxClientActor = m_pxProjectBrain->m_pxMyClientActor;
        Simp_Movement_System *pxMovementSystem = pxClientActor ? pxClientActor->m_pxMovementSystem : 0;
        Simp_Move *pxMove = pxMovementSystem ? pxMovementSystem->m_pxCurrentMove : 0;
        if (pxMove && pxMove->m_uHash != 0xc6b8b83e)    // "Simp_Move_LightFlinch"
            return;
    }

    Axon_Behaviour_Gamescene::PerFrameUpdate(fTimeslice);

    if (m_bTurningToNode) {
        if (m_eGamesceneState != AXON_GAMESCENE_STATE_AT_NODE) {
            m_bTurningToNode = false;
            SetOwnerPhysicsForGamescene();
            m_pxProjectBrain->m_uCodeAnimFlags &= ~8;
            return;
        }
        m_pxProjectBrain->m_uCodeAnimFlags |= 8;
        if (m_pxCurrentNavWidget) {
            Asura_Vector_3 xToNode = m_pxCurrentNavWidget->m_xPosition -
                                     *m_pxProjectBrain->m_pxMyServerActor->GetPosition();
            xToNode.y = 0.0f;
            m_pxProjectBrain->m_pxTacticalSystem->RotateToDirection(xToNode, fTimeslice, 1.0f);
            if (xToNode.MagnitudeSquared() <= 0.02f) {
                m_bTurningToNode = false;
                SetOwnerPhysicsForGamescene();
                m_pxProjectBrain->m_uCodeAnimFlags &= ~8;
            }
            return;
        }
        m_bTurningToNode = false;
        SetOwnerPhysicsForGamescene();
        m_pxProjectBrain->m_uCodeAnimFlags &= ~8;
        return;
    }

    if (IsStopped() || m_bPathBlocked || !m_pxProjectBrain->m_bCanMove) {
        m_pxProjectBrain->StandStill();
        return;
    }
    if (m_eAnimSequenceState == AXON_ANIM_SEQUENCE_STATE_NONE && m_eGamesceneState == AXON_GAMESCENE_STATE_ON_LINK &&
        m_pxCurrentNavWidget) {
        Asura_ServerNode_GamesceneSpline *pxLink = (Asura_ServerNode_GamesceneSpline *)m_pxCurrentNavWidget;
        if (!pxLink->ShouldTakeSpeedFromAnimation()) {
            if (pxLink->GetSpeedFromTime(m_fTimeOnLink) <= 4.0f)
                m_pxProjectBrain->m_uCodeAnimFlags |= 8;
            else
                m_pxProjectBrain->m_uCodeAnimFlags |= 4;
        }
    }
}

// Asks the brain for a walk-to-position behaviour towards the node.
Axon_Behaviour *Axon_Project_Behaviour_Gamescene::CreateGetToBehaviour(
    const Axon_Behaviour_Gamescene::GetToBehaviourParams &xParams)
{
    if (!xParams.m_pxNode)
        return 0;
    Axon_Behaviour *pxBehaviour = 0;
    Asura_Message *pxCreateMessage = Asura_Network::CreateMessage(SIMP_MSGID_CREATE_MOVEMENT_BEHAVIOUR, sizeof(Axon_Msg_Create_Movement_Behaviour), 0, 0);
    if (pxCreateMessage) {
        Axon_Msg_Create_Movement_Behaviour *pxData = (Axon_Msg_Create_Movement_Behaviour *)pxCreateMessage->m_pData;
        if (pxData) {
            pxData->m_uAllFlags = 0;
            pxData->m_fRange = 0.5f;
            pxData->m_xPosition = ((Asura_ServerEntity_Node *)xParams.m_pxNode)->m_xPosition;
            pxData->m_uTargetGuid = ASURA_GUID_UNREGISTERED;
            pxData->m_bStopAtEnd = true;
            pxBehaviour = m_pxBrain->CreateBehaviour(1003, pxCreateMessage);
            Asura_Network::DestroyMessage(pxCreateMessage);
        }
    }
    return pxBehaviour;
}

void Axon_Project_Behaviour_Gamescene::DestroyGetToBehaviour(Axon_Behaviour *pxBehaviour)
{
    m_pxBrain->DestroyBehaviour(pxBehaviour);
}

void Axon_Project_Behaviour_Gamescene::GetOwnerPosition(Asura_Vector_3 &xPosition) const
{
    xPosition = *m_pxProjectBrain->m_pxMyServerActor->GetPosition();
}

// Refuses while turning to the node or when the position is blocked by another actor. At a node the actor first
// turns to face it.
bool Axon_Project_Behaviour_Gamescene::SetOwnerPosition(const Asura_Vector_3 &xPosition, bool bTestDynamics)
{
    if (m_bTurningToNode)
        return false;
    if (bTestDynamics && !TestDynamicsPosition(xPosition)) {
        if (!m_bPathBlocked)
            m_bPathBlocked = true;
        return false;
    }
    if (m_bPathBlocked)
        m_bPathBlocked = false;
    if (m_eGamesceneState == AXON_GAMESCENE_STATE_AT_NODE && m_pxCurrentNavWidget &&
        m_pxProjectBrain->m_pxMyServerActor->GetClassification() != SIMP_ENTITYCLASS_SELMATTY) {
        Asura_Vector_3 xToNode = m_pxCurrentNavWidget->m_xPosition - *m_pxProjectBrain->m_pxMyServerActor->GetPosition();
        xToNode.y = 0.0f;
        if (xToNode.MagnitudeSquared() > 0.02f) {
            m_bTurningToNode = true;
            ResetOwnerPhysicsAfterGamescene();
            return false;
        }
    } else {
        m_pxProjectBrain->SetPosition(xPosition);
    }
    return true;
}

void Axon_Project_Behaviour_Gamescene::GetOwnerOrientation(Asura_Matrix_3x3 &xOrientation) const
{
    xOrientation = *m_pxProjectBrain->m_pxMyServerActor->GetOrientation();
}

// At a node with an entity to look at, the actor turns to face it. Otherwise it turns towards the orientation
// (at a node) or takes it.
void Axon_Project_Behaviour_Gamescene::SetOwnerOrientation(const Asura_Matrix_3x3 &xOrientation, const unsigned int uFlags)
{
    if (m_bTurningToNode)
        return;
    if (m_eOrientationMode != AXON_ORIENTATION_MODE_USE_ANIM_TEMPLATE && m_pxProjectBrain->m_bCanGamesceneFire &&
        m_pxProjectBrain->m_uCurrentTargetGuid != ASURA_GUID_UNREGISTERED)
        return;
    if (m_uLookAtGuid != ASURA_GUID_UNREGISTERED && m_eGamesceneState == AXON_GAMESCENE_STATE_AT_NODE) {
        Simp_ServerEntity_PhysicalObject *pxObject = 0;
        const Simp_ServerEntity_Actor *pxActor = 0;
        switch (m_uLookAtGuid) {
        case SIMP_GUID_HOMER_PLAYER:
        case SIMP_GUID_BART_PLAYER:
        case SIMP_GUID_LISA_PLAYER:
        case SIMP_GUID_MARGE_PLAYER:
            pxActor = Simp_ServerEntity_Player::FindPlayerForMetaGUID(m_uLookAtGuid);
            break;
        case SIMP_GUID_ALL_BUDDIES: {
            Asura_Hashed_List_ConstIt<Simp_ServerActor_NPC> xIt(&Simp_ServerActor_NPC::s_xBuddies);
            while (!xIt.Done()) {
                const Simp_ServerActor_NPC *pxBuddy = xIt.GetCurrent();
                if (pxBuddy->IsActive())
                    pxActor = pxBuddy;
                xIt.Next();
            }
            break;
        }
        case SIMP_GUID_HOMER:
        case SIMP_GUID_BART:
        case SIMP_GUID_LISA:
        case SIMP_GUID_MARGE:
            pxActor = Simp_ServerEntity_Player::FindPlayerForMetaGUID(m_uLookAtGuid);
            if (!pxActor || !pxActor->IsActive())
                pxActor = Simp_ServerActor_NPC::FindBuddyForMetaGUID(m_uLookAtGuid);
            break;
        default:
            pxObject = Simp_ServerEntity_PhysicalObject::FindEntity(m_uLookAtGuid);
            break;
        }
        if (pxObject) {
            Asura_Vector_3 xToObject = *pxObject->GetPosition() - *m_pxProjectBrain->m_pxMyServerActor->GetPosition();
            xToObject.y = 0.0f;
            xToObject.Normalise();
            m_pxProjectBrain->m_pxTacticalSystem->RotateToDirection(xToObject, Asura_Timers::GetGameTimeSlice(), 1.0f);
            return;
        }
        if (pxActor) {
            Asura_Vector_3 xToActor = *pxActor->GetPosition() - *m_pxProjectBrain->m_pxMyServerActor->GetPosition();
            xToActor.y = 0.0f;
            xToActor.Normalise();
            m_pxProjectBrain->m_pxTacticalSystem->RotateToDirection(xToActor, Asura_Timers::GetGameTimeSlice(), 1.0f);
            return;
        }
        m_uLookAtGuid = ASURA_GUID_UNREGISTERED;
    }
    if (m_eGamesceneState == AXON_GAMESCENE_STATE_AT_NODE)
        m_pxProjectBrain->m_pxTacticalSystem->RotateToOrientation(xOrientation, Asura_Timers::GetGameTimeSlice(), 1.0f);
    else
        m_pxProjectBrain->SetOrientation(xOrientation);
}

void Axon_Project_Behaviour_Gamescene::GetOwnerAnimationVelocity(Asura_Vector_3 &xVelocity) const
{
    xVelocity = Asura_Maths::ZeroVector3;
    Simp_ClientEntity_Actor *pxClientActor = m_pxProjectBrain->m_pxMyClientActor;
    if (pxClientActor)
        pxClientActor->m_xShapeInstance.m_pxAnimation->GetVelocity(xVelocity);
}

// A threat the brain already sees or hears, else the closest one it sees, else the closest one it hears.
bool Axon_Project_Behaviour_Gamescene::HasSpottedEnemy() const
{
    Axon_Project_Knowledge_System *pxKnowledge = m_pxProjectBrain->m_pxKnowledgeSystem;
    if (pxKnowledge) {
        Axon_Project_Sense_Vision *pxVision = pxKnowledge->m_pxProjectVision;
        Axon_Project_Sense_Hearing *pxHearing = pxKnowledge->m_pxProjectHearing;
        if (pxVision && pxHearing) {
            if (pxVision->GetThreatKnowledgeOnGuid(m_uThreatGuid) || pxHearing->GetThreatKnowledgeOnGuid(m_uThreatGuid))
                return true;
            Axon_Knowledge *pxThreat = pxVision->GetClosestThreatKnowledge(999);
            if (pxThreat) {
                SetThreatGuid(pxThreat->GetGuid());
                return true;
            }
            pxThreat = pxHearing->GetClosestThreatKnowledge(999);
            if (pxThreat) {
                SetThreatGuid(pxThreat->GetGuid());
                return true;
            }
        }
    }
    SetThreatGuid(999);
    return false;
}

void Axon_Project_Behaviour_Gamescene::SetCrouched(bool bCrouched)
{
}

void Axon_Project_Behaviour_Gamescene::SetCoverAnimState(Axon_Behaviour_Gamescene::AXON_COVER_ANIMATION eAnimation)
{
}

void Axon_Project_Behaviour_Gamescene::SetOwnerPhysicsForGamescene()
{
    Axon_Behaviour_Gamescene::SetOwnerPhysicsForGamescene();
    m_pxProjectBrain->m_pxTacticalSystem->m_bUseCharAvoid = false;
}

void Axon_Project_Behaviour_Gamescene::ResetOwnerPhysicsAfterGamescene()
{
    Axon_Behaviour_Gamescene::ResetOwnerPhysicsAfterGamescene();
    m_pxProjectBrain->m_pxTacticalSystem->m_bUseCharAvoid = true;
}

void Axon_Project_Behaviour_Gamescene::MakeFootStepSoundForAI()
{
    Axon_Sound_Registry *pxSoundRegistry = Axon_System::s_pxSoundRegistry;
    if (pxSoundRegistry)
        pxSoundRegistry->RegisterSound(m_pxBrain->m_uOwnerGuid, m_pxProjectBrain->m_pxMyServerActor->Classification,
                                       *m_pxProjectBrain->m_pxMyServerActor->GetPosition(), 10.0f, 0);
}

bool Axon_Project_Behaviour_Gamescene::GetEnemyPosition(Asura_Vector_3 &xPosition) const
{
    return false;
}

float Axon_Project_Behaviour_Gamescene::GetDistanceToActor(const unsigned int uGuid)
{
    Simp_ServerEntity_Actor *pxActor = Simp_ServerEntity_Actor::FindEntity(uGuid);
    if (pxActor) {
        Asura_Vector_3 xActorPosition = *pxActor->GetPosition();
        Asura_Vector_3 xOurPosition = *m_pxProjectBrain->m_pxMyServerActor->GetPosition();
        return (xOurPosition - xActorPosition).Magnitude();
    }
    return 0.0f;
}

void Axon_Project_Behaviour_Gamescene::DisableNPCCollisions(const bool bDisable)
{
    m_pxProjectBrain->DisableNPCCollisions(bDisable);
}

void Axon_Project_Behaviour_Gamescene::ResetNPCCollisionsAfterGamescene()
{
    m_pxProjectBrain->DisableNPCCollisions(false);
}

// The game's exit conditions: alerted or spotting an enemy (each alone, with the wait time, or only after it),
// and being damaged.
void Axon_Project_Behaviour_Gamescene::UpdateExitConditions()
{
    if (m_bExitConditionsSatisfied)
        return;
    switch (m_pxCurrentGamesceneBaseData->GetExitConditions()) {
    case 1000:
        if (HasBeenAlerted()) {
            m_bExitConditionsSatisfied = true;
        } else {
            m_fTimer -= m_fUpdateTimeSlice;
            if (m_fTimer <= 0.0f)
                m_bExitConditionsSatisfied = true;
        }
        break;
    case 1001:
        if (HasBeenAlerted()) {
            m_fTimer -= m_fUpdateTimeSlice;
            if (m_fTimer <= 0.0f)
                m_bExitConditionsSatisfied = true;
        }
        break;
    case 1002:
        if (HasSpottedEnemy()) {
            m_bExitConditionsSatisfied = true;
        } else {
            m_fTimer -= m_fUpdateTimeSlice;
            if (m_fTimer <= 0.0f)
                m_bExitConditionsSatisfied = true;
        }
        break;
    case 1003:
        if (HasSpottedEnemy()) {
            m_fTimer -= m_fUpdateTimeSlice;
            if (m_fTimer <= 0.0f)
                m_bExitConditionsSatisfied = true;
        }
        break;
    case 1004:
        m_fTimer -= m_fUpdateTimeSlice;
        if (m_fTimer <= 0.0f && HasBeenAlerted())
            m_bExitConditionsSatisfied = true;
        break;
    case 1005:
        m_fTimer -= m_fUpdateTimeSlice;
        if (m_fTimer <= 0.0f && HasSpottedEnemy())
            m_bExitConditionsSatisfied = true;
        break;
    case 1006: {
        float fInitialHealth = m_pxProjectBrain->m_pxMyServerActor->m_fInitialHealth;
        if (m_pxProjectBrain->m_pxMyServerActor->m_fHealth < fInitialHealth)
            m_bExitConditionsSatisfied = true;
        break;
    }
    case 1007: {
        float fInitialHealth = m_pxProjectBrain->m_pxMyServerActor->m_fInitialHealth;
        if (m_pxProjectBrain->m_pxMyServerActor->m_fHealth < fInitialHealth) {
            m_bExitConditionsSatisfied = true;
        } else {
            m_fTimer -= m_fUpdateTimeSlice;
            if (m_fTimer <= 0.0f)
                m_bExitConditionsSatisfied = true;
        }
        break;
    }
    default:
        Axon_Behaviour_Gamescene::UpdateExitConditions();
        break;
    }
}

bool Axon_Project_Behaviour_Gamescene::TestDynamicsPosition(const Asura_Vector_3 &xPosition) const
{
    Asura_Bounding_Box xBB = m_pxProjectBrain->GetCollisionObject()->GetBoundingBox();
    xBB.Displace(xPosition);
    Asura_Hashed_List_ConstIt<Simp_ServerEntity_Actor> xIt(&Simp_ServerEntity_Actor::s_xList);
    while (!xIt.Done()) {
        const Simp_ServerEntity_Actor *pxActor = xIt.GetCurrent();
        if (pxActor->Guid != m_pxProjectBrain->m_uOwnerGuid && pxActor->IsActive() && pxActor->GetBB()) {
            Asura_Bounding_Box xPlayerBB = *pxActor->GetBB();
            xPlayerBB.Displace(*pxActor->GetPosition());
            if (xPlayerBB.Intersects(xBB))
                return false;
        }
        xIt.Next();
    }
    return true;
}
