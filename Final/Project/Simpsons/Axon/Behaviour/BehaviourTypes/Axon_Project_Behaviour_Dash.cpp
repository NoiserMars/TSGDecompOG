// NPC dash attack on the closest seen (else heard) threat. Out of the dash weapon's range: GetTo child to the
// range limit first. In range: waits out any flinch, starts the dash-charge move, waits the weapon's fire delay,
// then runs at the threat for as long as the distance needs and damages the first actor it hits.
#include "Asura_MemoryManagement_System.h"
#include "Axon_Project_Behaviour_Dash.h"
#include "Axon_Project_Brain.h"
#include "Axon_Project_Knowledge_System.h"
#include "Axon_Project_Sense_Hearing.h"
#include "Axon_Project_Sense_Vision.h"
#include "Axon_Project_Tactical_System.h"
#include "Axon_Project_Messages.h"
#include "Simp_Damage_System.h"
#include "Asura_Physics_Object.h"
#include "Simp_ClientEntity_Actor.h"
#include "Simp_Movement_System.h"
#include "Simp_NPC_Moves.h"
#include "Asura_Maths.h"
#include "Asura_Network.h"
#include "Simp_Messages.h"
#include "Asura_Guid.h"

// The file's memory-management static.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Leaving the walk state destroys the GetTo child. The move timer restarts while the reset flag is set.
static inline void SetState(Axon_Project_Behaviour_Dash *pxThis, Axon_Project_Behaviour_Dash::State eState)
{
    if (pxThis->m_eState == Axon_Project_Behaviour_Dash::HEADING_TOWARDS_TARGET)
        pxThis->DestroyChildWithType(1003);
    pxThis->m_eState = eState;
    if (pxThis->m_bResetStateTimer)
        pxThis->m_fMoveTimer = 0.0f;
}

// Turns the actor's object collision reports on or off.
static inline void SetReportCollisions(Axon_Project_Behaviour_Dash *pxThis, bool bReport)
{
    Simp_ServerEntity_Actor *pxMyActor = pxThis->m_pxBrain->m_pxMyServerActor;
    if (pxMyActor) {
        Asura_Physics_Object *pxPhysicsObject = pxMyActor->GetPhysicsObject();
        if (pxPhysicsObject)
            pxPhysicsObject->SetReportObjectCollisions(bReport);
    }
}

// Starts one of the dash moves on the server, aimed at the threat.
static inline void SendDashMove(Axon_Project_Behaviour_Dash *pxThis, unsigned int uMoveHash)
{
    Asura_Message *pxMessage = Asura_Network::CreateMessage(SIMP_MSGID_MOVE_START, sizeof(Simp_Msg_Move_Target_Start), 0, 0);
    if (pxMessage) {
        Simp_Msg_Move_Target_Start *pxData = (Simp_Msg_Move_Target_Start *)pxMessage->m_pData;
        if (pxData) {
            pxData->m_uStartFlags = 0;
            pxData->m_uID = uMoveHash;
            pxData->m_uMsgFlags = 0;
            pxData->m_bForceAbort = true;
            pxData->m_uTargetGuid = pxThis->m_uTargetThreatGuid;
        }
        pxMessage->To = ASURA_GUID_MY_CLIENT_ENTITIES;
        pxMessage->From = pxThis->m_pxBrain->m_uOwnerGuid;
        pxMessage->m_bGuaranteed = true;
        Asura_Network::Send(pxMessage, true, true);
    }
}

// Aborts the current dash move.
static inline void AbortDashMove(Axon_Project_Behaviour_Dash *pxThis)
{
    Asura_Message *pxMessage = Asura_Network::CreateMessage(SIMP_MSGID_MOVE, sizeof(Simp_Msg_Move), 0, 0);
    if (pxMessage) {
        Simp_Msg_Move *pxData = (Simp_Msg_Move *)pxMessage->m_pData;
        if (pxData)
            pxData->m_bFromPlayerSystem = false;
        pxMessage->To = pxThis->m_pxBrain->m_uOwnerGuid;
        pxMessage->From = pxThis->m_pxBrain->m_uOwnerGuid;
        pxMessage->m_bGuaranteed = true;
        Asura_Network::Send(pxMessage, true, true);
    }
}

Axon_Project_Behaviour_Dash::Axon_Project_Behaviour_Dash(Axon_Project_Brain *pxBrain)
    : Axon_Project_Behaviour(pxBrain, 1023), m_eState(UNSET), m_fMoveTimer(0.0f), m_fTimeToTarget(0.0f),
      m_uTargetThreatGuid(ASURA_GUID_UNREGISTERED), m_bResetStateTimer(true)
{
}

Axon_Project_Behaviour_Dash::~Axon_Project_Behaviour_Dash()
{
}

bool Axon_Project_Behaviour_Dash::HandleMessage(const Asura_Message *pxMessage)
{
    return false;
}

