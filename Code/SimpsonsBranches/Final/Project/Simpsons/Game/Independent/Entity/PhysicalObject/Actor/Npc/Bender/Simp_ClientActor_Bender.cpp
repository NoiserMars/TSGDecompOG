// Client half of Bender, an enemy built on the generic client NPC actor. While his current anim is the one with
// his looping sound, the sound event plays at his pos and follows him. Stopped when the anim changes and when he's
// destroyed.
#include "Asura_MemoryManagement_System.h"
#include "Simp_ClientActor_Bender.h"
#include "Asura_AnimationController_Animation.h"
#include "Asura_Sound_Event_System.h"
#include "Simp_Entity_Classification.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Simp_ClientEntity_Actor's header inlines, defined here before any use.
// NOTE: they belong in Simp_ClientEntity_Actor.h, but defining them there would give the other client actors extra
// copies and literals.
inline bool Simp_ClientEntity_Actor::IsJumpPermitted() const { return true; }
inline bool Simp_ClientEntity_Actor::IsPunchRequested() const { return m_bPunchRequested; }
inline bool Simp_ClientEntity_Actor::GetIsTargetable() const { return m_bIsTargetable; }
inline bool Simp_ClientEntity_Actor::IsRequestingAttractor() const { return false; }
inline unsigned int Simp_ClientEntity_Actor::GetDefaultAnim() const { return 0; }
inline bool Simp_ClientEntity_Actor::IsUsingActualHashID() const { return m_bUsingActualHashID; }
inline unsigned int Simp_ClientEntity_Actor::GetCurrentAnimTablePage() const { return m_uCurrentAnimTablePage; }
inline unsigned int Simp_ClientEntity_Actor::GetMovementAnimationGroup() const { return 0xf9d200af; }
inline float Simp_ClientEntity_Actor::GetHeight() const { return 1.0f; }
inline bool Simp_ClientEntity_Actor::CanCurrentlyUseMoves() const { return true; }
inline unsigned int Simp_ClientEntity_Actor::GetFidgetHashID() const { return 0; }
inline void Simp_ClientEntity_Actor::ClearFidgetHash() {}
inline float Simp_ClientEntity_Actor::GetShadowPFXScale() { return -1.0f; }
inline void Simp_ClientEntity_Actor::UpdateMotionAnims() {}

Simp_ClientActor_Bender::Simp_ClientActor_Bender()
{
    m_iSoundHandle = -1;
    Classification = SIMP_ENTITYCLASS_NPC;
    m_uCurrentAnimTablePage = 0;
    m_bClientControlsShapeSkinAndAnim = true;
}

Simp_ClientActor_Bender::~Simp_ClientActor_Bender()
{
    if (m_iSoundHandle != -1)
        Asura_Sound_Event_System::Stop(m_iSoundHandle);
}

// Starts the looping sound when the watched animation plays, moves it with him while it plays, and stops it when
// another animation plays. The NPC update runs last.
// NOTE: the event is looked up in its own statement, before the position is read for the call.
void Simp_ClientActor_Bender::Update()
{
    Asura_AnimationController_Animation *pxController = GetCurrentAnimationController();
    if (pxController && pxController->m_uAnimationHash == 0x0944ee4d) {    // "bender_attack_run"
        if (m_iSoundHandle == -1) {
            const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x84df461b, false);    // "bender_spin_arms"
            Asura_Sound_Event_System::PlayEvent(pxEvent, &m_iSoundHandle, GetCurrentPosition(), 1.0f);
        } else {
            Asura_Sound_Event_System::UpdatePosition(m_iSoundHandle, *GetCurrentPosition());
        }
    } else if (m_iSoundHandle != -1) {
        Asura_Sound_Event_System::Stop(m_iSoundHandle);
    }
    Simp_ClientActor_NPC::Update();
}
