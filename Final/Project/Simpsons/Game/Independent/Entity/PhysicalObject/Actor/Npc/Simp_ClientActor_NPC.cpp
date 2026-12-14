// Client NPC. Plays the anims the server asks for. Weapon (club, gun, pitchfork, rock, hammer or saw) is an anim
// linked to its model, drawn/put away when its mob or the server says so. Effects for a stunned NPC and for the
// burning weapons. All client NPCs kept in a list.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"

// One of these per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Simp_ClientActor_NPC.h"
#include "Simp_ClientActor_BuddyBart.h"
#include "Simp_ClientActor_BuddyHomer.h"
#include "Simp_ClientActor_BuddyLisa.h"
#include "Simp_ClientActor_BuddyMarge.h"
#include "Simp_ClientActor_Bender.h"
#include "Simp_ServerActor_NPC.h"
#include "Simp_ClientEntity_UsableObject.h"
#include "Simp_Movement_System.h"
#include "Simp_Moves.h"
#include "Simp_NPC_Moves.h"
#include "Simp_Message_NPC.h"
#include "Simp_AnimationAttachment.h"
#include "Asura_AnimationAttachment.h"
#include "Asura_Animation.h"
#include "Asura_AnimationController_Animation.h"
#include "Asura_AnimTable.h"
#include "Asura_Hierarchy_Tween.h"
#include "Asura_Hierarchy_Skin.h"
#include "Asura_Blueprint.h"
#include "Asura_Blueprint_System.h"
#include "Asura_Sound_Event_Storage.h"
#include "Asura_Network.h"
#include "Asura_Message.h"
#include "Asura_Random.h"
#include "Asura_Timers.h"
#include "Asura_Maths.h"
#include "Asura_Maths_Scalar.h"
#include "MSL_math.h"
#include "Simp_Entity_Classification.h"
#include "Simp_Messages.h"
#include "Asura_Guid.h"

template <> inline Asura_Hashed_List<Simp_ClientActor_NPC>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ClientActor_NPC> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ClientActor_NPC>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}
Asura_Hashed_List<Simp_ClientActor_NPC> Simp_ClientActor_NPC::s_xList;
float Simp_ClientActor_NPC::s_fAlternateAnimChance = 0.5f;

// The skin an animation shows (0 without one).
static inline unsigned int GetAnimationSkinHash(const Asura_Animation *pxAnimation)
{
    return pxAnimation->Skin ? pxAnimation->Skin->m_uNameHashID : 0;
}

// Is the NPC's weapon a club or pitchfork, a gun or rock, or a hammer or saw.
inline bool Simp_ClientActor_NPC::IsHoldingMeleeWeapon() const
{
    bool bResult = false;
    if (m_pxWeaponAnimation) {
        WeaponType eType = GetWeaponType(GetAnimationSkinHash(m_pxWeaponAnimation));
        if (eType == WT_CLUB || eType == WT_PITCHFORK)
            bResult = true;
    }
    return bResult;
}

inline bool Simp_ClientActor_NPC::IsHoldingRangedWeapon() const
{
    bool bResult = false;
    if (m_pxWeaponAnimation) {
        WeaponType eType = GetWeaponType(GetAnimationSkinHash(m_pxWeaponAnimation));
        if (eType == WT_GUN || eType == WT_ROCK)
            bResult = true;
    }
    return bResult;
}

inline bool Simp_ClientActor_NPC::IsHoldingTool() const
{
    bool bResult = false;
    if (m_pxWeaponAnimation) {
        WeaponType eType = GetWeaponType(GetAnimationSkinHash(m_pxWeaponAnimation));
        if (eType == WT_HAMMER || eType == WT_SAW)
            bResult = true;
    }
    return bResult;
}

// A ranged weapon, or the rock the NPC throws without holding it.
inline bool Simp_ClientActor_NPC::IsUsingRangedWeapon() const
{
    return IsHoldingRangedWeapon() || m_bThrowingRock;
}

inline bool Simp_ClientActor_NPC::IsHoldingWeapon() const
{
    return IsHoldingMeleeWeapon() || IsUsingRangedWeapon();
}

// True if the mob wants a ranged attack, or the NPC is already aiming one.
inline bool Simp_ClientActor_NPC::WantsRangedWeapon() const
{
    bool bResult = false;
    if (m_bAimingRangedWeapon || m_bMobRangedAttackRequested)
        bResult = true;
    return bResult;
}

// Animation ID for the current animation table page; 3507 if there isn't one.
inline unsigned int Simp_ClientActor_NPC::GetTableAnimID(unsigned int uAnimID) const
{
    unsigned int uTableAnimID = 0;
    if (m_pxAnimTable)
        uTableAnimID = m_pxAnimTable->GetAnimID(m_uCurrentAnimTablePage, uAnimID, 0);
    return uTableAnimID;
}

