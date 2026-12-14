// Selmatty boss. Forced target (guid + time; a player meta guid when m_bTargetIsPlayer): turn to it, attack
// anim, fire twice (markers 0x37284a12 / 0xf9c2e68c), wait out the forced time, back to the gamescene. No forced
// target: closest hostile actor in front of her. Negative forced time lays an egg.
// Anims run as code animations (flag 0x100 while playing, 0x80 while turning/firing). A finished behaviour keeps
// flag 0x100.
#include "Asura_MemoryManagement_System.h"
#include "Axon_Project_Behaviour_Selmatty.h"
#include "Axon_Project_Brain.h"
#include "Axon_Project_Tactical_System.h"
#include "Axon_Project_Messages.h"
#include "Simp_ServerActor_Selmatty.h"
#include "Simp_ServerEntity_Player.h"
#include "Simp_ServerActor_NPC.h"
#include "Simp_ClientEntity_ActorViews.h"
#include "Simp_ClientEntity_DestructibleObject.h"
#include "Asura_ClientEntity_PhysicalObject.h"
#include "Asura_Attractor_EntityViews.h"
#include "Asura_HashedList.h"
#include "Asura_Matrix_3x3.h"
#include "Asura_Network.h"
#include "Asura_Message.h"
#include "Simp_Client.h"
#include "Simp_Dialogue_Manager.h"
#include "Asura_Random.h"
#include "Simp_Entity_Classification.h"
#include "Simp_Messages.h"
#include "Asura_Guid.h"
#include "Simp_GUIDs.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Axon_Project_Behaviour_Selmatty::Axon_Project_Behaviour_Selmatty(Axon_Project_Brain *pxBrain)
    : Axon_Project_Behaviour(pxBrain, 1018), m_eState(SMS_UNSET), m_uSubState(0), m_fInStateTimer(0.0f),
      m_uForcedTargetGuid(ASURA_GUID_UNREGISTERED), m_fForcedTargetTime(0.0f), m_bTargetIsPlayer(false)
{
}

Axon_Project_Behaviour_Selmatty::~Axon_Project_Behaviour_Selmatty()
{
}

// Takes the forced target and its time from the create message.
bool Axon_Project_Behaviour_Selmatty::HandleMessage(const Asura_Message *pxMessage)
{
    switch (pxMessage->m_usMsgID) {
    case SIMP_MSGID_CREATE_BEHAVIOUR_WITHGUID: {
        const Axon_Msg_Create_Behaviour_WithGuid *pxData = (const Axon_Msg_Create_Behaviour_WithGuid *)pxMessage->m_pData;
        if (pxData) {
            m_uForcedTargetGuid = pxData->m_uGuid;
            m_fForcedTargetTime = pxData->m_fTime;
        }
        return true;
    }
    }
    return false;
}

bool Axon_Project_Behaviour_Selmatty::Activate()
{
    return true;
}

void Axon_Project_Behaviour_Selmatty::Deactivate()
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

