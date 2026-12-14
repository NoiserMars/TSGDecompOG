// AI buddy Bart, client side. Buddy move set (flinch moves share one sound event, jump has its own).
// Slingshot is an anim linked to his model: code animation flag 0x2000 draws it, the server's ranged-attack
// request keeps it raised (fires when the actor's fire flag is set), put away after 5s with no request or when
// Bart goes invisible. With no move running, code animation flags play his attack anims (the slingshot ones while
// it's out), else random fidgets.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Simp_ClientActor_BuddyBart.h"
#include "Simp_NPC_Moves.h"
#include "Simp_ServerActor_NPC.h"
#include "Simp_PlayerUpgrades.h"
#include "Asura_Sound_Event_System.h"
#include "Asura_Animation.h"
#include "Asura_AnimationBlend.h"
#include "Asura_AnimationController_Animation.h"
#include "Asura_AnimTable.h"
#include "Asura_PFX_Effect.h"
#include "Asura_Matrix_3x3.h"
#include "Asura_Network.h"
#include "Asura_Random.h"
#include "Asura_Timers.h"
#include "Simp_Entity_Classification.h"
#include "Simp_Messages.h"

// The buddy list uses a specialised ctor and dtor.
template <> inline Asura_Hashed_List<Simp_ClientActor_BuddyBart>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ClientActor_BuddyBart> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ClientActor_BuddyBart>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}
Asura_Hashed_List<Simp_ClientActor_BuddyBart> Simp_ClientActor_BuddyBart::s_xList;

Simp_ClientActor_BuddyBart::Simp_ClientActor_BuddyBart()
    : m_eSlingshotState(SLINGSHOT_AWAY), m_fSlingshotIdleTimer(0.0f), m_pxSlingshotAnimation(0), m_uSlingshotAnimHash(0)
{
    Classification = SIMP_ENTITYCLASS_NPC;

    m_uCurrentAnimTablePage = 0;

    m_bClientControlsShapeSkinAndAnim = true;

    SetupBuddyMoves();

    // Flinch and jump moves the actor set up.
    Simp_Move_LightFlinch *pxLightFlinch = (Simp_Move_LightFlinch *)m_pxMovementSystem->GetMove(0xc6b8b83e);    // "Simp_Move_LightFlinch"
    Simp_Move_MediumFlinch *pxMediumFlinch = (Simp_Move_MediumFlinch *)m_pxMovementSystem->GetMove(0x4bfd272d);    // "Simp_Move_MediumFlinch"
    Simp_Move_HeavyFlinch *pxHeavyFlinch = (Simp_Move_HeavyFlinch *)m_pxMovementSystem->GetMove(0xdf352b2f);    // "Simp_Move_HeavyFlinch"
    Simp_NPC_Move_Jump *pxStartJumpMove = (Simp_NPC_Move_Jump *)m_pxMovementSystem->GetMove(0xe4fed4b8);    // "Simp_NPC_Move_Jump"

    // NOTE: the sound-event lookup returns a const pointer, so the stores cast.
    pxLightFlinch->m_pxSoundEvent =
        (Asura_Sound_Event *)Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xa2e109c2, false);    // "code_bart_pain"
    pxMediumFlinch->m_pxSoundEvent =
        (Asura_Sound_Event *)Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xa2e109c2, false);    // "code_bart_pain"
    pxHeavyFlinch->m_pxSoundEvent =
        (Asura_Sound_Event *)Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xa2e109c2, false);    // "code_bart_pain"
    pxStartJumpMove->m_pxSoundEvent =
        (Asura_Sound_Event *)Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xa2de9b1a, false);    // "code_bart_jump"

    s_xList.AddToList(this);
    ((Asura_Entity_Client *)this)->AddToUpdateableList();
}

Simp_ClientActor_BuddyBart::~Simp_ClientActor_BuddyBart()
{
    delete m_pxSlingshotAnimation;

    s_xList.RemoveFromList(this);

    ((Asura_Entity_Client *)this)->RemoveFromUpdateableList(false);
}

