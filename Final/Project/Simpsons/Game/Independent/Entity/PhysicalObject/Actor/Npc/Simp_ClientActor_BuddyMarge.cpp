// AI buddy Marge, client side. Buddy move set with her own flinch and jump sound events. Once her anim exists:
// baby Maggie attached and playing her idle, three hair particle effects (outlined with her line ID), and her
// necklace, or her hair band on the NeverQuest Marge skin ("marge_nq"). Effects active while she's visible.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
// NOTE: defined before the particle data header so it's constructed before the tables.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Simp_Marge_PFXData.h"
#include "Simp_SpecialFX.h"

// Outline and darken colours from Simp_SpecialFX.h. Each including file gets its own copy.
static Asura_RGBA SIMP_OUTLINE_COLOUR(0.0f, 0.0f, 0.0f, 1.0f);
static Asura_RGBA SIMP_DARKEN_COLOUR(0.0f, 0.0f, 0.0f, 0.25f);

#include "Simp_ClientActor_BuddyMarge.h"
#include "Simp_NPC_Moves.h"
#include "Asura_Sound_Event_System.h"
#include "Simp_PFX_ParticleObject.h"
#include "Simp_AnimationAttachment.h"
#include "Simp_OnModelAnimation_System.h"
#include "Asura_Animation.h"
#include "Asura_AnimationBlend.h"
#include "Asura_AnimationController_Animation.h"
#include "Asura_Hierarchy.h"
#include "Simp_Entity_Classification.h"

// Simp_ClientEntity_Actor's header inline GetHeight, defined here before any use.
// NOTE: it belongs in Simp_ClientEntity_Actor.h, but defining it there would give the other client actors extra copies.
inline float Simp_ClientEntity_Actor::GetHeight() const { return 1.0f; }

// The buddy list uses a specialised ctor and dtor.
template <> inline Asura_Hashed_List<Simp_ClientActor_BuddyMarge>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ClientActor_BuddyMarge> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ClientActor_BuddyMarge>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}
Asura_Hashed_List<Simp_ClientActor_BuddyMarge> Simp_ClientActor_BuddyMarge::s_xList;

Simp_ClientActor_BuddyMarge::Simp_ClientActor_BuddyMarge()
    : m_pxMaggieAnimation(0),
      m_iMargeHair1PFXID(-1),
      m_iMargeHair2PFXID(-1),
      m_iMargeHair3PFXID(-1),
      m_iMargeNecklacePFXID(-1)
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
        (Asura_Sound_Event *)Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x920b400b, false);    // "code_marge_pain"
    pxMediumFlinch->m_pxSoundEvent =
        (Asura_Sound_Event *)Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x920b400b, false);    // "code_marge_pain"
    pxHeavyFlinch->m_pxSoundEvent =
        (Asura_Sound_Event *)Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x920b400b, false);    // "code_marge_pain"
    pxStartJumpMove->m_pxSoundEvent =
        (Asura_Sound_Event *)Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x9208d163, false);    // "code_marge_jump"

    s_xList.AddToList(this);
    ((Asura_Entity_Client *)this)->AddToUpdateableList();
}

Simp_ClientActor_BuddyMarge::~Simp_ClientActor_BuddyMarge()
{
    s_xList.RemoveFromList(this);

    ((Asura_Entity_Client *)this)->RemoveFromUpdateableList(false);
}

// Creates the three hair effects (outlined with Marge's line ID) and the necklace or hair band, and attaches them to
// the model. A failed hair link marks all three hair effects -2.
void Simp_ClientActor_BuddyMarge::CreateHairAndNecklacePFX()
{
    unsigned int uMargeHairLineID = (Simp_SpecialFX::GetLineID(m_xShapeInstance.m_pxAnimation) << 8) | 93;

    m_iMargeHair1PFXID = Simp_PFX_ParticleObject::Create(axMARGE_HAIR1_PFX_POSITIONS, 2, 0x69f8ce38, 15);    // "MargeHairBlobby_E"
    m_iMargeHair2PFXID = Simp_PFX_ParticleObject::Create(axMARGE_HAIR2_PFX_POSITIONS, 3, 0x69f8ce38, 15);    // "MargeHairBlobby_E"
    m_iMargeHair3PFXID = Simp_PFX_ParticleObject::Create(axMARGE_HAIR3_PFX_POSITIONS, 1, 0x69f8ce38, 15);    // "MargeHairBlobby_E"

    ((Simp_PFX_Effect *)Asura_PFX_System::s_xHandler.GetEffect(m_iMargeHair1PFXID))->m_uOutlineID = uMargeHairLineID;
    ((Simp_PFX_Effect *)Asura_PFX_System::s_xHandler.GetEffect(m_iMargeHair2PFXID))->m_uOutlineID = uMargeHairLineID;
    ((Simp_PFX_Effect *)Asura_PFX_System::s_xHandler.GetEffect(m_iMargeHair3PFXID))->m_uOutlineID = uMargeHairLineID;

    Simp_AnimationAttachment_PFX *pxHair1Attachment = new Simp_AnimationAttachment_PFX(m_iMargeHair1PFXID, true);
    Simp_AnimationAttachment_PFX *pxHair2Attachment = new Simp_AnimationAttachment_PFX(m_iMargeHair2PFXID, true);
    Simp_AnimationAttachment_PFX *pxHair3Attachment = new Simp_AnimationAttachment_PFX(m_iMargeHair3PFXID, true);

    bool bHair1Success = pxHair1Attachment->LinkAttachment(m_xShapeInstance.m_pxAnimation, 0x05e73c8f, true);    // "hair1"
    bool bHair2Success = pxHair2Attachment->LinkAttachment(m_xShapeInstance.m_pxAnimation, 0x05e73c90, true);    // "hair2"
    bool bHair3Success = pxHair3Attachment->LinkAttachment(m_xShapeInstance.m_pxAnimation, 0x05e73c91, true);    // "hair3"

    if (!bHair1Success || !bHair2Success || !bHair3Success) {
        m_iMargeHair1PFXID = -2;
        m_iMargeHair2PFXID = -2;
        m_iMargeHair3PFXID = -2;
    } else {
        pxHair1Attachment->SetID(50018);
        pxHair2Attachment->SetID(50018);
        pxHair3Attachment->SetID(50018);
    }

    unsigned int uNecklaceMarker;

    // Hair band on the "marge_nq" skin (linked to the first hair bone), necklace otherwise.
    if (m_xShapeInstance.m_pxAnimation && m_xShapeInstance.m_pxAnimation->Skin &&
        m_xShapeInstance.m_pxAnimation->Skin->m_uNameHashID == 0x0e7fd626) {   // "marge_nq"
        m_iMargeNecklacePFXID = Simp_PFX_ParticleObject::Create(axMARGE_HAIRBAND_PFX_POSITIONS, 13, 0xeee0a84f, 15);    // "MargePearls2_E"
        uNecklaceMarker = 0x05e73c8f;    // "hair1"
    } else {
        m_iMargeNecklacePFXID = Simp_PFX_ParticleObject::Create(axMARGE_NECKLACE_PFX_POSITIONS, 12, 0xeee0a84f, 15);    // "MargePearls2_E"
        uNecklaceMarker = 0x309cd176;    // "necklace"
    }

    Simp_AnimationAttachment_PFX *pxNecklaceAttachment = new Simp_AnimationAttachment_PFX(m_iMargeNecklacePFXID, true);
    if (!pxNecklaceAttachment->LinkAttachment(m_xShapeInstance.m_pxAnimation, uNecklaceMarker, true)) {
        m_iMargeNecklacePFXID = -1;
    } else {
        pxNecklaceAttachment->SetID(50019);
    }
}

