// Stubborn Ape boss. Idle until a player's in reach; teleports to the barrels, grabs one, then taunts or throws
// at the target (a random three in four), teleporting back between barrels. Code animations: the ape's anim hash,
// then flag 0x100 while idle/holding, 0x80 for the one-shots. Aims at the target entity itself.
#include "Asura_MemoryManagement_System.h"
#include "Axon_Project_Behaviour_StubbornApe.h"
#include "Axon_Project_Brain.h"
#include "Axon_Project_Knowledge_System.h"
#include "Axon_Project_Sense_Vision.h"
#include "Axon_Project_Sense_Hearing.h"
#include "Axon_Project_Tactical_System.h"
#include "Axon_Knowledge_System.h"
#include "Axon_Project_Messages.h"
#include "Simp_ServerActor_StubbornApe.h"
#include "Simp_ServerEntity_Player.h"
#include "Asura_Network.h"
#include "Asura_Random.h"
#include "Asura_Attractor_EntityViews.h"
#include "Asura_Guid.h"
#include "Simp_GUIDs.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Axon_Project_Behaviour_StubbornApe::Axon_Project_Behaviour_StubbornApe(Axon_Project_Brain *pxBrain)
    : Axon_Project_Behaviour(pxBrain, 1016), m_eState(SAS_UNSET), m_bStateInitialised(false), m_fInStateTimer(0.0f),
      m_fThrowDelay(1.0f)
{
}

Axon_Project_Behaviour_StubbornApe::~Axon_Project_Behaviour_StubbornApe()
{
}

bool Axon_Project_Behaviour_StubbornApe::HandleMessage(const Asura_Message *pxMessage)
{
    return false;
}

bool Axon_Project_Behaviour_StubbornApe::Activate()
{
    return true;
}

void Axon_Project_Behaviour_StubbornApe::Deactivate()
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

void Axon_Project_Behaviour_StubbornApe::ResetState()
{
    Axon_Behaviour *pxNextChild = m_pxChild;
    Axon_Behaviour *pxChild = pxNextChild;
    while (pxChild) {
        pxNextChild = pxNextChild->m_pxSibling;
        UnlinkChild(pxChild);
        m_pxBrain->DestroyBehaviour(pxChild);
        pxChild = pxNextChild;
    }
    SwitchToState(SAS_UNSET);
}

void Axon_Project_Behaviour_StubbornApe::Update(const float fTimeslice)
{
    Simp_ServerActor_StubbornApe *pxApe = (Simp_ServerActor_StubbornApe *)m_pxBrain->m_pxMyServerActor;
    m_fInStateTimer += fTimeslice;

    switch (m_eState) {
    case SAS_UNSET:
        m_uApeThrowingPointGuid = 100122;
        m_uApeAtBarrelsGuid = 100123;
        m_pxBrain->m_uCurrentTargetGuid = ASURA_GUID_UNREGISTERED;
        SwitchToState(SAS_IDLE);
        break;

    case SAS_IDLE:
        if (!m_bStateInitialised) {
            m_pxBrain->StandStill();
            m_pxBrain->m_uCodeAnimFlags = 0;
            PlayAnim(0x32d15c5d, 0x100);    // "ape_idle"
            m_bStateInitialised = true;
        }
        if (GetTarget() != 999) {
            SwitchToState(SAS_GETTING_BARREL);
        }
        break;

    case SAS_GETTING_BARREL:
        if (UpdateGettingBarrel()) {
            SwitchToState(SAS_GOT_BARREL);
        }
        break;

    case SAS_GOT_BARREL:
        if (!m_bStateInitialised) {
            PlayAnim(0xd4d5e767, 0x100);    // "ape_attack_ranged_idle_barrel"
            m_bStateInitialised = true;
            break;
        }
        if (m_fInStateTimer > m_fThrowDelay) {
            m_pxBrain->m_uCurrentTargetGuid = GetTarget();
            if (m_pxBrain->m_uCurrentTargetGuid != ASURA_GUID_UNREGISTERED && Asura_Random::GetInt(0, 3) > 0) {
                SwitchToState(SAS_THROW);
                break;
            }
            SwitchToState(SAS_TAUNT);
            break;
        }
        m_pxBrain->m_uCurrentTargetGuid = GetTarget();
        {
            Simp_ServerEntity_Actor *pxTarget =
                Simp_ServerEntity_Actor::FindEntity(ConvertMetaGuidToActualGuid(m_pxBrain->m_uCurrentTargetGuid));
            if (pxTarget) {
                Asura_Vector_3 xDirection;
                PSVECSubtract((const Vec *)pxTarget->GetPosition(), (const Vec *)pxApe->GetPosition(), (Vec *)&xDirection);
                m_pxBrain->m_pxTacticalSystem->RotateToDirection(xDirection, fTimeslice, 0.25f);
            }
        }
        break;

    case SAS_TAUNT:
        if (!m_bStateInitialised) {
            if (Asura_Random::GetInt(0, 1) > 0) {
                PlayAnim(0xa3ea6609, 0x80);    // "ape_attack_ranged_taunt_01_barrel"
            } else {
                PlayAnim(0x0bcb92e8, 0x80);    // "ape_attack_ranged_taunt_02_barrel"
            }
            m_bStateInitialised = true;
            break;
        }
        if (m_fInStateTimer > 2.0f) {
            SwitchToState(SAS_GOT_BARREL);
        }
        break;

    case SAS_THROW:
        if (!m_bStateInitialised) {
            PlayAnim(0x11afe4e9, 0x80);    // "ape_attack_ranged_throw_barrel"
            m_bStateInitialised = true;
            break;
        }
        if (m_fInStateTimer > 0.5f) {
            Simp_ServerEntity_Actor *pxTarget =
                Simp_ServerEntity_Actor::FindEntity(ConvertMetaGuidToActualGuid(m_pxBrain->m_uCurrentTargetGuid));
            if (pxTarget) {
                pxApe->LaunchBarrel(*pxTarget->GetPosition());
            }
            SwitchToState(SAS_GETTING_BARREL);
        }
        break;

    case SAS_FLICKED:
        SwitchToState(SAS_DESTROY_HOG);
        break;

    case SAS_DESTROY_HOG:
        SwitchToState(SAS_GETTING_BARREL);
        break;
    }
}

