// Shakespeare boss. Closest visible live player within 20 units: draw, fire, wait out the time the creating
// message gave, back to the gamescene. Two attack variants; swaps after three shots with the first or one with
// the second. Anims run as code animations (flag 0x100 while playing, 0x80 while drawing/firing). An anim with no
// controller finishes after 10 frames.
#include "Asura_MemoryManagement_System.h"
#include "Axon_Project_Behaviour_Shakespeare.h"
#include "Axon_Project_Brain.h"
#include "Axon_Project_Knowledge_System.h"
#include "Axon_Project_Sense_Vision.h"
#include "Axon_Knowledge_System.h"
#include "Axon_Project_Messages.h"
#include "Simp_ServerActor_Shakespeare.h"
#include "Simp_ServerEntity_Player.h"
#include "Simp_ClientEntity_ActorViews.h"
#include "Asura_ClientEntity_PhysicalObject.h"
#include "Asura_Animation.h"
#include "Asura_AnimationController_Animation.h"
#include "Asura_Attractor_EntityViews.h"
#include "Simp_Messages.h"
#include "Asura_Guid.h"
#include "Simp_GUIDs.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Shots fired with the current attack variant.
unsigned int Axon_Project_Behaviour_Shakespeare::s_uAttacksFired;

Axon_Project_Behaviour_Shakespeare::Axon_Project_Behaviour_Shakespeare(Axon_Project_Brain *pxBrain)
    : Axon_Project_Behaviour(pxBrain, 1021), m_eState(WSS_UNSET), m_uSubState(0), m_fInStateTimer(0.0f),
      m_uCurrentTargetGuid(ASURA_GUID_UNREGISTERED), m_fStayInBehaviourTime(0.0f), m_iAnimStartTimeout(0), m_iCurrentWeapon(0)
{
}

Axon_Project_Behaviour_Shakespeare::~Axon_Project_Behaviour_Shakespeare()
{
}

// Takes the target and the time to stay in the behaviour from the create message.
bool Axon_Project_Behaviour_Shakespeare::HandleMessage(const Asura_Message *pxMessage)
{
    switch (pxMessage->m_usMsgID) {
    case SIMP_MSGID_CREATE_BEHAVIOUR_WITHGUID: {
        const Axon_Msg_Create_Behaviour_WithGuid *pxData = (const Axon_Msg_Create_Behaviour_WithGuid *)pxMessage->m_pData;
        if (pxData) {
            m_uCurrentTargetGuid = pxData->m_uGuid;
            m_fStayInBehaviourTime = pxData->m_fTime;
        } else {
            m_uCurrentTargetGuid = ASURA_GUID_UNREGISTERED;
            m_fStayInBehaviourTime = 0.0f;
        }
        return true;
    }
    }
    return false;
}

bool Axon_Project_Behaviour_Shakespeare::Activate()
{
    return true;
}

void Axon_Project_Behaviour_Shakespeare::Deactivate()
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

void Axon_Project_Behaviour_Shakespeare::PerFrameUpdate(const float fTimeslice)
{
    if (m_bIsFinished)
        return;

    m_fInStateTimer += fTimeslice;

    Simp_ServerActor_Shakespeare *pxWill = static_cast<Simp_ServerActor_Shakespeare *>(m_pxBrain->m_pxMyServerActor);
    unsigned int uCodeAnimFlag = 0;

    switch (m_eState) {
    case WSS_UNSET:
        PlayAnim(0x030899c1, 0x100);    // "shakespeare_idle"
        uCodeAnimFlag = 0x100;
        if (m_uCurrentTargetGuid == ASURA_GUID_UNREGISTERED)
            m_uCurrentTargetGuid = GetPlayerTarget();
        if (m_uCurrentTargetGuid != ASURA_GUID_UNREGISTERED)
            SwitchToState(WSS_DRAW_WEAPON);
        else
            SwitchToState(WSS_BACK_TO_GAMESCENE);
        break;

    case WSS_DRAW_WEAPON:
        uCodeAnimFlag = 0x80;
        if (m_uSubState == 0) {
            switch (m_iCurrentWeapon) {
            case 0:
                PlayAnim(0x58622877, 0x100);    // "shakespeare_draw_quill"
                break;
            case 1:
                PlayAnim(0x5879f8cf, 0x100);    // "shakespeare_draw_skull"
                break;
            }
            m_uSubState = 1;
        } else if (HasAnimFinished()) {
            SwitchToState(WSS_FIRE_WEAPON);
        }
        break;

    case WSS_FIRE_WEAPON:
        uCodeAnimFlag = 0x80;
        switch (m_uSubState) {
        case 0:
            switch (m_iCurrentWeapon) {
            case 0:
                PlayAnim(0x971f65a0, 0x100);    // "shakespeare_ranged_attack_aim_center_fire_quill"
                break;
            case 1:
                PlayAnim(0x973735f8, 0x100);    // "shakespeare_ranged_attack_aim_center_fire_skull"
                break;
            }
            m_uSubState = 1;
            break;
        case 1:
            if (m_fInStateTimer > 0.35f) {
                Asura_ClientEntity_PhysicalObject *pxTarget = FindAttractorParent(
                    Asura_ClientEntity_PhysicalObject::s_xList, ConvertMetaGuidToActualGuid(m_uCurrentTargetGuid));
                pxWill->m_bFiringQuill = m_iCurrentWeapon == 0;
                ++s_uAttacksFired;
                pxWill->Fire(*pxTarget->GetCurrentPosition(), 0x48ea81d6);   // fired from "weaponR"
                m_uSubState = 2;
            }
            break;
        case 2:
            if (HasAnimFinished())
                SwitchToState(WSS_WAIT_FOR_A_BIT);
            break;
        }
        break;

    case WSS_WAIT_FOR_A_BIT:
        PlayAnim(0x030899c1, 0x100);    // "shakespeare_idle"
        uCodeAnimFlag = 0x100;
        m_fStayInBehaviourTime -= fTimeslice;
        if (m_fStayInBehaviourTime < 0.0f) {
            m_fStayInBehaviourTime = 0.0f;
            SwitchToState(WSS_SWAP_WEAPON);
        }
        break;

    case WSS_SWAP_WEAPON:   // swap the attack variant when its shots are used up
        if (m_uSubState == 0) {
            uCodeAnimFlag = 0x80;
            switch (m_iCurrentWeapon) {
            case 0:
                if (s_uAttacksFired == 3) {
                    m_iCurrentWeapon = 1;
                    s_uAttacksFired = 0;
                    PlayAnim(0xc9b69c08, 0x100);    // "shakespeare_conceal_quill"
                }
                break;
            case 1:
                if (s_uAttacksFired == 1) {
                    m_iCurrentWeapon = 0;
                    s_uAttacksFired = 0;
                    PlayAnim(0xc9ce6c60, 0x100);    // "shakespeare_conceal_skull"
                }
                break;
            }
            m_uSubState = 1;
        } else {
            SwitchToState(WSS_BACK_TO_GAMESCENE);
        }
        break;

    case WSS_BACK_TO_GAMESCENE:
        uCodeAnimFlag = 0;
        SwitchToState(WSS_UNSET);
        PlayAnim(0, uCodeAnimFlag);
        m_bIsFinished = true;
        break;

    default:
        SwitchToState(WSS_UNSET);
        m_bIsFinished = true;
        break;
    }

    if (pxWill->m_uUseGuid) {
        m_pxBrain->m_uCodeAnimFlags = 0;
        m_pxBrain->m_uCodeAnimFlags |= uCodeAnimFlag;
    }
}