// Always a buddy when the flag is set, otherwise whatever the actor says.
bool Simp_ClientActor_BuddyMarge::IsBuddy(bool bCheck) const
{
    if (bCheck) return true;
    return Simp_ClientEntity_Actor::IsBuddy(bCheck);
}

// Attaches Maggie through the on-model animation system and plays her animation.
void Simp_ClientActor_BuddyMarge::Update()
{
    Simp_ClientEntity_Actor::Update();

    if (!m_pxMaggieAnimation) {
        m_pxMaggieAnimation = Simp_OnModelAnimation_System::MargeAttachMaggie(m_xShapeInstance.m_pxAnimation);
        Asura_AnimationController_Animation *pxController = m_pxMaggieAnimation->CreateControllerAnimation(
            0x63af3186, 0x10009, 16, 0x63af3186, new Asura_AnimationBlend_AnimatedTween(0.2f, false), 0);    // "maggie_marge_idle"
        if (pxController)
            pxController->ChangeState(Asura_AnimationController_Animation::PLAYING);
    }

    if (m_iMargeHair1PFXID == -1 && m_xShapeInstance.m_pxAnimation)
        CreateHairAndNecklacePFX();
}

// Actor's on-model animation, then Marge's eyelashes.
void Simp_ClientActor_BuddyMarge::InitOnModelAnim()
{
    Simp_ClientEntity_Actor::InitOnModelAnim();
    Simp_OnModelAnimation_System::AttachEyelashes(m_xShapeInstance.m_pxAnimation, 0xc0df1866, 50008);    // "marge_eyelashes"
}

// Maggie's on-model animation, with her copy attached (id 50021) to the other camera's animation if there is one.
void Simp_ClientActor_BuddyMarge::UpdateOnModelAnim()
{
    Simp_ClientEntity_Actor::UpdateOnModelAnim();

    Asura_Animation *pxMaggieForOtherCamera = 0;
    if (m_pxAnimForOtherCamera) {
        Asura_AnimationAttachment *pxAttachment = m_pxAnimForOtherCamera->GetAttachmentByID(50021);
        if (pxAttachment)
            pxMaggieForOtherCamera = pxAttachment->GetAttachedAnimation();
    }
    Simp_OnModelAnimation_System::UpdateOnModelAnim(m_pxMaggieAnimation, 0, pxMaggieForOtherCamera, 50022, 0);
}

// Effects are active while Marge is visible.
void Simp_ClientActor_BuddyMarge::OnVisibilityChanged()
{
    bool bInvisible = m_ucInvisibleFlags != 0;

    if (m_iMargeHair1PFXID != -1) {
        {
            Simp_PFX_Effect *pxEffect = (Simp_PFX_Effect *)Asura_PFX_System::s_xHandler.GetEffect(m_iMargeHair1PFXID);
            if (pxEffect) pxEffect->m_bActive = !bInvisible;
        }
        {
            Simp_PFX_Effect *pxEffect = (Simp_PFX_Effect *)Asura_PFX_System::s_xHandler.GetEffect(m_iMargeHair2PFXID);
            if (pxEffect) pxEffect->m_bActive = !bInvisible;
        }
        {
            Simp_PFX_Effect *pxEffect = (Simp_PFX_Effect *)Asura_PFX_System::s_xHandler.GetEffect(m_iMargeHair3PFXID);
            if (pxEffect) pxEffect->m_bActive = !bInvisible;
        }
    }

    if (m_iMargeNecklacePFXID != -1) {
        Simp_PFX_Effect *pxEffect = (Simp_PFX_Effect *)Asura_PFX_System::s_xHandler.GetEffect(m_iMargeNecklacePFXID);
        if (pxEffect) pxEffect->m_bActive = !bInvisible;
    }

    Simp_ClientEntity_Actor::OnVisibilityChanged();
}