bool Axon_Project_Behaviour_StubbornApe::UpdateGettingBarrel()
{
    Simp_ServerActor_StubbornApe *pxApe = (Simp_ServerActor_StubbornApe *)m_pxBrain->m_pxMyServerActor;

    switch (m_uSubState) {
    case 0: {
        Asura_Message *pxMessage = Asura_Network::CreateMessage(ASURA_MSG_AXON_GAMESCENE_ATTRACT_TO_NODE, sizeof(Axon_Msg_Gamescene_Attract_To_Node), 0, 0);
        if (pxMessage) {
            pxMessage->From = pxApe->GetGuid();
            pxMessage->To = pxApe->GetGuid();
            Axon_Msg_Gamescene_Attract_To_Node *pxData = (Axon_Msg_Gamescene_Attract_To_Node *)pxMessage->m_pData;
            if (pxData) {
                pxData->m_uAttractorGuid = m_uApeAtBarrelsGuid;
            }
            Asura_Network::Send(pxMessage, true, true);
        }
        m_uSubState = 1;
        break;
    }
    case 1:
        m_pxBrain->StandStill();
        m_pxBrain->m_uCodeAnimFlags = 0;
        PlayAnim(0x89a4e258, 0x80);    // "ape_draw_barrel"
        m_fInStateTimer = 0.0f;
        m_uSubState = 2;
        break;
    case 2:
        pxApe->GrabBarrel();
        m_fInStateTimer = 0.0f;
        m_uSubState = 3;
        break;
    case 3:
        m_uSubState = 4;
        break;
    case 4: {
        Asura_Message *pxMessage = Asura_Network::CreateMessage(ASURA_MSG_AXON_GAMESCENE_ATTRACT_TO_NODE, sizeof(Axon_Msg_Gamescene_Attract_To_Node), 0, 0);
        if (pxMessage) {
            pxMessage->From = pxApe->GetGuid();
            pxMessage->To = pxApe->GetGuid();
            Axon_Msg_Gamescene_Attract_To_Node *pxData = (Axon_Msg_Gamescene_Attract_To_Node *)pxMessage->m_pData;
            if (pxData) {
                pxData->m_uAttractorGuid = m_uApeThrowingPointGuid;
            }
            Asura_Network::Send(pxMessage, true, true);
        }
        m_uSubState = 5;
        break;
    }
    case 5:
        m_pxBrain->StandStill();
        m_pxBrain->m_uCodeAnimFlags = 0;
        return true;
    }
    return false;
}

