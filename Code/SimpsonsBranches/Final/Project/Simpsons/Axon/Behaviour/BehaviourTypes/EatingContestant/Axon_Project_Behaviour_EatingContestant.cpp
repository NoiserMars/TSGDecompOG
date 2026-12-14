// Around the World in 80 Bites contestant. Search-for-food child (type 1010), then eat child (type 1008, with the
// pickup's guid). Threat (seen, else heard) within 5 m and out-of-combat timer past 15 s -> fight (melee child,
// type 1000), react-to-other-contestants line at most every 5 s. If the target starts a melee attack and the brain
// decides to block, it turns to face the target instead.
#include "Asura_MemoryManagement_System.h"
#include "Axon_Project_Behaviour_EatingContestant.h"
#include "Axon_Project_Behaviour_SearchFor_Food.h"
#include "Axon_Project_Brain.h"
#include "Axon_Project_Knowledge_System.h"
#include "Axon_Project_Sense_Vision.h"
#include "Axon_Project_Sense_Hearing.h"
#include "Axon_Project_Tactical_System.h"
#include "Axon_Knowledge_System.h"
#include "Axon_Project_Messages.h"
#include "Asura_Matrix_3x3.h"
#include "Asura_Network.h"
#include "Asura_Random.h"
#include "Asura_Timers.h"
#include "Simp_Messages.h"
#include "Asura_Guid.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Shortest time between two react-to-other-contestants lines.
float Axon_Project_Behaviour_EatingContestant::m_fReactToOtherContestantsDialogueRepeatDelay = 5.0f;

// Asks the actor to use the given entity.
// NOTE: both stores go through the one actor pointer, as the original build needs.
static inline void RequestUse(Simp_ServerEntity_Actor *pxActor, unsigned int uUseGuid)
{
    pxActor->m_bUseRequested = true;
    pxActor->m_uUseGuid = uUseGuid;
}

Axon_Project_Behaviour_EatingContestant::Axon_Project_Behaviour_EatingContestant(Axon_Project_Brain *pxBrain)
    : Axon_Project_Behaviour(pxBrain, 1009), m_eState(UNSET), m_fOutOfCombatTimer(Asura_Random::GetFloat(0.0f, 15.0f)),
      m_fStateTimer(0.0f), m_fDialogueLastSpokenTime(0.0f), m_bTargetWasMeleeAttacking(false)
{
}

Axon_Project_Behaviour_EatingContestant::~Axon_Project_Behaviour_EatingContestant()
{
}

bool Axon_Project_Behaviour_EatingContestant::HandleMessage(const Asura_Message *pxMessage)
{
    return false;
}

void Axon_Project_Behaviour_EatingContestant::Deactivate()
{
    Axon_Behaviour *pxNextChild = m_pxChild;
    Axon_Behaviour *pxChild = pxNextChild;
    while (pxChild) {
        pxNextChild = pxNextChild->m_pxSibling;
        UnlinkChild(pxChild);
        m_pxBrain->DestroyBehaviour(pxChild);
        pxChild = pxNextChild;
    }
    m_eState = UNSET;
}

void Axon_Project_Behaviour_EatingContestant::Pause()
{
    m_pxBrain->StandStill();
}

void Axon_Project_Behaviour_EatingContestant::ResetState()
{
    switch (m_eState) {
    case COMBAT: DestroyChildWithType(1000); break;
    case EATING: DestroyChildWithType(1008); break;
    case SEARCHINGFOR_FOOD: DestroyChildWithType(1010); break;
    }

    m_pxBrain->StandStill();
    m_eState = UNSET;
    m_fStateTimer = 0.0f;
}

