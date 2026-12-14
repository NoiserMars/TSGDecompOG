// Client Lisa. Sax is a separate anim linked to her model; drawing plays the draw anim. Firing costs breath, plays
// the stun sound for her upgrade level, sends a damage fan in front of her, rumble, particle effect at the sax's
// bell. Put away after a while idle or when a move needs her hands. Hand of Buddha level picks her motion anim.
// Necklace particle effect active while she's visible.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Simp_Lisa_PFXData.h"
#include "Simp_Platform_HUD_IDs.h"
#include "Simp_ClientEntity_Lisa.h"
#include "Simp_Lisa_Message.h"
#include "Simp_Player.h"
#include "Simp_Moves.h"
#include "Simp_Player_Jump_Moves.h"
#include "Simp_Movement_System.h"
#include "Simp_HUD_System.h"
#include "Simp_PlayerUpgrades.h"
#include "Simp_Damage_System.h"
#include "Simp_Rumble_System.h"
#include "Simp_Dialogue_Manager.h"
#include "Simp_ServerEntity_HandOfBuddha.h"
#include "Simp_PFX_ParticleObject.h"
#include "Simp_PFX_Effect.h"
#include "Simp_AnimationAttachment.h"
#include "Simp_OnModelAnimation_System.h"
#include "Asura_AnimationAttachment.h"
#include "Asura_Animation.h"
#include "Asura_AnimationController_Animation.h"
#include "Asura_AnimTable.h"
#include "Asura_PFX_Effect.h"
#include "Asura_Sound_Event_System.h"
#include "Asura_Physics_Object.h"
#include "Asura_Timers.h"
#include "Asura_Message.h"
#include "Axon_System.h"
#include "Simp_Client.h"
#include "Simp_Entity_Classification.h"
#include "Simp_Messages.h"

// Lisa list uses a specialised ctor/dtor.
template <> inline Asura_Hashed_List<Simp_ClientEntity_Lisa>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ClientEntity_Lisa> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ClientEntity_Lisa>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

// The shape instance's animation.
inline Asura_Animation *Asura_Shape_Instance::GetAnimation() { return m_pxAnimation; }

// True if a move plays its own animation (not a secondary one).
static inline bool IsPrimaryAnimMove(const Simp_Move *pxMove)
{
    return pxMove->m_uAnimID && !pxMove->m_bSecondaryAnim;
}

static inline Asura_AnimationController_Animation *FindController(Asura_Animation *pxAnimation, const unsigned int &uHash)
{
    return pxAnimation->GetControllerAnimationFromHash(uHash);
}

// Every client Lisa.
Asura_Hashed_List<Simp_ClientEntity_Lisa> Simp_ClientEntity_Lisa::s_xList;

Simp_ClientEntity_Lisa::Simp_ClientEntity_Lisa()
    : m_uLisaFlags(0), m_fSaxBreath(0.0f), m_eSaxState(SAX_AWAY), m_fSaxIdleTimer(0.0f), m_iSaxSoundHandle(-1),
      m_iSaxRumbleHandle(-1), m_sLastHoBLevel(0), m_sCurrentHoBLevel(0), m_iLisaNecklacePFXID(-1)
{
    Classification = SIMP_ENTITYCLASS_LISA;

    m_pxSaxAnimation = 0;
    m_uSaxAnimHash = 0;
    m_uSaxPlayerAnimHash = 0;

    // The same flag bit the buddy Lisa sets.
    m_uFlags |= 0x80;

    m_pxMovementSystem = new Simp_Movement_System(this);

    SetupDefaultMoves();

    // The jump and flinch moves get Lisa's sound events.
    Simp_Move_StartJump *pxStartJumpMove = (Simp_Move_StartJump *)m_pxMovementSystem->GetMove(0x1b5b7f1a);
    Simp_Move_InAirJump *pxInAirJumpMove = (Simp_Move_InAirJump *)m_pxMovementSystem->GetMove(0xd1f04f3d);
    Simp_Move_LightFlinch *pxLightFlinch = (Simp_Move_LightFlinch *)m_pxMovementSystem->GetMove(0xc6b8b83e);    // "Simp_Move_LightFlinch"
    Simp_Move_MediumFlinch *pxMediumFlinch = (Simp_Move_MediumFlinch *)m_pxMovementSystem->GetMove(0x4bfd272d);    // "Simp_Move_MediumFlinch"
    Simp_Move_HeavyFlinch *pxHeavyFlinch = (Simp_Move_HeavyFlinch *)m_pxMovementSystem->GetMove(0xdf352b2f);    // "Simp_Move_HeavyFlinch"

    pxStartJumpMove->m_pxSoundEvent =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xc10e7f90, false);    // "code_lisa_jump"
    pxInAirJumpMove->m_pxSoundEvent =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xbcaad23b, false);    // "code_lisa_in_air_jump"
    pxLightFlinch->m_pxSoundEvent =
        (Asura_Sound_Event *)Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xc110ee38, false);    // "code_lisa_pain"
    pxMediumFlinch->m_pxSoundEvent =
        (Asura_Sound_Event *)Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xc110ee38, false);    // "code_lisa_pain"
    pxHeavyFlinch->m_pxSoundEvent =
        (Asura_Sound_Event *)Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xc110ee38, false);    // "code_lisa_pain"

    s_xList.AddToList(this);

    m_pxHUD = Simp_HUD_System::RegisterHUD(this);
}

