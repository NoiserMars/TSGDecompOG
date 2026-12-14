// Berserk. Target = closest seen (else heard) threat. Stands still for the berserk weapon's delay, then charges
// via a get-to child (type 1003). On arrival, or when the child ends, winds up its ranged/charge attack. Wind-up
// move ends -> explodes with the berserk weapon's damage, plays the weapon's or skin's effect, damages itself, done.
// Ends early if it or the target dies or is dazed, the target stops being hostile, or an inactive target can't be
// swapped for the other player.
// States: 0 start, 1 wait, 2 charge, 3 wind-up, 4 attack, 5 done. Berserk weapon is weapon slot 2.
#include "Asura_MemoryManagement_System.h"
#include "Axon_Project_Behaviour_Berserk.h"
#include "Axon_Project_Brain.h"
#include "Axon_Project_Knowledge_System.h"
#include "Axon_Project_Sense_Hearing.h"
#include "Axon_Project_Sense_Vision.h"
#include "Axon_Project_Tactical_System.h"
#include "Axon_Project_Messages.h"
#include "Simp_Damage_System.h"
#include "Asura_PFX_Effect.h"
#include "Asura_Maths.h"
#include "Asura_Network.h"
#include "Simp_Messages.h"
#include "Asura_Guid.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

static inline void SetState(Axon_Project_Behaviour_Berserk *pxThis, int iState)
{
    if (pxThis->m_iState == 2) {
        pxThis->DestroyChildWithType(1003);
        pxThis->m_pxBrain->StandStill();
    }
    pxThis->m_iState = iState;
    if (pxThis->m_bResetStateTimer)
        pxThis->m_fStateTimer = 0.0f;
}

Axon_Project_Behaviour_Berserk::Axon_Project_Behaviour_Berserk(Axon_Project_Brain *pxBrain)
    : Axon_Project_Behaviour(pxBrain, 1024), m_iState(0), m_fStateTimer(0.0f), m_uTargetGuid(ASURA_GUID_UNREGISTERED),
      m_bResetStateTimer(true)
{
}

Axon_Project_Behaviour_Berserk::~Axon_Project_Behaviour_Berserk()
{
}

bool Axon_Project_Behaviour_Berserk::HandleMessage(const Asura_Message *pxMessage)
{
    return false;
}

bool Axon_Project_Behaviour_Berserk::Activate()
{
    Axon_Knowledge *pxThreatKnowledge = 0;
    Axon_Project_Sense_Vision *pxVision = m_pxBrain->m_pxKnowledgeSystem->m_pxProjectVision;
    if (pxVision)
        pxThreatKnowledge = pxVision->GetClosestThreatKnowledge(999);
    Axon_Project_Sense_Hearing *pxHearing = m_pxBrain->m_pxKnowledgeSystem->m_pxProjectHearing;
    if (!pxThreatKnowledge && pxHearing)
        pxThreatKnowledge = pxHearing->GetClosestThreatKnowledge(999);
    if (pxThreatKnowledge) {
        m_pxBrain->m_uCurrentTargetGuid = m_uTargetGuid = pxThreatKnowledge->m_uSourceGuid;
        return true;
    }
    return false;
}

void Axon_Project_Behaviour_Berserk::Deactivate()
{
    m_pxBrain->m_uCurrentTargetGuid = ASURA_GUID_UNREGISTERED;
    Axon_Behaviour *pxNextChild = m_pxChild;
    Axon_Behaviour *pxChild = pxNextChild;
    while (pxChild) {
        pxNextChild = pxNextChild->m_pxSibling;
        UnlinkChild(pxChild);
        m_pxBrain->DestroyBehaviour(pxChild);
        pxChild = pxNextChild;
    }
}

void Axon_Project_Behaviour_Berserk::Pause()
{
    m_pxBrain->StandStill();
}