void Axon_Project_Behaviour_EatingContestant::Update(const float fTimeslice)
{
    if (m_bIsFinished)
        return;

    bool bCanEnterCombat = false;
    Axon_Knowledge *pxTargetThreatKnowledge = 0;
    if (m_fOutOfCombatTimer > 15.0f) {
        Axon_Project_Sense_Vision *pxVision = m_pxBrain->m_pxKnowledgeSystem->m_pxProjectVision;
        Axon_Project_Sense_Hearing *pxHearing = m_pxBrain->m_pxKnowledgeSystem->m_pxProjectHearing;
        if (pxVision)
            pxTargetThreatKnowledge = pxVision->GetClosestThreatKnowledge(999);
        if (!pxTargetThreatKnowledge && pxHearing)
            pxTargetThreatKnowledge = pxHearing->GetClosestThreatKnowledge(999);
        if (pxTargetThreatKnowledge) {
            float fDistanceSquared =
                (pxTargetThreatKnowledge->m_xPosition - *m_pxBrain->m_pxMyServerActor->GetPosition()).MagnitudeSquared();
            if (fDistanceSquared <= 25.0f) {
                bCanEnterCombat = true;
                if (Asura_Timers::GetLocalScaledTime() - m_fDialogueLastSpokenTime >=
                    m_fReactToOtherContestantsDialogueRepeatDelay) {
                    Simp_ServerEntity_Actor *pxActor = m_pxBrain->m_pxMyServerActor;
                    if (pxActor && pxActor->IsActive() && !pxActor->m_bIsDazed) {
                        pxActor->PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_REACT_OTHER_CONTESTANTS);
                        m_fDialogueLastSpokenTime = Asura_Timers::GetLocalScaledTime();
                    }
                }
            }
        }
    }

    Simp_ServerEntity_Actor *pxTarget = m_pxBrain->m_uCurrentTargetGuid != ASURA_GUID_UNREGISTERED
        ? Simp_ServerEntity_Actor::FindEntity(m_pxBrain->m_uCurrentTargetGuid) : 0;
    bool bIsBlocking = m_pxBrain->m_pxMyServerActor->m_bIsBlocking;
    bool bTargetIsMeleeAttacking = pxTarget ? pxTarget->IsMeleeAttacking() : false;
    if (bTargetIsMeleeAttacking != m_bTargetWasMeleeAttacking && !bIsBlocking) {
        if (bTargetIsMeleeAttacking) {
            Asura_Matrix_3x3 xTargetOrientation = *pxTarget->GetOrientation();
            Asura_Vector_3 xTargetPosition = *pxTarget->GetPosition();
            if (m_pxBrain->CheckForMeleeBlocking(xTargetPosition, xTargetOrientation))
                bIsBlocking = true;
        }
        m_bTargetWasMeleeAttacking = bTargetIsMeleeAttacking;
    }

    m_fStateTimer += fTimeslice;
    if (bIsBlocking) {
        if (pxTarget) {
            Asura_Vector_3 xDirection = *pxTarget->GetPosition() - *m_pxBrain->m_pxMyServerActor->GetPosition();
            xDirection.y = 0.0f;
            xDirection.Normalise();
            m_pxBrain->m_pxTacticalSystem->RotateToDirection(xDirection, fTimeslice, 1.0f);
        }
        return;
    }

    switch (m_eState) {
    case UNSET:
        m_fOutOfCombatTimer += fTimeslice;
        m_pxBrain->StandStill();
        if (!m_pxBrain->m_bCanMove)
            return;

        if (CreateChildWithType(1010, 0)) {
            m_eState = SEARCHINGFOR_FOOD;
            m_fStateTimer = 0.0f;
            return;
        }
        if (CreateChildWithType(1000, 0)) {
            m_eState = COMBAT;
            m_fStateTimer = 0.0f;
        }
        return;

    case COMBAT: {
        if (!m_pxBrain->m_bCanMove) {
            DestroyChildWithType(1000);
            m_pxBrain->StandStill();
            m_eState = UNSET;
            return;
        }

        Axon_Behaviour *pxMeleeBehaviour = GetChildWithType(this, 1000, false);
        if (pxMeleeBehaviour) {
            if (m_fStateTimer > 10.0f || pxMeleeBehaviour->m_bIsFinished || pxMeleeBehaviour->m_bIsInError) {
                DestroyChildWithType(1000);
                m_pxBrain->StandStill();
                m_eState = UNSET;
                m_fStateTimer = 0.0f;
                m_fOutOfCombatTimer = Asura_Random::GetFloat(0.0f, 15.0f);
            }
            return;
        }

        m_eState = UNSET;
        m_fStateTimer = 0.0f;
        return;
    }

    case EATING: {
        m_fOutOfCombatTimer += fTimeslice;

        Axon_Behaviour *pxEatBehaviour = GetChildWithType(this, 1008, false);
        if (pxEatBehaviour && pxEatBehaviour->m_bIsFinished) {
            m_eState = UNSET;
            DestroyChildWithType(1008);
        }
        return;
    }

    case SEARCHINGFOR_FOOD: {
        m_fOutOfCombatTimer += fTimeslice;
        if (!m_pxBrain->m_bCanMove) {
            DestroyChildWithType(1010);
            m_pxBrain->StandStill();
            m_eState = UNSET;
            return;
        }

        Axon_Project_Behaviour_SearchFor_Food *pxSearchForFoodBehaviour =
            (Axon_Project_Behaviour_SearchFor_Food *)GetChildWithType(this, 1010, false);
        if (bCanEnterCombat) {
            if (CreateChildWithType(1000, 0)) {
                DestroyChildWithType(1010);
                m_eState = COMBAT;
                m_fStateTimer = 0.0f;
            }
            return;
        }

        if (pxSearchForFoodBehaviour->m_bIsFinished) {
            if (pxSearchForFoodBehaviour->m_pxCurrentPickupObject->CanUse(m_pxBrain->m_pxMyServerActor, 0)) {
                Asura_Message *pxCreateMessage =
                    Asura_Network::CreateMessage(SIMP_MSGID_CREATE_BEHAVIOUR_WITHGUID, sizeof(Axon_Msg_Create_Behaviour_WithGuid), 0, 0);
                if (pxCreateMessage) {
                    Axon_Msg_Create_Behaviour_WithGuid *pxData =
                        (Axon_Msg_Create_Behaviour_WithGuid *)pxCreateMessage->m_pData;
                    if (pxData) {
                        pxData->m_uGuid = pxSearchForFoodBehaviour->m_pxCurrentPickupObject->Guid;
                        if (CreateChildWithType(1008, pxCreateMessage)) {
                            m_eState = EATING;
                            m_fStateTimer = 0.0f;
                            RequestUse(m_pxBrain->m_pxMyServerActor, pxSearchForFoodBehaviour->m_pxCurrentPickupObject->Guid);
                            pxSearchForFoodBehaviour->m_pxCurrentPickupObject->Use(m_pxBrain->m_pxMyServerActor);
                        }
                    }
                    Asura_Network::DestroyMessage(pxCreateMessage);
                }
            }

            if (m_eState != EATING) {
                m_eState = UNSET;
                m_fStateTimer = 0.0f;
            }
            DestroyChildWithType(1010);
        }
        return;
    }

    default:
        m_eState = UNSET;
        m_fStateTimer = 0.0f;
        return;
    }
}