Simp_ClientEntity_Lisa::~Simp_ClientEntity_Lisa()
{
    s_xList.RemoveFromList(this);

    delete m_pxSaxAnimation;

    Asura_Sound_Event_System::Stop(m_iSaxSoundHandle);

    Simp_HUD_System::UnregisterHUD(m_pxHUD);
}

void Simp_ClientEntity_Lisa::Create(const Asura_Message *pxMsg)
{
    (new Simp_ClientEntity_Lisa)->InitialiseFromUpdateMsg(pxMsg);
}

// Client update. The first one places her physics body and creates her necklace effect on the model. While she's
// using the Hand of Buddha, a dialogue request plays her line unless it's a taunt meant for another player.
bool Simp_ClientEntity_Lisa::HandleMessage(const Asura_Message *pxMessage)
{
    switch (pxMessage->m_usMsgID) {
    case ASURA_MSG_CLIENTUPDATE: {
        const Simp_Message_Lisa_ClientUpdate *pxUpdate = (const Simp_Message_Lisa_ClientUpdate *)pxMessage->m_pData;
        if (pxUpdate) {
            pxUpdate->Extract_Lisa(this, pxMessage->GetSentTime());
            ProcessClientUpdate(pxUpdate, pxMessage->GetSentTime(), !m_bDoneInitialUpdate);
            if (!m_bDoneInitialUpdate) {
                m_pxDynamicObject->SetPosition(*GetCurrentPosition());
                m_pxDynamicObject->SetOrientation(*GetCurrentOrientation());

                m_iLisaNecklacePFXID = Simp_PFX_ParticleObject::Create(axLISA_NECKLACE_PFX_POSITIONS, 13, 0xe766e360, 15);    // "LisaPearls2_E"
                Simp_AnimationAttachment_PFX *pxAttachment = new Simp_AnimationAttachment_PFX(m_iLisaNecklacePFXID, true);
                if (pxAttachment->LinkAttachment(m_xShapeInstance.GetAnimation(), 0x6fb5beaa, true)) {    // "lisa_necklace"
                    pxAttachment->SetID(50017);
                } else {
                    m_iLisaNecklacePFXID = -1;
                }

                m_bDoneInitialUpdate = true;
                OnVisibilityChanged();
            }
        }
        return true;
    }
    case SIMP_MSGID_PLAY_DIALOGUE_EVENT: {
        const Simp_MsgData_PlayDialogueEvent *pxRequest = (const Simp_MsgData_PlayDialogueEvent *)pxMessage->m_pData;
        if ((pxRequest->m_uFlags & 1) == 1 && Axon_Project_System::IsEngagedInPlayerCombat())
            return true;
        if (m_bIsUsingHoB) {
            if ((pxRequest->m_uFlags & 2) == 2 && Guid != Simp_Dialogue_Manager::s_uTauntedPlayerGuid)
                return true;
            Simp_Dialogue_Manager::PlayDialogueEvent(pxRequest->m_uDialogueEventHash, 999, false, true);
        } else {
            Simp_ClientEntity_Player::HandleMessage(pxMessage);
        }
        return true;
    }
    }
    return Simp_ClientEntity_Player::HandleMessage(pxMessage);
}