void Axon_Project_Behaviour_Berserk::PerFrameUpdate(const float fTimeslice)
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

    Simp_ServerEntity_Actor *pxTarget = Simp_ServerEntity_Actor::FindEntity(m_uTargetGuid);
    if (!pxTarget || pxTarget->IsDead() || pxTarget->m_bIsDazed || !pxMe->IsHostileTowards(pxTarget->m_eAllegiance)) {
        m_bIsFinished = true;
        return;
    }
    if (!pxTarget->IsActive()) {
        if (!CheckForPlayerSwitch(m_uTargetGuid))
            m_bIsFinished = true;
        return;
    }

    Asura_Vector_3 xMyPosition = *m_pxBrain->m_pxMyServerActor->GetPosition();
    Asura_Vector_3 xTargetPosition = *pxTarget->GetPosition();
    Simp_ServerActor_NPC *pxNPC = (Simp_ServerActor_NPC *)m_pxBrain->m_pxMyServerActor;

    switch (m_iState) {
    case 0:
        if (pxNPC && !pxNPC->IsUsingRangedWeapon()) {
            pxNPC->m_bMobRangedAttackRequested = true;
            break;
        }
        m_pxBrain->StandStill();
        SetState(this, 1);
        break;
    case 1: {
        m_fStateTimer += fTimeslice;
        float fFireDelay = pxMe->GetWeaponData(2)->m_fFireDelay;
        if (m_fStateTimer > fFireDelay) {
            if (CreateGetToBehaviour(xTargetPosition, m_uTargetGuid)) {
                SetState(this, 2);
                m_bIsInError = false;
            } else {
                m_bIsInError = true;
            }
        }
        break;
    }
    case 2:
        if ((xTargetPosition - xMyPosition).Magnitude() < 1.5f) {
            SetState(this, 3);
        } else {
            Axon_Behaviour *pxGetTo = GetChildWithType(this, 1003, false);
            if (pxGetTo) {
                if (pxGetTo->m_bIsFinished || pxGetTo->m_bIsInError)
                    SetState(this, 3);
            } else {
                SetState(this, 0);
            }
        }
        break;
    case 3:
        if (!m_pxBrain->IsFlinching()) {
            if (pxMe->m_uRangedWeapon)
                m_pxBrain->m_uCodeAnimFlags |= 32;
            else
                pxMe->m_bRangedFireRequested = true;
            SetState(this, 4);
        }
        break;
    case 4:
        if (m_pxBrain->IsFlinching()) {
            m_bResetStateTimer = false;
            SetState(this, 3);
            break;
        }
        m_bResetStateTimer = true;
        if (pxMe->IsMoveInProgress()) {
            m_fStateTimer += fTimeslice;
            if (m_fStateTimer < 1.0f)
                break;
        }
        if (pxNPC && pxNPC->IsUsingRangedWeapon())
            pxNPC->m_bMobRangedAttackRequested = false;
        {
            float fDamage = pxMe->GetWeaponData(2)->m_fDamageDone;
            unsigned int uGuid = pxMe->Guid;
            Simp_Damage_System::Explode(uGuid, *pxMe->GetPosition(), 3.0f, fDamage, SIMP_DT_EXPLOSIVE, true, false, 2, 1);
        }
        if (pxMe->m_uRangedWeapon == 0x2e3aa2) {
            Asura_Vector_3 xEffectPosition = *pxMe->GetPosition() + Asura_Vector_3(0.0f, -0.5f, 0.0f);
            Asura_Vector_3 xEffectDirection(0.0f, -1.0f, 0.0f);
            Asura_PFX_Entity_Effect::Create(xEffectPosition, xEffectDirection, 0x46a5434c, 0, 15);    // "Gen_explosion_E"
            Simp_Damage_System::DealDamage(pxMe->Guid, pxMe->Guid, Asura_Vector_3(0.0f, -1.0f, 0.0f), 0.0f,
                                           SIMP_DT_EXPLOSIVE, 0, 0, Asura_Maths::ZeroVector3, 17);
        } else {
            if (pxMe->m_uSkinID == 0xc4af2cb0) {   // "Otto_ghost"; "otto_ghost"
                Asura_Vector_3 xEffectPosition = *pxMe->GetPosition() + Asura_Vector_3(0.0f, -0.5f, 0.0f);
                Asura_Vector_3 xEffectDirection(0.0f, -1.0f, 0.0f);
                Asura_PFX_Entity_Effect::Create(xEffectPosition, xEffectDirection, 0x95882c3d, 0, 15);    // "NevQ_Ottoghost_death_E"
            }
            Simp_Damage_System::DealDamage(pxMe->Guid, pxMe->Guid, Asura_Vector_3(0.0f, -1.0f, 0.0f), 0.0f,
                                           SIMP_DT_EXPLOSIVE, 0, 0, Asura_Maths::ZeroVector3, 80);
        }
        SetState(this, 5);
        break;
    case 5:
        m_bIsFinished = true;
        break;
    }
}

bool Axon_Project_Behaviour_Berserk::CreateGetToBehaviour(const Asura_Vector_3 &xPosition, unsigned int uTargetGuid)
{
    Asura_Message *pxCreateMessage =
        Asura_Network::CreateMessage(SIMP_MSGID_CREATE_MOVEMENT_BEHAVIOUR, sizeof(Axon_Msg_Create_Movement_Behaviour), 0, 0);
    if (pxCreateMessage) {
        Axon_Msg_Create_Movement_Behaviour *pxData = (Axon_Msg_Create_Movement_Behaviour *)pxCreateMessage->m_pData;
        if (pxData) {
            pxData->m_uAllFlags = 0;
            pxData->m_xPosition = xPosition;
            pxData->m_uTargetGuid = uTargetGuid;
            pxData->m_fRange = Axon_Project_Tactical_System::s_fDefaultReachedTargetRange;
            pxData->m_bRetryOldDestination = true;
        }
    }
    Axon_Behaviour *pxChild = m_pxBrain->CreateBehaviour(1003, pxCreateMessage);
    Asura_Network::DestroyMessage(pxCreateMessage);
    if (pxChild && !pxChild->DoActivate()) {
        Axon_Behaviour *pxFailedChild = pxChild;
        m_pxBrain->DestroyBehaviour(pxFailedChild);
    } else {
        LinkChild(pxChild);
        return true;
    }
    return false;
}