// Always a buddy when the flag is set, otherwise whatever the actor says.
bool Simp_ClientActor_BuddyBart::IsBuddy(bool bCheck) const
{
    if (bCheck) return true;
    return Simp_ClientEntity_Actor::IsBuddy(bCheck);
}

// Slingshot gets updated while no move runs.
void Simp_ClientActor_BuddyBart::Update()
{
    Simp_ClientEntity_Actor::Update();

    UpdateBartFireSlingshotSound(true);

    if (!m_pxMovementSystem->m_pxCurrentMove)
        UpdateSlingshotState();
}

// Controller animation playing a hash on an animation.
static inline Asura_AnimationController_Animation *FindController(Asura_Animation *pxAnimation, const unsigned int &uHash)
{
    return pxAnimation->GetControllerAnimationFromHash(uHash);
}

// Plays the animations for the code animation flags while no move or gamescene sequence runs. With no flag (or
// flag 2) and the slingshot away, picks a random fidget once the fidget timer has run long enough.
void Simp_ClientActor_BuddyBart::UpdateCodeAnimFlagEvents()
{
    unsigned int uCodeAnimFlags = m_uCodeAnimFlags;
    if (PlayingGamesceneAnimSequence())
        return;
    if (!m_pxMovementSystem || m_pxMovementSystem->m_pxCurrentMove)
        return;

    if (uCodeAnimFlags & 4) {
        ResetIdleFidgetVars();
        if (m_pxSlingshotAnimation)
            PlayAnim(180, 0x410000, 0.2f, false, 16, false, true, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
        else
            PlayAnim(12, 0x410000, 0.2f, false, 16, false, true, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
    } else if (uCodeAnimFlags & 8) {
        ResetIdleFidgetVars();
        PlayAnim(11, 0x410000, 0.2f, false, 16, false, true, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
    } else if ((uCodeAnimFlags & 1) || (uCodeAnimFlags & 0x2000)) {
        ResetIdleFidgetVars();
        if (!m_pxSlingshotAnimation)
            PlayAnim(29, 0x410000, 0.2f, false, 16, false, true, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
    } else if (((uCodeAnimFlags & 2) || !uCodeAnimFlags) && !m_pxSlingshotAnimation) {
        unsigned int uFidgetAnim = 0;
        m_fFidgetTimer += Asura_Timers::GetGameTimeSlice();
        if (m_fFidgetTimer > s_fMinFidgetTime &&
            Asura_Random::GetFloat(0.0f, 1.0f) > s_fMinFidgetTime / m_fFidgetTimer) {
            m_fFidgetTimer = 0.0f;
            int iTries = 0;
            do {
                ++iTries;
                uFidgetAnim = Asura_Random::GetInt(1, 10);
                m_uFidgetHash = m_pxAnimTable->GetAnimID(m_uCurrentAnimTablePage, uFidgetAnim, 0);
            } while (iTries < 20 && (!m_uFidgetHash || m_uFidgetHash == 3507));
        }
        if (!uFidgetAnim) {
            if (m_uFidgetHash) {
            bool bFidgetFinished = false;
            Asura_Animation *pxAnimation = m_xShapeInstance.m_pxAnimation;
            if (pxAnimation) {
                Asura_AnimationController_Animation *pxFidget = FindController(pxAnimation, m_uFidgetHash);
                if (pxFidget && pxFidget->IsFinished())
                    bFidgetFinished = true;
            } else {
                bFidgetFinished = true;
            }
            if (bFidgetFinished) {
                m_uFidgetHash = 0;
                PlayAnim(uFidgetAnim, 0x410000, 0.2f, false, 16, false, true, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
            }
            } else {
                PlayAnim(uFidgetAnim, 0x410000, 0.2f, false, 16, false, true, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
            }
        } else {
            PlayAnim(uFidgetAnim, 0x400000, 0.2f, false, 16, false, true, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
        }
    }
}

// Creates the slingshot animation (the upgraded one from slingshot level 2), links it to Bart's model, starts its
// draw animation and hands the server NPC the slingshot as its ranged weapon.
void Simp_ClientActor_BuddyBart::AttachSlingshot()
{
    if (!m_pxSlingshotAnimation) {
        m_eSlingshotState = SLINGSHOT_DRAW;
        unsigned int uSlingshotHash = 0xe1c17d63;    // "slingshot"
        if (Simp_PlayerUpgrades::m_uBartSlingshotLevel > 1)
            uSlingshotHash = 0x7757bc56;    // "Slingshot_2"; "slingshot_2"
        Simp_ServerActor_NPC *pxNPC = Simp_ServerActor_NPC::FindEntity(Guid);
        if (pxNPC)
            pxNPC->m_uRangedWeapon = uSlingshotHash;
        m_pxSlingshotAnimation = new Asura_Animation(uSlingshotHash);
        if (m_pxSlingshotAnimation) {
            m_xShapeInstance.m_pxAnimation->LinkAnimation(m_pxSlingshotAnimation, 0xd0cdc21c, false, 50011);    // "weapon"
            Asura_AnimationController_Animation *pxAnim = m_pxSlingshotAnimation->CreateControllerAnimation(
                0xafe4ea0, 9, 16, 0xafe4ea0, new Asura_AnimationBlend_AnimatedTween(0.2f, false), 0);
            if (pxAnim && pxAnim->ChangeState(Asura_AnimationController_Animation::PLAYING))
                m_uSlingshotAnimHash = 0xafe4ea0;
        }
    }
}

// Takes the slingshot from the server NPC. At once: unlinks and deletes the animation. Otherwise: starts the conceal
// animation, and the state machine detaches it once that finishes.
void Simp_ClientActor_BuddyBart::DetachSlingshot(bool bImmediately)
{
    Simp_ServerActor_NPC *pxNPC = Simp_ServerActor_NPC::FindEntity(Guid);
    if (pxNPC)
        pxNPC->m_uRangedWeapon = 0;
    if (bImmediately) {
        if (m_eSlingshotState != SLINGSHOT_AWAY) {
            Asura_Animation *pxAnim = m_pxSlingshotAnimation;
            m_eSlingshotState = SLINGSHOT_AWAY;
            if (pxAnim) {
                m_xShapeInstance.m_pxAnimation->UnlinkAnimation(pxAnim);
                delete m_pxSlingshotAnimation;
                m_pxSlingshotAnimation = 0;
            }
        }
    } else if (m_pxSlingshotAnimation && m_eSlingshotState != SLINGSHOT_CONCEAL) {
        m_eSlingshotState = SLINGSHOT_CONCEAL;
        Asura_AnimationController_Animation *pxAnim = m_pxSlingshotAnimation->CreateControllerAnimation(
            0x16aa89b3, 9, 16, 0x16aa89b3, new Asura_AnimationBlend_AnimatedTween(0.2f, false), 0);    // "Slingshot_conceal"
        if (pxAnim && pxAnim->ChangeState(Asura_AnimationController_Animation::PLAYING))
            m_uSlingshotAnimHash = 0x16aa89b3;    // "Slingshot_conceal"
    }
}

// Steps the slingshot through its states each time its current animation finishes.
void Simp_ClientActor_BuddyBart::UpdateSlingshotState()
{
    unsigned int uCodeAnimFlags = m_uCodeAnimFlags;
    Asura_AnimationController_Animation *pxCurrentAnim =
        m_pxSlingshotAnimation ? m_pxSlingshotAnimation->GetControllerAnimationFromHash(m_uSlingshotAnimHash) : 0;
    if (pxCurrentAnim && !pxCurrentAnim->IsFinished())
        return;

    if (m_eSlingshotState == SLINGSHOT_IDLE && m_bRangedFireRequested) {
        m_eSlingshotState = SLINGSHOT_FIRE;
        PlayAnim(175, 0, 0.2f, false, 16, false, true, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
    }

    switch (m_eSlingshotState) {
    default:
        if (uCodeAnimFlags & 0x2000) {
            PlayAnim(174, 0, 0.2f, false, 16, false, true, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
            AttachSlingshot();
            m_eSlingshotState = SLINGSHOT_DRAW;
        }
        break;
    case SLINGSHOT_IDLE: {
        bool bRangedAttackRequested = false;
        Simp_ServerActor_NPC *pxNPC = Simp_ServerActor_NPC::FindEntity(Guid);
        if (pxNPC)
            bRangedAttackRequested = pxNPC->m_bMobRangedAttackRequested;
        m_fSlingshotIdleTimer += Asura_Timers::GetGameTimeSlice();
        if (m_fSlingshotIdleTimer > 5.0f || (uCodeAnimFlags & 1) || !bRangedAttackRequested) {
            DetachSlingshot(false);
            PlayAnim(176, 0, 0.2f, false, 16, false, true, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
        } else if (!m_pxSlingshotAnimation->GetControllerAnimationFromHash(0x5abc69)) {
            Asura_AnimationController_Animation *pxAnim = m_pxSlingshotAnimation->CreateControllerAnimation(
                0x5abc69, 9, 16, 0x5abc69, new Asura_AnimationBlend_AnimatedTween(0.2f, false), 0);
            if (pxAnim && pxAnim->ChangeState(Asura_AnimationController_Animation::PLAYING))
                m_uSlingshotAnimHash = pxAnim->m_uAnimationHash;
        }
        break;
    }
    case SLINGSHOT_DRAW:
    case SLINGSHOT_FIRE: {
        m_eSlingshotState = SLINGSHOT_TOIDLE;
        m_fSlingshotIdleTimer = 0.0f;
        Asura_Message *pxMessage = Asura_Network::CreateMessage(SIMP_MSGID_ANIM_EVENT, sizeof(unsigned int), 0, 0);
        if (pxMessage) {
            if (pxMessage->m_pData)
                *(unsigned int *)pxMessage->m_pData = 32;
            pxMessage->To = Guid;
            pxMessage->From = Guid;
            Asura_Network::Send(pxMessage, true, true);
        }
        if (!m_pxSlingshotAnimation->GetControllerAnimationFromHash(0xaff1792)) {
            Asura_AnimationController_Animation *pxAnim = m_pxSlingshotAnimation->CreateControllerAnimation(
                0xaff1792, 9, 16, 0xaff1792, new Asura_AnimationBlend_AnimatedTween(0.2f, false), 0);
            if (pxAnim && pxAnim->ChangeState(Asura_AnimationController_Animation::PLAYING))
                m_uSlingshotAnimHash = pxAnim->m_uAnimationHash;
        }
        Asura_Vector_3 xPosition;
        Asura_Matrix_3x3 xOrientation;
        if (m_xShapeInstance.m_pxAnimation->GetMarkerLocationFromHash(0x1a7d2, &xPosition, &xOrientation, true, -1) == true)
            Asura_PFX_Entity_Effect::Create(xPosition, xOrientation, 0xacbb0fa6, 0, 15);    // "Gen_Muzzleflash_E"
        break;
    }
    case SLINGSHOT_CONCEAL:
        DetachSlingshot(true);
        break;
    case SLINGSHOT_TOIDLE:
        PlayAnim(173, 0, 0.2f, false, 16, false, true, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
        m_eSlingshotState = SLINGSHOT_IDLE;
        break;
    }
}

// Slingshot is put away at once while Bart is invisible.
void Simp_ClientActor_BuddyBart::OnVisibilityChanged()
{
    if (m_ucInvisibleFlags)
        DetachSlingshot(true);

    Simp_ClientEntity_Actor::OnVisibilityChanged();
}