unsigned int Simp_ClientEntity_Lisa::GetTargettingDamageTypes() const
{
    return 9;
}

// The Hand of Buddha poses (levels 1-3) override the motion animations. Otherwise, with the sax out and standing
// still, she holds the sax idle and puts it away after 20s.
void Simp_ClientEntity_Lisa::UpdateMotionAnims()
{
    Asura_AnimationController_Animation *pxCurrAnimController = GetCurrentAnimationController();
    unsigned int uHoBAnim = 143;

    if (m_sCurrentHoBLevel > 0)
        m_sLastHoBLevel = m_sCurrentHoBLevel;

    switch (m_sLastHoBLevel) {
    case 1:
        uHoBAnim = 139;
        break;
    case 2:
        uHoBAnim = 141;
        break;
    case 3:
        uHoBAnim = 143;
        break;
    }

    unsigned int uAnimHash = m_pxAnimTable->GetAnimID(m_uCurrentAnimTablePage, uHoBAnim, 0);
    if (pxCurrAnimController && uAnimHash && uAnimHash != 3507) {
        if (m_sCurrentHoBLevel > 0) {
            if (uAnimHash != pxCurrAnimController->m_uAnimationHash) {
                DetachSax(true);
                PlayAnim(uHoBAnim, 0x400000, 0.2f, false, 16, false, true, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
            } else if (pxCurrAnimController->IsFinished() && !(pxCurrAnimController->m_uFlags & 0x20000)) {
                pxCurrAnimController->ChangeState(Asura_AnimationController_Animation::State(1));
                pxCurrAnimController->ChangeState(Asura_AnimationController_Animation::State(0));
                pxCurrAnimController->SetParametricEndTime(pxCurrAnimController->m_fParametricEndTime);
            }
            return;
        }
        if (uAnimHash == pxCurrAnimController->m_uAnimationHash) {
            if (!(pxCurrAnimController->m_uFlags & 0x20000)) {
                PlayAnim(uHoBAnim + 1, 0x420000, 0.2f, false, 16, true, true, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
                pxCurrAnimController = GetCurrentAnimationController();
                m_sLastHoBLevel = 0;
            }
            if (pxCurrAnimController && !pxCurrAnimController->IsFinished())
                return;
        }
    }

    Simp_Move *pxMove = m_pxMovementSystem->m_pxCurrentMove;
    if ((pxMove && IsPrimaryAnimMove(pxMove)) || m_eSaxState == SAX_AWAY || m_fControlSpeed > 0.0f) {
        Simp_ClientEntity_Player::UpdateMotionAnims();
    } else {
        if (m_xShapeInstance.GetAnimation()) {
            if (m_uFidgetHash) {
                if (!FindController(m_xShapeInstance.GetAnimation(), m_uFidgetHash))
                    m_uFidgetHash = 0;
            }
            if (!m_uFidgetHash)
                PlayAnim(145, 0x410000, 0.1f, false, 16, false, true, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
        }
    }

    pxMove = m_pxMovementSystem->m_pxCurrentMove;
    if (pxMove && IsPrimaryAnimMove(pxMove) && pxMove->m_bPreventWeapon)
        DetachSax(true);

    if (m_pxSaxAnimation) {
        Asura_Animation *pxAnimation = m_xShapeInstance.GetAnimation();
        if (pxAnimation) {
            bool bMeleeIdle = false;
            pxMove = m_pxMovementSystem->m_pxCurrentMove;
            if (pxMove && pxMove->m_uHash == 0x6bf41327)    // "Simp_Move_Melee_Idle"
                bMeleeIdle = true;

            Asura_AnimationController_Animation *pxAnim = pxAnimation->GetControllerAnimationFromHash(m_uSaxPlayerAnimHash);
            if (!pxAnim || pxAnim->IsFinished()) {
                if (m_eSaxState != SAX_AWAY && m_eSaxState != SAX_CONCEAL) {
                    if (m_eSaxState != SAX_IDLE)
                        m_fSaxIdleTimer = 0.0f;
                    m_eSaxState = SAX_IDLE;
                    if (m_fControlSpeed > 0.0f || bMeleeIdle) {
                        unsigned int uIdleHash = m_pxAnimTable->GetAnimID(m_uCurrentAnimTablePage, 151, 0);
                        if (!m_xShapeInstance.GetAnimation()->GetControllerAnimationFromHash(uIdleHash))
                            PlayAnim(151, 0x410000, 0.1f, false, 16, false, false, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
                    }
                } else {
                    DetachSax(true);
                }
            }

            if (m_eSaxState == SAX_IDLE) {
                m_fSaxIdleTimer += Asura_Timers::GetGameTimeSlice();
                if (m_fSaxIdleTimer > 20.0f)
                    DetachSax(false);
            }
        }
    }
}

bool Simp_ClientEntity_Lisa::IsStrafing() const
{
    return Simp_ClientEntity_Player::IsStrafing();
}

// Using the Hand of Buddha she takes no movement or punch commands. Otherwise the owner's sax button drives the sax,
// then the player commands follow.
void Simp_ClientEntity_Lisa::UpdateCommandData()
{
    if (m_bIsUsingHoB) {
        m_xControlDirection.Zero();
        m_bPlayerPunch1Requested = false;
        m_bPlayerPunch2Requested = false;
        m_bPlayerPunch3Requested = false;
        m_bUsingThoughtBubble = false;
        UpdateThoughtBubble();
    } else {
        Simp_Player *pxPlayer = Simp_Player::FindEntity(m_uOwnerGUID);
        if (pxPlayer) {
            const Simp_Player_ControlData *pxControlData = pxPlayer->GetControlData();
            if (pxControlData) {
                HandleSax(pxControlData->m_bSaxStun);
                UpdatePlayerCommandData(false);
            }
        }
    }
}

// Draws the sax when asked and fires it from the idle state; breath refills while the button is up.
void Simp_ClientEntity_Lisa::HandleSax(bool bSaxRequested)
{
    Simp_Move *pxMove = m_pxMovementSystem->m_pxCurrentMove;
    if (pxMove && pxMove->m_bPreventFire)
        bSaxRequested = false;

    if (bSaxRequested) {
        m_fSaxIdleTimer = 0.0f;
        if (m_eSaxState == SAX_AWAY) {
            if (!m_pxSaxAnimation) {
                m_eSaxState = SAX_DRAW;
                m_pxSaxAnimation = new Asura_Animation(0x86c0cec9);    // "saxophone"
                if (m_pxSaxAnimation)
                    m_xShapeInstance.GetAnimation()->LinkAnimation(m_pxSaxAnimation, 0x48ea81d6, false, 50016);    // "weaponR"
                if (m_fControlSpeed <= 0.9f) {
                    Asura_AnimationController_Animation *pxAnim =
                        PlayAnim(146, 0x400000, 0.1f, false, 16, false, true, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
                    if (pxAnim)
                        m_uSaxPlayerAnimHash = m_uFidgetHash = pxAnim->m_uControllerHash;
                }
            }
        } else if (m_eSaxState == SAX_IDLE) {
            unsigned int uStunLevel = Simp_PlayerUpgrades::m_uLisaSaxaphoneStunLevel;
            Asura_Sound_Event_System::Stop(m_iSaxSoundHandle);
            Simp_Rumble_System::StopRumble(m_iSaxRumbleHandle);
            switch (uStunLevel) {
            case 1: {
                const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x306e9b08, false);    // "char_lisa_sax_mid"
                Asura_Sound_Event_System::PlayEvent(pxEvent, &m_iSaxSoundHandle, GetCurrentPosition(), 1.0f);
                break;
            }
            case 2: {
                const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xc7c18041, false);    // "char_lisa_sax_hi"
                Asura_Sound_Event_System::PlayEvent(pxEvent, &m_iSaxSoundHandle, GetCurrentPosition(), 1.0f);
                break;
            }
            }
            m_fSaxBreath -= 15.0f;

            Asura_Vector_3 xSaxPos = *GetCurrentPosition();
            xSaxPos.y += -0.75f;
            Simp_Damage_System::Fan(GetGuid(), xSaxPos, 5.0f, 3.0f, m_fOrientY, 3.1415927f,
                                    uStunLevel > 1 ? 0.1f : 2.0f, SIMP_DAMAGETYPE(3),
                                    (uStunLevel > 1 ? 0x20 : 0) | 2, true, 0, 0, 0, false, 0.0f);

            Asura_AnimationController_Animation *pxAnim =
                PlayAnim(147, 0x400000, 0.1f, false, 1, false, false, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
            if (pxAnim) {
                m_uSaxPlayerAnimHash = pxAnim->m_uControllerHash;
                m_eSaxState = SAX_FIRE;
            }

            Asura_Vector_3 xBellPos;
            Asura_Matrix_3x3 xBellOri;
            if (m_pxSaxAnimation &&
                m_pxSaxAnimation->GetMarkerLocationFromHash(108498, &xBellPos, &xBellOri, true, -1)) {
                unsigned int uEffect = Asura_PFX_Entity_Effect::Create(xBellPos, xBellOri, 0x891af817, 0, 527);    // "lISA_SAX_ATTACK_E"
                Asura_AnimationAttachment_PFX *pxAttachment = new Asura_AnimationAttachment_PFX(uEffect, true);
                pxAttachment->SetStartOnFirstUpdate(true);
                if (pxAttachment->LinkAttachment(m_pxSaxAnimation, 108498, true))
                    pxAttachment->SetID(50074);
            }

            m_iSaxRumbleHandle = Simp_Rumble_System::PlayRumble(SimpRumbleEffect(7), *GetCurrentPosition());
        }
    } else {
        if (m_fSaxBreath < 100.0f) {
            m_fSaxBreath += 100.0f * Asura_Timers::s_fGameTime / 10.0f;
            if (m_fSaxBreath > 100.0f)
                m_fSaxBreath = 100.0f;
        }
    }
}

// Initialises the on-model animation once, remembering whether it succeeded.
void Simp_ClientEntity_Lisa::InitOnModelAnim()
{
    if (!m_bOnModelAnimInitialised)
        m_bOnModelAnimInitialised = Simp_OnModelAnimation_System::InitLisaOnModelAnim(m_xShapeInstance.GetAnimation(),
                                                                                     GetGuid(), &m_pxAnimForOtherCamera);
}

void Simp_ClientEntity_Lisa::UpdateOnModelAnim()
{
    Simp_OnModelAnimation_System::UpdateOnModelAnim(m_xShapeInstance.GetAnimation(), m_uOnModelAnimHash,
                                                    m_pxAnimForOtherCamera, 50015, this);
}

// Links the sax animation to her model and, unless only the attachment is wanted, plays the draw animation while she
// stands still.
void Simp_ClientEntity_Lisa::AttachSax(bool bAttachmentOnly)
{
    if (!m_pxSaxAnimation) {
        m_eSaxState = SAX_DRAW;
        m_pxSaxAnimation = new Asura_Animation(0x86c0cec9);    // "saxophone"
        if (m_pxSaxAnimation)
            m_xShapeInstance.GetAnimation()->LinkAnimation(m_pxSaxAnimation, 0x48ea81d6, false, 50016);    // "weaponR"
        if (!bAttachmentOnly && m_fControlSpeed <= 0.9f) {
            Asura_AnimationController_Animation *pxAnim =
                PlayAnim(146, 0x400000, 0.1f, false, 16, false, true, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
            if (pxAnim)
                m_uSaxPlayerAnimHash = m_uFidgetHash = pxAnim->m_uControllerHash;
        }
    }
}

// Removes the sax idle and fire animations and then either unlinks the sax at once or plays the conceal animation.
void Simp_ClientEntity_Lisa::DetachSax(bool bInstant)
{
    if (m_eSaxState) {
        if (m_eSaxState != SAX_CONCEAL) {
            Asura_Animation *pxAnimation = m_xShapeInstance.GetAnimation();
            if (pxAnimation) {
                unsigned int uIdleHash = m_pxAnimTable->GetAnimID(m_uCurrentAnimTablePage, 151, 0);
                if (pxAnimation->GetControllerAnimationFromHash(uIdleHash))
                    m_xShapeInstance.GetAnimation()->DestroyController(uIdleHash);
                unsigned int uFireHash = m_pxAnimTable->GetAnimID(m_uCurrentAnimTablePage, 147, 0);
                if (m_xShapeInstance.GetAnimation()->GetControllerAnimationFromHash(uFireHash))
                    m_xShapeInstance.GetAnimation()->DestroyController(uFireHash);
            }
        }
        if (bInstant) {
            m_eSaxState = SAX_AWAY;
            if (m_pxSaxAnimation) {
                m_xShapeInstance.GetAnimation()->UnlinkAnimation(m_pxSaxAnimation);
                delete m_pxSaxAnimation;
                m_pxSaxAnimation = 0;
            }
        } else if (m_pxSaxAnimation && m_eSaxState != SAX_CONCEAL) {
            m_eSaxState = SAX_CONCEAL;
            if (m_fControlSpeed <= 0.9f) {
                Asura_AnimationController_Animation *pxAnim =
                    PlayAnim(148, 0x400000, 0.1f, false, 16, false, true, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
                if (pxAnim)
                    m_uSaxPlayerAnimHash = m_uFidgetHash = pxAnim->m_uControllerHash;
            }
        }
    }
}

// Radial attack's four particle trails, one at each of her radial markers.
void Simp_ClientEntity_Lisa::FireRadialPFX()
{
    Asura_Animation *pxAnimation = m_xShapeInstance.GetAnimation();
    if (pxAnimation) {
        Asura_AnimationAttachment_PFX *pxAttachment = new Asura_AnimationAttachment_PFX(0x311ed29a, (unsigned short)15);    // "lISA_Radial_ATTACK_E"
        if (pxAttachment->LinkAttachment(pxAnimation, 0x24ff5bf4, true))    // "saxSpin_01"
            pxAttachment->SetID(50062);
        pxAttachment = new Asura_AnimationAttachment_PFX(0x311ed29a, (unsigned short)15);    // "lISA_Radial_ATTACK_E"
        if (pxAttachment->LinkAttachment(pxAnimation, 0x24ff5bf5, true))    // "saxSpin_02"
            pxAttachment->SetID(50063);
        pxAttachment = new Asura_AnimationAttachment_PFX(0x311ed29a, (unsigned short)15);    // "lISA_Radial_ATTACK_E"
        if (pxAttachment->LinkAttachment(pxAnimation, 0x24ff5bf6, true))    // "saxSpin_03"
            pxAttachment->SetID(50064);
        pxAttachment = new Asura_AnimationAttachment_PFX(0x311ed29a, (unsigned short)15);    // "lISA_Radial_ATTACK_E"
        if (pxAttachment->LinkAttachment(pxAnimation, 0x24ff5bf7, true))    // "saxSpin_04"
            pxAttachment->SetID(50065);
    }
}

// The necklace effect is active while Lisa is visible. Hiding her puts the sax away.
void Simp_ClientEntity_Lisa::OnVisibilityChanged()
{
    if (m_iLisaNecklacePFXID != -1) {
        Simp_PFX_Effect *pxEffect = (Simp_PFX_Effect *)Asura_PFX_System::s_xHandler.GetEffect(m_iLisaNecklacePFXID);
        if (pxEffect)
            pxEffect->m_bActive = !IsInvisible();
    }
    if (IsInvisible())
        DetachSax(true);

    Simp_ClientEntity_Player::OnVisibilityChanged();
}

bool Simp_ClientEntity_Lisa::CanSwitch() const
{
    if (Simp_ServerEntity_HandOfBuddha::s_bAnyHoBActive)
        return false;
    return Simp_ClientEntity_Player::CanSwitch();
}

unsigned int Simp_ClientEntity_Lisa::GetImmunityPFX()
{
    return 0x4a7f5643;    // "Gen_InvincibilityS_E"
}