inline void Axon_Project_Behaviour_Shakespeare::SwitchToState(ShakespeareState eState)
{
    m_fInStateTimer = 0.0f;
    m_eState = eState;
    m_uSubState = 0;
}

inline void Axon_Project_Behaviour_Shakespeare::PlayAnim(unsigned int uAnimHash, unsigned int uCodeAnimFlags)
{
    static_cast<Simp_ServerActor_NPC *>(m_pxBrain->m_pxMyServerActor)->m_uAnimToPlay = uAnimHash;
    m_pxBrain->StandStill();
    m_pxBrain->m_uCodeAnimFlags = 0;
    m_iAnimStartTimeout = 10;
    m_pxBrain->m_uCodeAnimFlags |= uCodeAnimFlags;
}

inline bool Axon_Project_Behaviour_Shakespeare::HasAnimFinished()
{
    Asura_AnimationController_Animation *pxAnim =
        m_pxBrain->m_pxMyClientActor->m_xShapeInstance.m_pxAnimation->GetControllerAnimationFromHash(
            static_cast<Simp_ServerActor_NPC *>(m_pxBrain->m_pxMyServerActor)->m_uUseGuid);
    if (!pxAnim) {
        if (--m_iAnimStartTimeout <= 0)
            return true;
    } else if (pxAnim->IsFinished()) {
        return true;
    }
    return false;
}

// Turns a player meta guid into the guid of the active player or buddy that has it.
inline unsigned int Axon_Project_Behaviour_Shakespeare::ConvertMetaGuidToActualGuid(unsigned int uMetaGuid)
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

inline Axon_Knowledge *Axon_Project_Behaviour_Shakespeare::GetTargetKnowledge(unsigned int uMetaGuid)
{
    Axon_Project_Sense_Vision *pxVision = m_pxBrain->m_pxKnowledgeSystem->m_pxProjectVision;
    if (pxVision && uMetaGuid != ASURA_GUID_UNREGISTERED)
        return pxVision->GetThreatKnowledgeOnGuid(ConvertMetaGuidToActualGuid(uMetaGuid));
    return 0;
}

// Closest player within 20 units that Shakespeare can see and is still alive, by meta guid.
inline unsigned int Axon_Project_Behaviour_Shakespeare::GetPlayerTarget()
{
    static const unsigned int uPlayerGuids[4] = {SIMP_GUID_HOMER, SIMP_GUID_MARGE, SIMP_GUID_BART, SIMP_GUID_LISA};
    unsigned int uTarget = 999;
    float fClosestDistance = 20.0f;
    for (int i = 0; i < 4; ++i) {
        Axon_Knowledge *pxKnowledge = GetTargetKnowledge(uPlayerGuids[i]);
        if (pxKnowledge) {
            Simp_ServerEntity_Actor *pxActor = Simp_ServerEntity_Actor::FindEntity(pxKnowledge->m_uSourceGuid);
            if (pxActor && pxKnowledge->m_fDistance < fClosestDistance && pxActor->m_fHealth > 0.01f) {
                fClosestDistance = pxKnowledge->m_fDistance;
                uTarget = uPlayerGuids[i];
            }
        }
    }
    return uTarget;
}