void Axon_Project_Behaviour_Selmatty::PerFrameUpdate(const float fTimeslice)
{
    // A finished behaviour still keeps the code-anim flag 0x100.
    if (m_bIsFinished) {
        m_pxBrain->m_uCodeAnimFlags |= 0x100;
        return;
    }

    m_fInStateTimer += fTimeslice;

    Simp_ServerActor_Selmatty *pxSel = static_cast<Simp_ServerActor_Selmatty *>(m_pxBrain->m_pxMyServerActor);
    Asura_ClientEntity_PhysicalObject *pxTarget = 0;
    if (m_uForcedTargetGuid != ASURA_GUID_UNREGISTERED) {
        if (m_bTargetIsPlayer)
            pxTarget = FindAttractorParent(Asura_ClientEntity_PhysicalObject::s_xList,
                                           ConvertMetaGuidToActualGuid(m_uForcedTargetGuid));
        else
            pxTarget = FindAttractorParent(Asura_ClientEntity_PhysicalObject::s_xList, m_uForcedTargetGuid);
    }

    unsigned int uCodeAnimFlag = 0;

    switch (m_eState) {
    case SMS_UNSET:
        PlayAnim(0x8493a5ff, 0x100);    // "selmatty_fly"
        uCodeAnimFlag = 0x100;
        if (m_fForcedTargetTime < 0.0f) {
            SwitchToState(SMS_LAY_AN_EGG);
            break;
        }
        if (m_uForcedTargetGuid != ASURA_GUID_UNREGISTERED) {
            if (!pxTarget) {
                SwitchToState(SMS_LOOK_AROUND);
                break;
            }
            // A damaged destructible target makes Selmatty wait.
            if (pxTarget->GetClassification() == SIMP_ENTITYCLASS_DESTRUCTIBLEOBJECT) {
                Simp_ClientEntity_DestructibleObject *pxDestructible =
                    FindAttractorParent(Simp_ClientEntity_DestructibleObject::s_xList, m_uForcedTargetGuid);
                if (pxDestructible) {
                    float fInitialHealth = pxDestructible->m_fInitialHealth;
                    if (pxDestructible->m_fHealth < fInitialHealth) {
                        SwitchToState(SMS_WAIT_FOR_A_BIT);
                        break;
                    }
                }
            }
            m_bTargetIsPlayer = false;
            SwitchToState(SMS_FLAME_TARGET_START);
            break;
        }
        SwitchToState(SMS_LOOK_AROUND);
        break;

    case SMS_FLAME_TARGET_START:
        uCodeAnimFlag = 0x100;
        if (pxTarget) {
            Asura_Vector_3 xDelta = *pxTarget->GetCurrentPosition() - *pxSel->GetPosition();
            xDelta.Normalise();
            m_pxBrain->m_pxTacticalSystem->RotateToDirection(xDelta, fTimeslice, 0.5f);
            PlayAnim(0x42582997, 0x100);    // "selmatty_bothheads_fire"
            uCodeAnimFlag = 0x80;
            SwitchToState(SMS_FLAME_TARGET_FIRE1);
            // The target's mob member reacts.
            Simp_ServerEntity_Actor *pxActor = FindAttractorParent(Simp_ServerActor_NPC::s_xMob, pxTarget->GetGuid());
            if (pxActor) {
                pxActor->PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_SELMATTY_READY_4_ATTACK);
            }
        } else {
            SwitchToState(SMS_BACK_TO_GAMESCENE);
        }
        break;

    case SMS_FLAME_TARGET_FIRE1:
        uCodeAnimFlag = 0x80;
        if (pxTarget) {
            if (m_fInStateTimer >= 1.0f) {
                pxSel->Fire(*pxTarget->GetCurrentPosition(), 0x37284a12);    // "r_shoot"
                SwitchToState(SMS_FLAME_TARGET_FIRE2);
            }
        } else {
            SwitchToState(SMS_BACK_TO_GAMESCENE);
        }
        break;

    case SMS_FLAME_TARGET_FIRE2:
        uCodeAnimFlag = 0x80;
        if (pxTarget) {
            if (m_fInStateTimer >= 0.15f) {
                pxSel->Fire(*pxTarget->GetCurrentPosition(), 0xf9c2e68c);    // "l_shoot"
                SwitchToState(SMS_FLAME_TARGET_WAIT);
                // A non-player actor target makes Homer or Marge (2010 / 2013) shout.
                Simp_ServerEntity_Actor *pxActor = Simp_ServerEntity_Actor::FindEntity(pxTarget->GetGuid());
                if (!m_bTargetIsPlayer && pxActor) {
                    int iCharacter = Asura_Random::GetInt(0, 1);
                    unsigned int uDialogueHash =
                        iCharacter ? Simp_Dialogue_Manager::FindDialogueEventHashForCharacterAction("Homer",
                                                                                                 "selmatty_start_attack")
                                   : Simp_Dialogue_Manager::FindDialogueEventHashForCharacterAction("Marge",
                                                                                                 "selmatty_start_attack");
                    if (uDialogueHash) {
                        Asura_Message *pxDialogueMsg =
                            Asura_Network::CreateMessage(SIMP_MSGID_PLAY_DIALOGUE_EVENT, sizeof(Simp_MsgData_PlayDialogueEvent), 0, 0);
                        if (!pxDialogueMsg)
                            return;
                        ((Simp_MsgData_PlayDialogueEvent *)pxDialogueMsg->m_pData)->m_uDialogueEventHash = uDialogueHash;
                        if (m_pxBrain->m_pxMyServerActor) {
                            pxDialogueMsg->From = m_pxBrain->m_pxMyServerActor->GetGuid();
                            if (iCharacter) pxDialogueMsg->To = SIMP_GUID_HOMER; else pxDialogueMsg->To = SIMP_GUID_MARGE;
                            Asura_Network::Send(pxDialogueMsg, true, true);
                        }
                    }
                }
            }
        } else {
            SwitchToState(SMS_BACK_TO_GAMESCENE);
        }
        break;

    case SMS_FLAME_TARGET_WAIT:
        uCodeAnimFlag = 0x80;
        // NOTE: the threshold is one step above 0.517, as in the original.
        if (m_fInStateTimer > 0.5170001f) {
            PlayAnim(0x8493a5ff, 0x100);   // "selmatty_fly"
            uCodeAnimFlag = 0x100;
        }
        m_fForcedTargetTime -= fTimeslice;
        if (m_fForcedTargetTime < 0.0f) {
            m_fForcedTargetTime = 0.0f;
            SwitchToState(SMS_BACK_TO_GAMESCENE);
        }
        break;

    case SMS_LOOK_AROUND: {
        uCodeAnimFlag = 0x100;
        m_uForcedTargetGuid = GetPlayerTarget();
        Simp_ServerEntity_Actor *pxActor = FindAttractorParent(Simp_ServerActor_NPC::s_xMob, m_uForcedTargetGuid);
        if (pxActor) {
            pxActor->PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_SELMATTY_MOVING_2_HOBBITS);
        }
        if (m_uForcedTargetGuid != ASURA_GUID_UNREGISTERED) {
            SwitchToState(SMS_FLAME_TARGET_START);
        } else {
            SwitchToState(SMS_BACK_TO_GAMESCENE);
        }
        break;
    }

    case SMS_WAIT_FOR_A_BIT:
        uCodeAnimFlag = 0x100;
        m_fForcedTargetTime -= fTimeslice;
        if (m_fForcedTargetTime < 0.0f) {
            m_fForcedTargetTime = 0.0f;
            SwitchToState(SMS_BACK_TO_GAMESCENE);
        }
        break;

    // Lays the egg in three sub-states.
    case SMS_LAY_AN_EGG:
        switch (m_uSubState) {
        case 0:
            PlayAnim(0x42582997, 0x100);    // "selmatty_bothheads_fire"
            uCodeAnimFlag = 0x80;
            m_uSubState = 1;
            break;
        case 1:
            uCodeAnimFlag = 0x80;
            if (m_fInStateTimer >= 0.067f) {
                PlayAnim(0, 0);
                uCodeAnimFlag = 0x80;
                m_uSubState = 2;
            }
            break;
        case 2:
            if (m_fInStateTimer >= 2.0f) {
                m_fForcedTargetTime = -m_fForcedTargetTime;
                SwitchToState(SMS_BACK_TO_GAMESCENE);
            }
            break;
        default:
            SwitchToState(SMS_UNSET);
            break;
        }
        break;

    // NOTE: the finished flag is set before the idle animation is requested, as in the original.
    case SMS_BACK_TO_GAMESCENE:
        SwitchToState(SMS_UNSET);
        m_bIsFinished = true;
        PlayAnim(0x8493a5ff, 0x100);    // "selmatty_fly"
        uCodeAnimFlag = 0x100;
        break;

    default:
        SwitchToState(SMS_UNSET);
        m_bIsFinished = true;
        break;
    }

    if (pxSel->m_uUseGuid) {
        m_pxBrain->m_uCodeAnimFlags |= uCodeAnimFlag;
    }
}