bool Axon_Project_Behaviour_Dash::Activate()
{
    Axon_Knowledge *pxTargetThreatKnowledge = 0;
    Axon_Project_Sense_Vision *pxVision = m_pxBrain->m_pxKnowledgeSystem->m_pxProjectVision;
    if (pxVision)
        pxTargetThreatKnowledge = pxVision->GetClosestThreatKnowledge(999);
    Axon_Project_Sense_Hearing *pxHearing = m_pxBrain->m_pxKnowledgeSystem->m_pxProjectHearing;
    if (!pxTargetThreatKnowledge && pxHearing)
        pxTargetThreatKnowledge = pxHearing->GetClosestThreatKnowledge(999);
    if (pxTargetThreatKnowledge) {
        m_pxBrain->m_uCurrentTargetGuid = m_uTargetThreatGuid = pxTargetThreatKnowledge->m_uSourceGuid;
        m_pxBrain->m_pxTacticalSystem->m_bUseCharAvoid = false;
        return true;
    }
    return false;
}

// Stops the collision reports, aborts an unfinished dash move and destroys the children.
void Axon_Project_Behaviour_Dash::Deactivate()
{
    SetReportCollisions(this, false);
    m_pxBrain->m_uCurrentTargetGuid = ASURA_GUID_UNREGISTERED;
    m_pxBrain->m_pxTacticalSystem->m_bUseCharAvoid = true;
    if (m_eState != FINISH && m_pxBrain->m_bActive && m_pxBrain->IsMoveInProgress()) {
        Simp_ClientEntity_Actor *pxMyClientActor = m_pxBrain->m_pxMyClientActor;
        if (pxMyClientActor) {
            Simp_Movement_System *pxMovementSystem = pxMyClientActor->m_pxMovementSystem;
            if (pxMovementSystem) {
                Simp_Move *pxCurrentMove = pxMovementSystem->m_pxCurrentMove;
                if (pxCurrentMove) {
                    unsigned int uMoveHash = pxCurrentMove->m_uHash;
                    if (uMoveHash == 0x0864c118 || uMoveHash == 0xcccb56a7)    // "Simp_NPC_Move_DashAttackCharge", "Simp_NPC_Move_DashAttackRun"
                        AbortDashMove(this);
                }
            }
        }
    }
    Axon_Behaviour *pxNextChild = m_pxChild;
    Axon_Behaviour *pxChild = pxNextChild;
    while (pxChild) {
        pxNextChild = pxNextChild->m_pxSibling;
        UnlinkChild(pxChild);
        m_pxBrain->DestroyBehaviour(pxChild);
        pxChild = pxNextChild;
    }
}

void Axon_Project_Behaviour_Dash::Pause()
{
    m_pxBrain->StandStill();
}

