// AI buddy Lisa, client side. Buddy move set (flinch moves share one sound event, jump has its own). Once her
// anim exists she creates her necklace particle effect and attaches it to the model; active while she's visible.
// On-model anim goes through the on-model animation system.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
// NOTE: defined before the necklace table's header so it's constructed before the table.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Simp_Lisa_PFXData.h"
#include "Simp_ClientActor_BuddyLisa.h"
#include "Simp_NPC_Moves.h"
#include "Asura_Sound_Event_System.h"
#include "Simp_PFX_ParticleObject.h"
#include "Simp_AnimationAttachment.h"
#include "Simp_OnModelAnimation_System.h"
#include "Simp_Entity_Classification.h"

// The buddy list uses a specialised ctor and dtor.
template <> inline Asura_Hashed_List<Simp_ClientActor_BuddyLisa>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ClientActor_BuddyLisa> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ClientActor_BuddyLisa>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}
Asura_Hashed_List<Simp_ClientActor_BuddyLisa> Simp_ClientActor_BuddyLisa::s_xList;

Simp_ClientActor_BuddyLisa::Simp_ClientActor_BuddyLisa()
    : m_iLisaNecklacePFXID(-1)
{
    Classification = SIMP_ENTITYCLASS_NPC;

    m_uCurrentAnimTablePage = 0;

    m_bClientControlsShapeSkinAndAnim = true;
    // Same flag bit the player Lisa sets.
    m_uFlags |= 0x80;

    SetupBuddyMoves();

    // Flinch and jump moves the actor set up.
    Simp_Move_LightFlinch *pxLightFlinch = (Simp_Move_LightFlinch *)m_pxMovementSystem->GetMove(0xc6b8b83e);    // "Simp_Move_LightFlinch"
    Simp_Move_MediumFlinch *pxMediumFlinch = (Simp_Move_MediumFlinch *)m_pxMovementSystem->GetMove(0x4bfd272d);    // "Simp_Move_MediumFlinch"
    Simp_Move_HeavyFlinch *pxHeavyFlinch = (Simp_Move_HeavyFlinch *)m_pxMovementSystem->GetMove(0xdf352b2f);    // "Simp_Move_HeavyFlinch"
    Simp_NPC_Move_Jump *pxStartJumpMove = (Simp_NPC_Move_Jump *)m_pxMovementSystem->GetMove(0xe4fed4b8);    // "Simp_NPC_Move_Jump"

    // NOTE: the sound-event lookup returns a const pointer, so the stores cast.
    pxLightFlinch->m_pxSoundEvent =
        (Asura_Sound_Event *)Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xc110ee38, false);    // "code_lisa_pain"
    pxMediumFlinch->m_pxSoundEvent =
        (Asura_Sound_Event *)Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xc110ee38, false);    // "code_lisa_pain"
    pxHeavyFlinch->m_pxSoundEvent =
        (Asura_Sound_Event *)Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xc110ee38, false);    // "code_lisa_pain"
    pxStartJumpMove->m_pxSoundEvent =
        (Asura_Sound_Event *)Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xc10e7f90, false);    // "code_lisa_jump"

    s_xList.AddToList(this);
    ((Asura_Entity_Client *)this)->AddToUpdateableList();
}

Simp_ClientActor_BuddyLisa::~Simp_ClientActor_BuddyLisa()
{
    s_xList.RemoveFromList(this);

    ((Asura_Entity_Client *)this)->RemoveFromUpdateableList(false);
}

// Always a buddy when the flag is set, otherwise whatever the actor says.
bool Simp_ClientActor_BuddyLisa::IsBuddy(bool bCheck) const
{
    if (bCheck) return true;
    return Simp_ClientEntity_Actor::IsBuddy(bCheck);
}

// Initialises the on-model animation once and remembers whether it worked.
void Simp_ClientActor_BuddyLisa::InitOnModelAnim()
{
    if (!m_bOnModelAnimInitialised)
        m_bOnModelAnimInitialised = Simp_OnModelAnimation_System::InitLisaOnModelAnim(m_xShapeInstance.m_pxAnimation,
                                                                                     Guid, &m_pxAnimForOtherCamera);
}

void Simp_ClientActor_BuddyLisa::UpdateOnModelAnim()
{
    Simp_OnModelAnimation_System::UpdateOnModelAnim(m_xShapeInstance.m_pxAnimation, m_uOnModelAnimHash,
                                                    m_pxAnimForOtherCamera, 50015, this);
}

// Creates the necklace effect once the animation exists and attaches it to the model.
void Simp_ClientActor_BuddyLisa::Update()
{
    Simp_ClientEntity_Actor::Update();

    if (m_iLisaNecklacePFXID == -1 && m_xShapeInstance.m_pxAnimation) {
        m_iLisaNecklacePFXID = Simp_PFX_ParticleObject::Create(axLISA_NECKLACE_PFX_POSITIONS, 13, 0xe766e360, 15);    // "LisaPearls2_E"
        Simp_AnimationAttachment_PFX *pxAttachment = new Simp_AnimationAttachment_PFX(m_iLisaNecklacePFXID, true);
        if (!pxAttachment->LinkAttachment(m_xShapeInstance.m_pxAnimation, 0x6fb5beaa, true)) {    // "lisa_necklace"
            m_iLisaNecklacePFXID = -2;
        } else {
            pxAttachment->SetID(50017);
        }
    }
}

// Necklace effect is active while Lisa is visible.
void Simp_ClientActor_BuddyLisa::OnVisibilityChanged()
{
    if (m_iLisaNecklacePFXID != -1) {
        Simp_PFX_Effect *pxEffect = (Simp_PFX_Effect *)Asura_PFX_System::s_xHandler.GetEffect(m_iLisaNecklacePFXID);
        if (pxEffect) {
            pxEffect->m_bActive = !m_ucInvisibleFlags;
        }
    }

    Simp_ClientEntity_Actor::OnVisibilityChanged();
}