// The ctor's values, with both behaviour flags cleared.
void Axon_Project_Behaviour_Selmatty::ResetState()
{
    m_eState = SMS_UNSET;
    m_uSubState = 0;
    m_fInStateTimer = 0.0f;
    m_uForcedTargetGuid = ASURA_GUID_UNREGISTERED;
    m_fForcedTargetTime = 0.0f;
    m_bTargetIsPlayer = false;
    m_bIsFinished = false;
    m_bIsInError = false;
}

// Helpers inlined into PerFrameUpdate, same as in the Shakespeare behaviour (PlayAnim w/o the start timeout).
inline void Axon_Project_Behaviour_Selmatty::SwitchToState(SelmattyState eState)
{
    m_fInStateTimer = 0.0f;
    m_eState = eState;
    m_uSubState = 0;
}

inline void Axon_Project_Behaviour_Selmatty::PlayAnim(unsigned int uAnimHash, unsigned int uCodeAnimFlags)
{
    static_cast<Simp_ServerActor_NPC *>(m_pxBrain->m_pxMyServerActor)->m_uAnimToPlay = uAnimHash;
    m_pxBrain->StandStill();
    m_pxBrain->m_uCodeAnimFlags = 0;
    m_pxBrain->m_uCodeAnimFlags |= uCodeAnimFlags;
}

inline unsigned int Axon_Project_Behaviour_Selmatty::ConvertMetaGuidToActualGuid(unsigned int uMetaGuid)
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

// The closest active, living, hostile actor within 15 units of the point 15 units in front of Selmatty.
unsigned int Axon_Project_Behaviour_Selmatty::GetPlayerTarget()
{
    Simp_ServerActor_Selmatty *pxSel = static_cast<Simp_ServerActor_Selmatty *>(m_pxBrain->m_pxMyServerActor);
    Asura_Vector_3 xDirection = Asura_Vector_3(0.0f, 0.0f, 1.0f) * *pxSel->GetOrientation();
    Asura_Vector_3 xCentre = *pxSel->GetPosition() + xDirection * 15.0f;

    unsigned int uBestTarget = 999;
    float fBestDist = 225.0f;

    for (Asura_Hashed_List_It<Simp_ServerEntity_Actor> xIt(&Simp_ServerEntity_Actor::s_xList); !xIt.Done(); xIt.Next()) {
        Simp_ServerEntity_Actor *pxActor = xIt.GetCurrent();
        if (pxActor && pxActor->IsActive() && !pxActor->IsDead() && !pxActor->IsDestroyed()) {
            bool bCheckAllegiance = pxSel && pxActor;
            bool bHostile = bCheckAllegiance ? pxSel->IsHostileTowards(pxActor->m_eAllegiance) : true;
            if (bHostile) {
                Asura_Vector_3 xDelta = *pxActor->GetPosition() - xCentre;
                if (xDelta.MagnitudeSquared() < fBestDist) {
                    fBestDist = xDelta.MagnitudeSquared();
                    uBestTarget = pxActor->GetGuid();
                }
            }
        }
    }
    return uBestTarget;
}