inline void Axon_Project_Behaviour_StubbornApe::SwitchToState(StubbornApeState eState)
{
    m_eState = eState;
    m_uSubState = 0;
    m_bStateInitialised = false;
    m_fInStateTimer = 0.0f;
}

inline void Axon_Project_Behaviour_StubbornApe::PlayAnim(unsigned int uAnimHash, unsigned int uCodeAnimFlags)
{
    static_cast<Simp_ServerActor_NPC *>(m_pxBrain->m_pxMyServerActor)->m_uAnimToPlay = uAnimHash;
    m_pxBrain->m_uCodeAnimFlags = 0;
    m_pxBrain->m_uCodeAnimFlags |= uCodeAnimFlags;
}

inline unsigned int Axon_Project_Behaviour_StubbornApe::ConvertMetaGuidToActualGuid(unsigned int uMetaGuid)
{
    unsigned int uActualGuid = ASURA_GUID_UNREGISTERED;
    if (uMetaGuid != ASURA_GUID_UNREGISTERED) {
        Simp_ServerEntity_Player *pxPlayer = Simp_ServerEntity_Player::FindPlayerForMetaGUID(uMetaGuid);
        if (pxPlayer && pxPlayer->IsActive())
            uActualGuid = pxPlayer->GetGuid();
        Simp_ServerActor_NPC *pxBuddy = Simp_ServerActor_NPC::FindBuddyForMetaGUID(uMetaGuid);
        if (pxBuddy && pxBuddy->IsActive())
            uActualGuid = pxBuddy->GetGuid();
    }
    return uActualGuid;
}

inline Axon_Knowledge *Axon_Project_Behaviour_StubbornApe::GetTargetKnowledge(unsigned int uMetaGuid)
{
    Axon_Knowledge *pxKnowledge = 0;
    Axon_Project_Sense_Vision *pxVision = m_pxBrain->m_pxKnowledgeSystem->m_pxProjectVision;
    if (pxVision && uMetaGuid != ASURA_GUID_UNREGISTERED)
        pxKnowledge = pxVision->GetThreatKnowledgeOnGuid(ConvertMetaGuidToActualGuid(uMetaGuid));
    if (!pxKnowledge) {
        Axon_Project_Sense_Hearing *pxHearing = m_pxBrain->m_pxKnowledgeSystem->m_pxProjectHearing;
        if (pxHearing && uMetaGuid != ASURA_GUID_UNREGISTERED)
            pxKnowledge = pxHearing->GetThreatKnowledgeOnGuid(ConvertMetaGuidToActualGuid(uMetaGuid));
    }
    return pxKnowledge;
}

unsigned int Axon_Project_Behaviour_StubbornApe::GetTarget()
{
    int iWhoDoITarget = 0;

    if (((Simp_ServerActor_StubbornApe *)m_pxBrain->m_pxMyServerActor)->m_uCurrentSelectedTargetGuid != ASURA_GUID_UNREGISTERED) {
        return ((Simp_ServerActor_StubbornApe *)m_pxBrain->m_pxMyServerActor)->m_uCurrentSelectedTargetGuid;
    }

    Axon_Knowledge *pxKnowledge = GetTargetKnowledge(SIMP_GUID_BART);
    if (pxKnowledge) {
        Simp_ServerEntity_Actor *pxActor = Simp_ServerEntity_Actor::FindEntity(pxKnowledge->m_uSourceGuid);
        if (pxActor) {
            if (pxKnowledge->m_fDistance < 35.0f && pxActor->m_fHealth > 0.01f) iWhoDoITarget |= 1;
        }
    }

    pxKnowledge = GetTargetKnowledge(SIMP_GUID_LISA);
    if (pxKnowledge) {
        Simp_ServerEntity_Actor *pxActor = Simp_ServerEntity_Actor::FindEntity(pxKnowledge->m_uSourceGuid);
        if (pxActor) {
            if (pxKnowledge->m_fDistance < 35.0f && pxActor->m_fHealth > 0.01f) iWhoDoITarget |= 2;
        }
    }

    switch (iWhoDoITarget) {
    case 0:
        return ASURA_GUID_UNREGISTERED;
    case 1:
        return SIMP_GUID_BART;
    case 2:
        return SIMP_GUID_LISA;
    case 3:
        return (Asura_Random::GetInt(0, 2) == 2) ? SIMP_GUID_BART : SIMP_GUID_LISA;
    }
    return ASURA_GUID_UNREGISTERED;
}