Simp_ClientActor_NPC::Simp_ClientActor_NPC()
    : m_pxWeaponAnimation(0), m_uWeaponAttachDetachAnimHash(0), m_uWeaponIdleAnimHash(0), m_uWeaponCodeEventAnimHash(0),
      m_uWeapon(0), m_uRangedWeapon(0), m_uTool(0), m_fIdleTimer(0.0f), m_fWeaponLinkTimer(-1.0f),
      m_eLastWeaponType(WT_UNKNOWN), m_uNPCFlags(0)
{
    Classification = SIMP_ENTITYCLASS_NPC;

    m_uCurrentAnimTablePage = 0;

    m_bClientControlsShapeSkinAndAnim = true;

    m_pxMovementSystem = new Simp_Movement_System(this);

    Simp_NPC_Move_Punch *pxPunch = new Simp_NPC_Move_Punch(m_pxMovementSystem);
    new Simp_Move_LightFlinch(m_pxMovementSystem);
    new Simp_Move_MediumFlinch(m_pxMovementSystem);
    Simp_Move_HeavyFlinch *pxHeavyFlinch = new Simp_Move_HeavyFlinch(m_pxMovementSystem);
    Simp_Move_KnockdownLand *pxKnockdownLand = new Simp_Move_KnockdownLand(m_pxMovementSystem);
    Simp_Move_KnockdownDazed *pxKnockdownDazed = new Simp_Move_KnockdownDazed(m_pxMovementSystem);
    Simp_Move_KnockdownGetUp *pxKnockdownGetUp = new Simp_Move_KnockdownGetUp(m_pxMovementSystem);
    new Simp_Move_DeathVolume(m_pxMovementSystem);
    Simp_NPC_Move_Stunned *pxStunned = new Simp_NPC_Move_Stunned(m_pxMovementSystem);
    Simp_NPC_Move_Play_Anim *pxPlayAnim = new Simp_NPC_Move_Play_Anim(m_pxMovementSystem);
    Simp_NPC_Move_MobAttack *pxMobAttack = new Simp_NPC_Move_MobAttack(m_pxMovementSystem);
    Simp_NPC_Move_MobBuild *pxMobBuild = new Simp_NPC_Move_MobBuild(m_pxMovementSystem);
    new Simp_NPC_Move_DashAttackCharge(m_pxMovementSystem);
    new Simp_NPC_Move_DashAttackRun(m_pxMovementSystem);
    new Simp_NPC_Move_DashAttackHit(m_pxMovementSystem);
    new Simp_NPC_Move_DashAttackMiss(m_pxMovementSystem);
    Simp_NPC_Move_Jump *pxJump = new Simp_NPC_Move_Jump(m_pxMovementSystem);
    Simp_NPC_Move_Land *pxLand = new Simp_NPC_Move_Land(m_pxMovementSystem);

    m_pxMovementSystem->AddInitialMove(pxPunch);
    m_pxMovementSystem->AddInitialMove(pxStunned);
    m_pxMovementSystem->AddInitialMove(pxPlayAnim);
    m_pxMovementSystem->AddInitialMove(pxMobAttack);
    m_pxMovementSystem->AddInitialMove(pxMobBuild);

    pxHeavyFlinch->SetNextMoves(1, pxKnockdownLand);
    pxKnockdownLand->SetNextMoves(1, pxKnockdownDazed);
    pxKnockdownDazed->SetNextMoves(1, pxKnockdownGetUp);
    pxJump->SetNextMoves(1, pxLand);

    s_xList.AddToList(this);
    ((Asura_Entity_Client *)this)->AddToUpdateableList();

    m_bStunPFXAttached = false;
}

// The flinch moves play the NPC's flinch sound.
void Simp_ClientActor_NPC::SetFlinchSoundEventHashID(unsigned int uHash)
{
    Simp_Move_LightFlinch *pxLightFlinch = (Simp_Move_LightFlinch *)m_pxMovementSystem->GetMove(0xc6b8b83e);    // "Simp_Move_LightFlinch"
    Simp_Move_MediumFlinch *pxMediumFlinch = (Simp_Move_MediumFlinch *)m_pxMovementSystem->GetMove(0x4bfd272d);    // "Simp_Move_MediumFlinch"
    Simp_Move_HeavyFlinch *pxHeavyFlinch = (Simp_Move_HeavyFlinch *)m_pxMovementSystem->GetMove(0xdf352b2f);    // "Simp_Move_HeavyFlinch"
    if (pxLightFlinch && pxMediumFlinch && pxHeavyFlinch) {
        Asura_Sound_Event *pxEvent = Asura_Sound_Event_Storage::s_xHandler.FindEvent(uHash);
        pxLightFlinch->m_pxSoundEvent = pxEvent;
        pxMediumFlinch->m_pxSoundEvent = pxEvent;
        pxHeavyFlinch->m_pxSoundEvent = pxEvent;
    }
}

Simp_ClientActor_NPC::~Simp_ClientActor_NPC()
{
    s_xList.RemoveFromList(this);
    ((Asura_Entity_Client *)this)->RemoveFromUpdateableList(false);
    delete m_pxWeaponAnimation;
}

// The client actor for the character the update describes.
void Simp_ClientActor_NPC::Create(const Asura_Message *pxMsg)
{
    Simp_ClientEntity_Actor *pxActor;
    switch (((const Simp_Message_Actor_ClientUpdate *)pxMsg->GetData())->m_eCharacterType) {
    case SIMP_CHARACTER_TYPE_BART:
        pxActor = new Simp_ClientActor_BuddyBart;
        break;
    case SIMP_CHARACTER_TYPE_HOMER:
        pxActor = new Simp_ClientActor_BuddyHomer;
        break;
    case SIMP_CHARACTER_TYPE_LISA:
        pxActor = new Simp_ClientActor_BuddyLisa;
        break;
    case SIMP_CHARACTER_TYPE_MARGE:
        pxActor = new Simp_ClientActor_BuddyMarge;
        break;
    case 7:
        pxActor = new Simp_ClientActor_Bender;
        break;
    default:
        pxActor = new Simp_ClientActor_NPC;
        break;
    }
    pxActor->InitialiseFromUpdateMsg(pxMsg);
}

