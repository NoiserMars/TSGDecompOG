// AI buddy Homer, client side. The actor sets up his buddy moves; flinch moves share one sound event, jump has its
// own. In its own hashed list and the client updateable list. Always reports itself as a buddy when asked with the
// flag set.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_ClientActor_BuddyViews.h"
#include "Simp_NPC_Moves.h"
#include "Asura_Sound_Event_System.h"
#include "Simp_Entity_Classification.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// The buddy list uses a specialised ctor and dtor.
template <> inline Asura_Hashed_List<Simp_ClientActor_BuddyHomer>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ClientActor_BuddyHomer> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ClientActor_BuddyHomer>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}
Asura_Hashed_List<Simp_ClientActor_BuddyHomer> Simp_ClientActor_BuddyHomer::s_xList;

Simp_ClientActor_BuddyHomer::Simp_ClientActor_BuddyHomer()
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
        (Asura_Sound_Event *)Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x8d56c5b4, false);    // "code_homer_pain"
    pxMediumFlinch->m_pxSoundEvent =
        (Asura_Sound_Event *)Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x8d56c5b4, false);    // "code_homer_pain"
    pxHeavyFlinch->m_pxSoundEvent =
        (Asura_Sound_Event *)Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x8d56c5b4, false);    // "code_homer_pain"
    pxStartJumpMove->m_pxSoundEvent =
        (Asura_Sound_Event *)Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x8d54570c, false);    // "code_homer_jump"

    s_xList.AddToList(this);
    ((Asura_Entity_Client *)this)->AddToUpdateableList();
}

Simp_ClientActor_BuddyHomer::~Simp_ClientActor_BuddyHomer()
{
    s_xList.RemoveFromList(this);

    ((Asura_Entity_Client *)this)->RemoveFromUpdateableList(false);
}

// Always a buddy when the flag is set, otherwise whatever the actor says.
bool Simp_ClientActor_BuddyHomer::IsBuddy(bool bCheck) const
{
    if (bCheck) return true;
    return Simp_ClientEntity_Actor::IsBuddy(bCheck);
}