// Dash state machine. The behaviour finishes when the NPC or its threat is dead, dazed or no longer hostile.
void Axon_Project_Behaviour_Dash::PerFrameUpdate(const float fTimeslice)
{
    if (m_bIsFinished)
        return;

    Simp_ServerActor_NPC *pxMe = (Simp_ServerActor_NPC *)m_pxBrain->m_pxMyServerActor;
    if (pxMe->IsDead()) {
        m_bIsFinished = true;
        return;
    }
    if (pxMe->m_bIsDazed) {
        m_bIsFinished = true;
        return;
    }

    Simp_ServerEntity_Actor *pxTargetActor = Simp_ServerEntity_Actor::FindEntity(m_uTargetThreatGuid);
    if (!pxTargetActor || pxTargetActor->IsDead() || pxTargetActor->m_bIsDazed ||
        !pxMe->IsHostileTowards(pxTargetActor->m_eAllegiance)) {
        m_bIsFinished = true;
        return;
    }
    if (!pxTargetActor->IsActive()) {
        if (!CheckForPlayerSwitch(m_uTargetThreatGuid))
            m_bIsFinished = true;
        return;
    }

    Asura_Vector_3 xMyPosition = *m_pxBrain->m_pxMyServerActor->GetPosition();
    Asura_Vector_3 xTargetPosition = *pxTargetActor->GetPosition();
    Simp_ServerActor_NPC *pxMyNPC = (Simp_ServerActor_NPC *)m_pxBrain->m_pxMyServerActor;

    switch (m_eState) {
    case UNSET: {
        if (pxMyNPC && pxMyNPC->IsUsingRangedWeapon()) {
            pxMyNPC->m_bMobRangedAttackRequested = false;
            break;
        }
        float fMaxWeaponDistance = pxMe->GetWeaponData(1)->m_fMaxDistance;
        Asura_Vector_3 xDir = xMyPosition - xTargetPosition;
        float fDistance = xDir.Normalise();
        if (fDistance > fMaxWeaponDistance) {
            Asura_Vector_3 xGotoPos = xTargetPosition + xDir * fMaxWeaponDistance;
            if (CreateGetToBehaviour(xGotoPos, m_uTargetThreatGuid)) {
                SetState(this, HEADING_TOWARDS_TARGET);
                m_bIsInError = false;
            } else {
                m_bIsInError = true;
            }
        } else {
            SetState(this, START_AIM);
        }
        break;
    }
    case HEADING_TOWARDS_TARGET: {
        Axon_Behaviour *pxGetToBehaviour = GetChildWithType(this, 1003, false);
        if (pxGetToBehaviour) {
            if (pxGetToBehaviour->m_bIsFinished)
                SetState(this, START_AIM);
            else if (pxGetToBehaviour->m_bIsInError)
                SetState(this, UNSET);
        } else {
            SetState(this, UNSET);
        }
        break;
    }
    case START_AIM:
        if (!m_pxBrain->IsFlinching()) {
            SendDashMove(this, 0x0864c118);    // "Simp_NPC_Move_DashAttackCharge"
            SetState(this, AIM);
        }
        break;
    case AIM: {
        if (m_pxBrain->IsFlinching()) {
            m_bResetStateTimer = false;
            SetState(this, START_AIM);
            break;
        }
        m_bResetStateTimer = true;
        m_fMoveTimer += fTimeslice;
        float fFireDelay = pxMe->GetWeaponData(1)->m_fFireDelay;
        if (m_fMoveTimer > fFireDelay) {
            float fAnimSpeed = 9.491f;
            Simp_ClientEntity_Actor *pxMyClientActor = m_pxBrain->m_pxMyClientActor;
            if (pxMyClientActor)
                pxMyClientActor->GetAverageAnimSpeed(150, fAnimSpeed, false);
            m_fTimeToTarget = (xTargetPosition - xMyPosition).Magnitude() / fAnimSpeed;
            m_fTimeToTarget += 0.2f;
            SendDashMove(this, 0xcccb56a7);    // "Simp_NPC_Move_DashAttackRun"
            SetReportCollisions(this, true);
            SetState(this, CHARGE);
        }
        break;
    }
    case CHARGE:
        m_fMoveTimer += fTimeslice;
        if (m_fMoveTimer > m_fTimeToTarget) {
            SendDashMove(this, 0xcc9d0c60);    // "Simp_NPC_Move_DashAttackMiss"
            SetReportCollisions(this, false);
            SetState(this, FINISH);
        } else {
            Asura_Physics_Object *pxPhysicsObject = pxMe->GetPhysicsObject();
            if (pxPhysicsObject && pxPhysicsObject->HasHitSomething()) {
                const Asura_Physics_ObjectCollisionReport *pxCollisionReport =
                    pxPhysicsObject->GetObjectCollisionReportList();
                while (pxCollisionReport) {
                    Simp_ServerEntity_Actor *pxHitActor =
                        Simp_ServerEntity_Actor::FindEntity(pxCollisionReport->GetEntityGuid());
                    if (pxHitActor) {
                        Asura_Vector_3 xOffsetDir = *pxHitActor->GetPosition() - xMyPosition;
                        xOffsetDir.y = 0.0f;
                        xOffsetDir.Normalise();
                        SendDashMove(this, 0xcccb2faf);    // "Simp_NPC_Move_DashAttackHit"
                        float fDamage = pxMe->GetWeaponData(1)->m_fDamageDone;
                        Simp_Damage_System::DealDamage(
                            pxMe->Guid, pxHitActor->Guid, xOffsetDir, fDamage,
                            pxMe->m_aeAllegianceReaction[pxHitActor->m_eAllegiance] == SIMP_ALLEGIANCE_REACTION_PEACEFUL
                                ? (SIMP_DAMAGETYPE)13 : SIMP_DT_NORMAL,
                            0, 0, Asura_Maths::ZeroVector3, pxMe->GetWeaponData(1)->m_bWillKnockdown ? 256 : 1);
                        SetReportCollisions(this, false);
                        SetState(this, FINISH);
                        break;
                    }
                    pxCollisionReport = pxCollisionReport->GetNextReport();
                }
            }
        }
        break;
    case FINISH:
        m_bIsFinished = true;
        break;
    }
}

bool Axon_Project_Behaviour_Dash::CreateGetToBehaviour(const Asura_Vector_3 &xActorPosition, const unsigned int uTargetGuid)
{
    Asura_Message *pxCreateMessage =
        Asura_Network::CreateMessage(SIMP_MSGID_CREATE_MOVEMENT_BEHAVIOUR, sizeof(Axon_Msg_Create_Movement_Behaviour), 0, 0);
    if (pxCreateMessage) {
        Axon_Msg_Create_Movement_Behaviour *pxData = (Axon_Msg_Create_Movement_Behaviour *)pxCreateMessage->m_pData;
        if (pxData) {
            pxData->m_uAllFlags = 0;
            pxData->m_xPosition = xActorPosition;
            pxData->m_uTargetGuid = uTargetGuid;
            pxData->m_fRange = Axon_Project_Tactical_System::s_fDefaultReachedTargetRange;
        }
    }
    Axon_Behaviour *pxNewBehaviour = m_pxBrain->CreateBehaviour(1003, pxCreateMessage);
    Asura_Network::DestroyMessage(pxCreateMessage);
    if (pxNewBehaviour && !pxNewBehaviour->DoActivate()) {
        Axon_Behaviour *pxBehaviourToDestroy = pxNewBehaviour;
        m_pxBrain->DestroyBehaviour(pxBehaviourToDestroy);
    } else {
        LinkChild(pxNewBehaviour);
        return true;
    }
    return false;
}