bool Simp_ClientActor_NPC::HandleMessage(const Asura_Message *pxMessage)
{
    switch (pxMessage->GetMsgID()) {
    case ASURA_MSG_CLIENTUPDATE: {
        const Simp_Message_NPC_ClientUpdate *pxUpdate = (const Simp_Message_NPC_ClientUpdate *)pxMessage->GetData();
        if (pxUpdate)
            pxUpdate->Extract_NPC(this, pxMessage->GetSentTime());
        break;
    }
    case ASURA_MSG_ACTIVATE:
        ResetAnimations(true);
        break;
    }
    return Simp_ClientEntity_Actor::HandleMessage(pxMessage);
}

// Bone the stun effect attaches to. 13 or 9 for some skins, else 19. 0 if there's no animation.
static inline int GetStunEffectBone(const Asura_Animation *pxAnimation)
{
    if (!pxAnimation)
        return 0;
    switch (GetAnimationSkinHash(pxAnimation)) {
    case 0x6be58a8f:    // "dolphin_grunt"
    case 0x721367ab:    // "dolphin_shooter"
    case 0x250ae4ed:    // "dolphin_snorky"
        return 9;
    case 0xc97f0cb9:    // "Alien_1"; "alien_1"
    case 0xc97f0cba:    // "alien_2"
        return 13;
    default:
        return 19;
    }
}

inline Asura_Animation *Asura_Shape_Instance::GetAnimation() { return m_pxAnimation; }

// Whether the server NPC is stunned.
static inline bool IsServerNPCStunned(const Simp_ServerActor_NPC *pxNPC)
{
    return pxNPC->m_fStunTimer > 0.0f;
}

// Shows a stun effect while the server NPC is stunned or hypnotised and uses any object the server asked for.
// Draws/puts away the weapon as the mob requests, and links the weapon animation to the model once its delay is up.
void Simp_ClientActor_NPC::Update()
{
    Simp_ServerActor_NPC *pxServerNPC = Simp_ServerActor_NPC::FindEntity(GetGuid());
    if (pxServerNPC) {
        bool bStunned = IsServerNPCStunned(pxServerNPC) || pxServerNPC->m_bHypnotised;
        if (!m_bStunPFXAttached) {
            if (bStunned) {
                Asura_Animation *pxAnimation = m_xShapeInstance.GetAnimation();
                if (pxAnimation) {
                    if (pxAnimation->GetTweenStore()) {
                        unsigned int uNumberOfBones = pxAnimation->GetTweenStore()->GetNumberOfBones();
                        if (uNumberOfBones > (unsigned int)GetStunEffectBone(pxAnimation)) {
                        Asura_AnimationAttachment_BoneRelativePFX *pxEffect =
                            new Asura_AnimationAttachment_BoneRelativePFX(0x865ccc23, (unsigned short)128);    // "lISA_Sax_Convert_attack_E"
                        if (pxEffect->LinkAttachment_BoneRelative(pxAnimation, Asura_Maths::ZeroVector3,
                                                                  Asura_Maths::IdentityQuat,
                                                                  GetStunEffectBone(pxAnimation), true))
                            pxEffect->SetID(50069);
                    }
                    }
                    m_bStunPFXAttached = true;
                }
            }
        } else if (!bStunned) {
            Asura_Animation *pxAnimation = m_xShapeInstance.m_pxAnimation;
            if (pxAnimation) {
                Asura_AnimationAttachment *pxAttachment = pxAnimation->GetAttachmentByID(50069);
                if (pxAttachment)
                    pxAttachment->UnlinkAttachment();
                m_bStunPFXAttached = false;
            }
        }
    }

    if (IsUseRequested()) {
        unsigned int uUseGuid = m_uUseGuid;
        m_bUseRequested = false;
        if (uUseGuid != ASURA_GUID_UNREGISTERED) {
            Simp_ClientEntity_UsableObject *pxUsable = FindAttractorParent(Simp_ClientEntity_UsableObject::s_xList, m_uUseGuid);
            if (pxUsable) {
                unsigned int uAnimID = pxUsable->GetUseAnimID(this);
                if (uAnimID)
                    PlayAnim(uAnimID, 0, 0.2f, false, 1, true, false, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
            }
            m_uUseGuid = ASURA_GUID_UNREGISTERED;
        }
    } else if (IsMobable()) {
        if (IsInMob() && ((IsHoldingWeapon() && m_bMobBuildRequested) ||
                           (IsHoldingTool() && !m_bMobBuildRequested) ||
                           (IsHoldingMeleeWeapon() && m_bMobRangedAttackRequested) ||
                           (IsUsingRangedWeapon() && !m_bMobRangedAttackRequested) || !m_pxWeaponAnimation)) {
            AttachWeapon();
        } else if (!IsInMob() && m_pxWeaponAnimation) {
            DetachWeapon(true, true);
        }
    } else if (!IsKeepingWeaponAway()) {
        if ((IsHoldingMeleeWeapon() && (m_bMobRangedAttackRequested || m_bAimingRangedWeapon)) ||
            (IsUsingRangedWeapon() && !m_bMobRangedAttackRequested && !m_bAimingRangedWeapon) ||
            (!m_pxWeaponAnimation && !(m_pxMovementSystem && m_pxMovementSystem->IsMoveInProgress())))
            AttachWeapon();
    }

    if (m_fWeaponLinkTimer >= 0.0f) {
        m_fWeaponLinkTimer += Asura_Timers::GetGameTimeSlice();
        if (m_fWeaponLinkTimer >= 0.2f) {
            m_xShapeInstance.m_pxAnimation->LinkAnimation(m_pxWeaponAnimation, 0x48ea81d6u, false, 50050);   // "weaponR"
            m_fWeaponLinkTimer = -1.0f;
        }
    }

    Simp_ClientEntity_Actor::Update();
}

// Tells the server which weapon the NPC now holds.
inline void Simp_ClientActor_NPC::SendWeaponType(WeaponType eWeaponType)
{
    if (m_eLastWeaponType != eWeaponType) {
        Asura_Message *pxMsg = Asura_Network::CreateMessage(SIMP_MSGID_SET_WEAPON_TYPE, sizeof(WeaponType), 0, 0);
        if (pxMsg) {
            *(WeaponType *)pxMsg->GetData() = eWeaponType;
            Send(pxMsg, GetGuid());
        }
        m_eLastWeaponType = eWeaponType;
    }
}

#pragma auto_inline off
// Draws the weapon the mob or the server wants. Plays the equip animation and creates the weapon's animation, which
// gets linked to the model after a delay. Burning weapons get a flame. A rock is thrown without being held.
void Simp_ClientActor_NPC::AttachWeapon()
{
    m_bThrowingRock = false;
    if (m_pxWeaponAnimation)
        DetachWeapon(true, false);

    Asura_AnimationController_Animation *pxController;
    if (m_bIsInMob) {
        if (m_bMobBuildRequested) {
            pxController = PlayAnim(GetAnimIDForWeapon(MOB_ANIM_EQUIP_TOOL), 0, 0.2f, false, 16, false, true, -1.0f, true,
                                    -1.0f, -1.0f, -1.0f, false);
            m_pxWeaponAnimation = new Asura_Animation(GetSkinIDForWeapon(MOB_ANIM_EQUIP_TOOL));
        } else {
            pxController = PlayAnim(GetAnimIDForWeapon((MobAnimType)(m_bMobRangedAttackRequested != 0)), 0, 0.2f, false,
                                    16, false, true, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
            m_pxWeaponAnimation = new Asura_Animation(GetSkinIDForWeapon((MobAnimType)(m_bMobRangedAttackRequested != 0)));
        }
    } else {
        bool bRanged = WantsRangedWeapon();
        if (bRanged && m_uRangedWeapon == 0xa076be63) {    // "martialartsfireball"
            m_bThrowingRock = true;
            SendWeaponType(GetWeaponType(m_uRangedWeapon));
            return;
        }
        unsigned int uAnimID = GetAnimIDForWeapon((MobAnimType)(bRanged != 0));
        unsigned int uTableAnimID = GetTableAnimID(uAnimID);
        if (!uTableAnimID || uTableAnimID == 3507)
            pxController = 0;
        else
            pxController = PlayAnim(uAnimID, 0, 0.2f, false, 16, false, true, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
        m_pxWeaponAnimation = new Asura_Animation(GetSkinIDForWeapon((MobAnimType)(bRanged != 0)));
    }

    if (m_pxWeaponAnimation) {
        Simp_AnimationAttachment_PFX *pxFlame;
        switch (GetAnimationSkinHash(m_pxWeaponAnimation)) {
        case 0x0696d3fc:    // "torch"
            pxFlame = new Simp_AnimationAttachment_PFX(0x019f0dc9, (unsigned short)143);    // "Mob_Torch_e_E"
            if (pxFlame->LinkAttachment(m_pxWeaponAnimation, 0x05cfef33u, true))   // "flame"
                pxFlame->SetID(50076);
            break;
        case 0x6ebf492e:    // "cattleprod"
            pxFlame = new Simp_AnimationAttachment_PFX(0x201c7eb6, (unsigned short)143);    // "GEN_Cattle_Prod_E"
            if (pxFlame->LinkAttachment(m_pxWeaponAnimation, 0x0001a7d2u, true))   // "muz"
                pxFlame->SetID(50076);
            break;
        }
    }
    if (pxController)
        m_uWeaponAttachDetachAnimHash = pxController->m_uAnimationHash;
    if (m_pxWeaponAnimation) {
        m_fWeaponLinkTimer = 0.0f;
        SendWeaponType(GetWeaponType(GetAnimationSkinHash(m_pxWeaponAnimation)));
    }
}

// Puts the weapon away. Either lowers an aimed ranged weapon, plays the conceal animation once (the weapon is removed
// on the next call), or removes the weapon's animation straight away.
void Simp_ClientActor_NPC::DetachWeapon(bool bAbortMove, bool bPlayConcealAnim)
{
    static bool bPlayConceal = true;

    if (m_eCharacterType == 9)
        return;
    if (!m_pxWeaponAnimation)
        return;
    if (m_pxWeaponAnimation) {
        Asura_AnimationAttachment *pxFlame = m_pxWeaponAnimation->GetAttachmentByID(50076);
        if (pxFlame)
            pxFlame->UnlinkAttachment();
    }
    if (bAbortMove && m_pxMovementSystem->IsMoveInProgress())
        m_pxMovementSystem->AbortCurrentMove(false);

    if (m_bMobRangedAttackRequested) {
        unsigned int uAimAnimID =
            m_pxAnimTable->GetAnimID(m_uCurrentAnimTablePage, GetAnimIDForWeapon(MOB_ANIM_IDLE_RANGED), 0);
        Asura_Animation *pxAnimation = m_xShapeInstance.m_pxAnimation;
        Asura_AnimationController_Animation *pxController = pxAnimation->GetControllerAnimationFromHash(m_uCurrentAnimControllerHash);
        if (uAimAnimID == pxController->m_uAnimationHash)
            pxController->Deactivate();
        PlayAnim(29, 0x400000, 0.2f, false, 16, false, true, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
    }

    if (bPlayConcealAnim) {
        Asura_Animation *pxAnimation = m_xShapeInstance.m_pxAnimation;
        Asura_AnimationController_Animation *pxConceal = pxAnimation->GetControllerAnimationFromHash(m_uWeaponAttachDetachAnimHash);
        unsigned int uAnimID;
        if (m_bIsInMob) {
            if (m_bMobBuildRequested)
                uAnimID = GetAnimIDForWeapon(MOB_ANIM_CONCEAL_TOOL);
            else
                uAnimID = GetAnimIDForWeapon(m_bMobRangedAttackRequested ? MOB_ANIM_CONCEAL_RANGED : MOB_ANIM_CONCEAL_MELEE);
        } else {
            uAnimID = GetAnimIDForWeapon((m_bAimingRangedWeapon || m_bMobRangedAttackRequested) ? MOB_ANIM_CONCEAL_RANGED : MOB_ANIM_CONCEAL_MELEE);
        }
        if (pxConceal && pxConceal->m_eCurrentState == Asura_AnimationController_Animation::PLAYING)
            return;
        if (bPlayConceal == true) {
            unsigned int uTableAnimID = m_pxAnimTable->GetAnimID(m_uCurrentAnimTablePage, uAnimID, 0);
            if (uTableAnimID && uTableAnimID != 3507) {
                Asura_AnimationController_Animation *pxController =
                    PlayAnim(uAnimID, 0, 0.2f, false, 16, false, true, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
                if (pxController)
                    m_uWeaponAttachDetachAnimHash = pxController->m_uAnimationHash;
                bPlayConceal = false;
                return;
            }
        }
    }

    m_xShapeInstance.m_pxAnimation->UnlinkAnimation(m_pxWeaponAnimation);
    delete m_pxWeaponAnimation;
    m_pxWeaponAnimation = 0;
    m_uWeaponAttachDetachAnimHash = 0;
    bPlayConceal = true;
}

// The weapon idle animation for the weapon the NPC wants.
inline unsigned int Simp_ClientActor_NPC::GetWeaponIdleAnimID() const
{
    MobAnimType eRangedType = m_bAimingRangedWeapon ? MOB_ANIM_IDLE_RANGED_ALT : MOB_ANIM_IDLE_RANGED;
    return GetAnimIDForWeapon((m_bAimingRangedWeapon || m_bMobRangedAttackRequested) ? eRangedType : MOB_ANIM_IDLE_MELEE);
}

// Code animation flags start the weapon's attack and idle animations, or the strafe animations while strafing w/o
// a weapon. Otherwise falls back to the actor's.
void Simp_ClientActor_NPC::UpdateCodeAnimFlagEvents()
{
    unsigned int uCodeAnimFlags = m_uCodeAnimFlags;
    if (PlayingGamesceneAnimSequence() || !uCodeAnimFlags || !m_pxMovementSystem)
        return;

    if (m_pxWeaponAnimation || m_bThrowingRock) {
        unsigned int uWeapon = m_uWeapon;
        if (m_bAimingRangedWeapon || m_bMobRangedAttackRequested)
            uWeapon = m_uRangedWeapon;
        if (m_bIsInMob && m_bMobBuildRequested)
            uWeapon = m_uTool;

        unsigned int uAnimID = 0;
        if (!m_bUseStrafeControl || !GetStrafeAnimID(uAnimID, uCodeAnimFlags)) {
            switch (GetWeaponType(uWeapon)) {
            case WT_HAMMER:
            case WT_SAW:
            case WT_CLUB:
                if (uCodeAnimFlags & 4)
                    uAnimID = 113;
                else if (uCodeAnimFlags & 8)
                    uAnimID = 117;
                break;
            case WT_GUN:
                if (uCodeAnimFlags & 4)
                    uAnimID = 114;
                else if (uCodeAnimFlags & 8)
                    uAnimID = 118;
                break;
            case WT_PITCHFORK:
                if (uCodeAnimFlags & 4)
                    uAnimID = 115;
                else if (uCodeAnimFlags & 8)
                    uAnimID = 119;
                break;
            case WT_ROCK:
                if (uCodeAnimFlags & 4)
                    uAnimID = 116;
                else if (uCodeAnimFlags & 8)
                    uAnimID = 120;
                break;
            }
        }
        if (uAnimID && ((uCodeAnimFlags & 4) || (uCodeAnimFlags & 8))) {
            if (((uCodeAnimFlags & 4) || (uCodeAnimFlags & 8)) && !m_pxMovementSystem->IsMoveInProgress())
                PlayAnim(uAnimID, 0x410000, 0.2f, false, 16, false, true, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
            m_fIdleTimer = 0.0f;
            return;
        }

        Asura_Animation *pxAnimation = m_xShapeInstance.m_pxAnimation;
        Asura_AnimationController_Animation *pxCodeEventAnim = pxAnimation->GetControllerAnimationFromHash(m_uWeaponCodeEventAnimHash);

        if ((uCodeAnimFlags & 0x200) && !m_pxMovementSystem->IsMoveInProgress()) {
            Asura_AnimationController_Animation *pxController =
                PlayAnim(74, 0x400000, 0.1f, false, 1, false, false, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
            if (pxController)
                m_uWeaponCodeEventAnimHash = pxController->m_uAnimationHash;
            return;
        }
        if ((uCodeAnimFlags & 0x400) && !m_pxMovementSystem->IsMoveInProgress() && !pxCodeEventAnim) {
            PlayAnim(73, 0x410000, 0.2f, false, 16, false, true, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
            return;
        }
        if ((uCodeAnimFlags & 0x2000) && !m_pxMovementSystem->IsMoveInProgress()) {
            Asura_Animation *pxEquipAnimation = m_xShapeInstance.m_pxAnimation;
            Asura_AnimationController_Animation *pxEquip = pxEquipAnimation->GetControllerAnimationFromHash(m_uWeaponAttachDetachAnimHash);
            if (!pxEquip || pxEquip->m_eCurrentState != Asura_AnimationController_Animation::PLAYING)
                PlayAnim(GetWeaponIdleAnimID(), 0x410000, 0.2f, false, 16, false, true, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
            return;
        }
        if ((uCodeAnimFlags & 1) && !m_pxMovementSystem->IsMoveInProgress()) {
            PlayAnim(GetWeaponIdleAnimID(), 0x410000, 0.2f, false, 16, false, true, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
            return;
        }
        if ((uCodeAnimFlags & 0x800) && !m_pxMovementSystem->IsMoveInProgress()) {
            PlayAnim(75, 0x400000, 0.2f, false, 16, false, true, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
            return;
        }
        if ((uCodeAnimFlags & 0x4000) && !m_pxMovementSystem->IsMoveInProgress()) {
            PlayAnim(130, 0x410000, 0.2f, false, 16, false, true, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
            return;
        }
        if (((uCodeAnimFlags & 0x10) || (uCodeAnimFlags & 2)) && !m_pxMovementSystem->IsMoveInProgress()) {
            Asura_Animation *pxIdleAnimation = m_xShapeInstance.m_pxAnimation;
            Asura_AnimationController_Animation *pxController = pxIdleAnimation->GetControllerAnimationFromHash(m_uWeaponIdleAnimHash);
            if (!pxController) {
                Asura_Animation *pxEquipAnimation = m_xShapeInstance.m_pxAnimation;
                pxController = pxEquipAnimation->GetControllerAnimationFromHash(m_uWeaponAttachDetachAnimHash);
            }
            if (m_bIsInMob && Asura_Timers::s_fLocalScaledTime - m_fIdleTimer >= 3.0f &&
                !(pxController && pxController->m_eCurrentState == Asura_AnimationController_Animation::PLAYING)) {
                pxController = PlayAnim(GetAnimIDForWeapon(m_bMobRangedAttackRequested ? MOB_ANIM_ATTACK_RANGED : MOB_ANIM_ATTACK_MELEE),
                                        0x400000, 0.2f, false, 16, false, true, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
                m_fIdleTimer = Asura_Timers::s_fLocalScaledTime;
            } else {
                if (!pxController || pxController->m_eCurrentState != Asura_AnimationController_Animation::PLAYING)
                    PlayAnim(GetWeaponIdleAnimID(), 0x410000, 0.2f, false, 16, false, true, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
            }
            if (pxController)
                m_uWeaponIdleAnimHash = pxController->m_uAnimationHash;
            return;
        }
        if ((uCodeAnimFlags & 0x1000) && !m_pxMovementSystem->IsMoveInProgress())
            PlayAnim(131, 0x410000, 0.2f, false, 16, false, true, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
    } else {
        unsigned int uStrafeAnimID = 0;
        if (UsesStrafeControl() && GetStrafeAnimID(uStrafeAnimID, uCodeAnimFlags) &&
            !m_pxMovementSystem->IsMoveInProgress()) {
            PlayAnim(uStrafeAnimID, 0x410000, 0.2f, false, 16, false, true, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
            m_fIdleTimer = 0.0f;
            return;
        }
        Simp_ClientEntity_Actor::UpdateCodeAnimFlagEvents();
    }
}

// Strafe animation for the angle between the NPC's facing and its strafe heading. Uses the ranged set while it
// carries a ranged weapon.
bool Simp_ClientActor_NPC::GetStrafeAnimID(unsigned int &uAnimID, unsigned int uCodeAnimFlags) const
{
    float fTwoPi;
    if (!(uCodeAnimFlags & 4) && !(uCodeAnimFlags & 8))
        return false;
    Asura_Vector_3 xForward = Asura_Vector_3(0.0f, 0.0f, 1.0f) * *GetCurrentOrientation();
    float fHeading = (float)atan2(xForward.x, xForward.z);
    float fStrafeHeading = m_fStrafeHeading;
    bool bRanged = IsHoldingRangedWeapon() || m_bThrowingRock;
    fTwoPi = 6.2831855f;
    float fAngle = (float)fmod(fStrafeHeading - fHeading, fTwoPi);
    if (fAngle < -3.1415927f)
        fAngle += fTwoPi;
    else if (fAngle >= 3.1415927f)
        fAngle -= fTwoPi;
    if (Asura_Maths::Abs(fAngle) < 0.785398163397f)
        uAnimID = bRanged ? 124 : 53;
    else if (Asura_Maths::Abs(fAngle) < 1.57079632679f)
        if (fAngle > 0.0f)
            uAnimID = bRanged ? 126 : 55;
        else
            uAnimID = bRanged ? 125 : 54;
    else if (Asura_Maths::Abs(fAngle) < 2.61799387799f)
        if (fAngle > 0.0f)
            uAnimID = bRanged ? 123 : 58;
        else
            uAnimID = bRanged ? 122 : 57;
    else
        uAnimID = bRanged ? 121 : 56;
    return true;
}

// Animation for a mob action with the weapon the NPC carries. Some have a random alternative.
unsigned int Simp_ClientActor_NPC::GetAnimIDForWeapon(const MobAnimType eType) const
{
    unsigned int uAnimID = 0;
    switch (eType) {
    case MOB_ANIM_EQUIP_MELEE:
        switch (GetWeaponType(m_uWeapon)) {
        case WT_CLUB:
            uAnimID = 93;
            break;
        case WT_PITCHFORK:
            uAnimID = 96;
            break;
        default:
            uAnimID = 93;
            break;
        }
        break;
    case MOB_ANIM_EQUIP_RANGED:
        switch (GetWeaponType(m_uRangedWeapon)) {
        case WT_ROCK:
            uAnimID = 97;
            break;
        case WT_GUN:
            uAnimID = 95;
            break;
        default:
            uAnimID = 95;
            break;
        }
        break;
    case MOB_ANIM_EQUIP_TOOL:
        switch (GetWeaponType(m_uTool)) {
        case WT_HAMMER:
            uAnimID = 87;
            break;
        case WT_SAW:
            uAnimID = 88;
            break;
        default:
            uAnimID = 87;
            break;
        }
        break;
    case MOB_ANIM_CONCEAL_MELEE:
        switch (GetWeaponType(m_uWeapon)) {
        case WT_CLUB:
            uAnimID = 89;
            break;
        case WT_PITCHFORK:
            uAnimID = 91;
            break;
        default:
            uAnimID = 89;
            break;
        }
        break;
    case MOB_ANIM_CONCEAL_RANGED:
        switch (GetWeaponType(m_uRangedWeapon)) {
        case WT_ROCK:
            uAnimID = 92;
            break;
        case WT_GUN:
            uAnimID = 90;
            break;
        default:
            uAnimID = 90;
            break;
        }
        break;
    case MOB_ANIM_CONCEAL_TOOL:
        switch (GetWeaponType(m_uTool)) {
        case WT_HAMMER:
            uAnimID = 85;
            break;
        case WT_SAW:
            uAnimID = 86;
            break;
        default:
            uAnimID = 85;
            break;
        }
        break;
    case MOB_ANIM_ATTACK_MELEE:
        switch (GetWeaponType(m_uWeapon)) {
        case WT_CLUB:
            uAnimID = (Asura_Random::GetFloat() <= s_fAlternateAnimChance) ? 102 : 98;
            break;
        case WT_PITCHFORK:
            uAnimID = (Asura_Random::GetFloat() <= s_fAlternateAnimChance) ? 104 : 100;
            break;
        default:
            uAnimID = 98;
            break;
        }
        break;
    case MOB_ANIM_ATTACK_RANGED:
        switch (GetWeaponType(m_uRangedWeapon)) {
        case WT_ROCK:
            uAnimID = (Asura_Random::GetFloat() <= s_fAlternateAnimChance) ? 105 : 101;
            break;
        case WT_GUN:
            uAnimID = (Asura_Random::GetFloat() <= s_fAlternateAnimChance) ? 103 : 99;
            break;
        default:
            uAnimID = 99;
            break;
        }
        break;
    case MOB_ANIM_IDLE_MELEE:
        switch (GetWeaponType(m_uWeapon)) {
        case WT_CLUB:
            uAnimID = 106;
            break;
        case WT_PITCHFORK:
            uAnimID = 108;
            break;
        default:
            uAnimID = 106;
            break;
        }
        break;
    case MOB_ANIM_IDLE_RANGED:
        switch (GetWeaponType(m_uRangedWeapon)) {
        case WT_ROCK:
            uAnimID = 109;
            break;
        case WT_GUN:
            uAnimID = 107;
            break;
        default:
            uAnimID = 99;
            break;
        }
        break;
    case MOB_ANIM_IDLE_RANGED_ALT:
        switch (GetWeaponType(m_uRangedWeapon)) {
        case WT_ROCK:
            uAnimID = 109;
            break;
        case WT_GUN:
            uAnimID = 112;
            break;
        default:
            uAnimID = 112;
            break;
        }
        break;
    case MOB_ANIM_TAUNT_MELEE:
        switch (GetWeaponType(m_uWeapon)) {
        case WT_CLUB:
            uAnimID = (Asura_Random::GetFloat() <= s_fAlternateAnimChance) ? 79 : 77;
            break;
        case WT_PITCHFORK:
            uAnimID = (Asura_Random::GetFloat() <= s_fAlternateAnimChance) ? 80 : 78;
            break;
        default:
            uAnimID = 77;
            break;
        }
        break;
    case MOB_ANIM_TAUNT_RANGED:
        switch (GetWeaponType(m_uRangedWeapon)) {
        case WT_ROCK:
            uAnimID = 110;
            break;
        case WT_GUN:
            uAnimID = 111;
            break;
        default:
            uAnimID = 111;
            break;
        }
        break;
    case MOB_ANIM_TAUNT_TOOL:
        switch (GetWeaponType(m_uTool)) {
        case WT_HAMMER:
            uAnimID = 81;
            break;
        case WT_SAW:
            uAnimID = 82;
            break;
        default:
            uAnimID = 81;
            break;
        }
        break;
    }
    return uAnimID;
}

// Skin of the weapon a mob action uses, if the NPC's weapon for it is the right kind.
unsigned int Simp_ClientActor_NPC::GetSkinIDForWeapon(const MobAnimType eType) const
{
    unsigned int uSkinID = 0;
    switch (eType) {
    case MOB_ANIM_EQUIP_MELEE:
    case MOB_ANIM_CONCEAL_MELEE:
    case MOB_ANIM_ATTACK_MELEE:
    case MOB_ANIM_IDLE_MELEE:
    case MOB_ANIM_TAUNT_MELEE: {
        WeaponType eWeaponType = GetWeaponType(m_uWeapon);
        if (eWeaponType == WT_CLUB || eWeaponType == WT_PITCHFORK)
            uSkinID = m_uWeapon;
        break;
    }
    case MOB_ANIM_EQUIP_RANGED:
    case MOB_ANIM_CONCEAL_RANGED:
    case MOB_ANIM_ATTACK_RANGED:
    case MOB_ANIM_IDLE_RANGED:
    case MOB_ANIM_TAUNT_RANGED: {
        WeaponType eWeaponType = GetWeaponType(m_uRangedWeapon);
        if (eWeaponType == WT_GUN || eWeaponType == WT_ROCK)
            uSkinID = m_uRangedWeapon;
        break;
    }
    case MOB_ANIM_EQUIP_TOOL:
    case MOB_ANIM_CONCEAL_TOOL:
    case MOB_ANIM_TAUNT_TOOL: {
        WeaponType eWeaponType = GetWeaponType(m_uTool);
        if (eWeaponType == WT_HAMMER || eWeaponType == WT_SAW)
            uSkinID = m_uTool;
        break;
    }
    }
    return uSkinID;
}

// Weapon kind for a weapon skin.
WeaponType Simp_ClientActor_NPC::GetWeaponType(unsigned int uSkinHash) const
{
    WeaponType eWeaponType = WT_UNKNOWN;
    switch ((int)uSkinHash) {
    case (int)0x5ab9e8a1: case (int)0x6ebf492e: case (int)0x5ecf07d1: case (int)0x4a51a7ed: case (int)0x3de5261c:   // "wood2x4", "cattleprod", "bare_fist", "museum_guard_baton"
    case (int)0x0661321f: case (int)0x066f2705: case (int)0x0696d3fc: case (int)0x07a28332: case (int)0xd51e8e88:   // "purse", "quill", "torch", "cletus_melee_shotgun", "kidsbat"
    case (int)0xe3a99d9f: case (int)0xec3f81b6: case (int)0x002ea4b6: case (int)0x889d1ddb:   // "plunger", "baton02", "club", "brokenbottle"
        eWeaponType = WT_CLUB;
        break;
    case (int)0x0033375f: case (int)0x05de3a12: case (int)0x1faf6e11: case (int)0x4e7683aa: case (int)0x70f84274:   // "mp40", "glock", "logger_gun", "starfish"
    case (int)0x7e8efd8a: case (int)0xef746526: case (int)0x00019140: case (int)0xc817f0d6: case (int)0xc0d8483d:   // "crossbow", "lawyerbriefcase", "gun", "raygun"
    case (int)0xbec14dad: case (int)0xa8b54753:   // "alien_laser"
        eWeaponType = WT_GUN;
        break;
    case (int)0x20783002: case (int)0xca2b18a3:   // "pitchfork", "shovel"
        eWeaponType = WT_PITCHFORK;
        break;
    case (int)0x24d4ceea: case (int)0x5a0c6269: case (int)0x0686f75d: case (int)0x17862b6d: case (int)0xde15cb90:   // "lightning_bolt", "berserk_fist", "skull", "football", "sumo_fireball"
    case (int)0x002e3aa2: case (int)0xbbef4d4f: case (int)0xc97840a1: case (int)0x94db87fb: case (int)0xa076be63:   // "bomb", "sumo_iceball", "throwingrock", "sumo_rainbow", "martialartsfireball"
        eWeaponType = WT_ROCK;
        break;
    case (int)0xb7021ac6:   // "hammer"
        eWeaponType = WT_HAMMER;
        break;
    case (int)0x0001bbe9:   // "saw"
        eWeaponType = WT_SAW;
        break;
    }
    return eWeaponType;
}

#pragma auto_inline reset

// The server's aim direction while it controls the NPC's aim.
bool Simp_ClientActor_NPC::GetAimEuler(Asura_Euler_3 &xEuler) const
{
    if (m_bUseAimEuler) {
        xEuler = m_xAimEuler;
        return true;
    }
    return Simp_ClientEntity_Actor::GetAimEuler(xEuler);
}

// Asks the server NPC to stand still.
void Simp_ClientActor_NPC::SendStandStillMessage()
{
    Asura_Message *pxMsg = Asura_Network::CreateMessage(SIMP_MSGID_STAND_STILL, 0, 0, 0);
    if (pxMsg) {
        pxMsg->To = GetGuid();
        pxMsg->From = GetGuid();
        Asura_Network::Send(pxMsg, true, true);
    }
}

// Character 8's attached effect fades with the actor, scaled by its blueprint's alpha parameter.
void Simp_ClientActor_NPC::SetAlpha(float fAlpha)
{
    Simp_ClientEntity_Actor::SetAlpha(fAlpha);
    if (m_eCharacterType == 8) {
        Asura_Animation *pxAnimation = m_xShapeInstance.m_pxAnimation;
        if (pxAnimation) {
            Asura_AnimationAttachment *pxAttachment = pxAnimation->GetAttachmentByID(50051);
            if (pxAttachment) {
                Asura_Blueprint *pxBlueprint = 0;
                if (Asura_Blueprint_System::GetBlueprint(0x3471fb4b, m_uActorBlueprintHashID, pxBlueprint)) {    // "Actor Blueprints"
                    Asura_Value xValue;
                    if (pxBlueprint->GetParameterValue(0x83d322c9, xValue))    // "Accessory Skin Alpha"
                        pxAttachment->SetAlpha(fAlpha * xValue.GetFloatValue(), true);
                }
            }
        }
    }
}
