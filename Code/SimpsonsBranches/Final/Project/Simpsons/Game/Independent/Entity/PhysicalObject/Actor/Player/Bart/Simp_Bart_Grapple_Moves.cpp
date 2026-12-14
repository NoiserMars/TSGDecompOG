// Bart's grapple moves. Throw / ThrowFall turn him towards his best grapple attractor. Fly pulls him to it (grapple
// beam, particle effect, rumble, looping sound); done when he arrives or stops making progress.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"

// One per engine file; makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Simp_Bart_Grapple_Moves.h"
#include "Simp_PlayerUpgrades.h"
#include "Asura_Physics_Object.h"
#include "Asura_Matrix_3x3.h"
#include "Asura_Maths.h"
#include "Asura_Timers.h"
#include "Asura_Sound_Event_System.h"
#include "Simp_Rumble_System.h"
#include "Asura_PFX_Effect.h"
#include "Asura_Guid.h"

// Simp_Move's header inlines, defined here before any use.
// NOTE: they belong to Simp_Moves.h; defining them there would give that header's other users extra copies.
inline bool Simp_Move::CanBeAborted() const { return false; }
inline unsigned Simp_Move::GetFidgetAnim() const { return 0; }
inline bool Simp_Move::IsMeleeMove() const { return false; }

// Finds a compiled attractor by ID in the attractor system's hashed list; 999 is no attractor.
static inline const Asura_Attractor_Compiled *FindGrappleAttractor(unsigned int uID)
{
    Asura_Attractor_System *pxSystem = Asura_Attractor_System::s_pxInstance;
    if (uID == 999) return 0;
    const Asura_Hashed_List<Asura_Attractor_Compiled> &xList = pxSystem->m_xHandler.m_xAttractorList;
    Asura_Attractor_Compiled *pxAttractor;
    Asura_Hashed_Node<Asura_Attractor_Compiled> *pxNode = xList.m_ppxHeadOfList[uID & (xList.m_uHashSize - 1)];
    for (; pxNode; pxNode = pxNode->m_pxNext) {
        pxAttractor = pxNode->m_pxObject;
        if (uID == pxAttractor->m_uID && !pxNode->m_bDeleted) return pxAttractor;
    }
    return 0;
}

// Common start of every ShouldStart. Needs the grapple upgrade and an owner with a best grapple attractor and no use
// target.
inline bool Simp_Bart_Move_Grapple::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move::ShouldStart(pxStartMsg)) return false;
    if (!Simp_PlayerUpgrades::m_xFlags.m_bGrapplePermitted) return false;
    const Simp_ClientEntity_Bart *pxBart = static_cast<const Simp_ClientEntity_Bart *>(m_pxParentSystem->GetOwner());
    if (!pxBart) return false;
    if (pxBart->m_uBestGrappleAttractorID == 0) return false;   // NOTE: written as == 0, as the original build needs
    return pxBart->m_uUseGuid == ASURA_GUID_UNREGISTERED;
}

// Common start of every Start.
inline bool Simp_Bart_Move_Grapple::Start(const Simp_Msg_Move_Start *pxStartMsg)
{
    Simp_ClientEntity_Bart *pxBart = static_cast<Simp_ClientEntity_Bart *>(m_pxParentSystem->GetOwner());
    if (!pxBart) return false;
    pxBart->RequestBartman();
    return Simp_Move::Start(pxStartMsg);
}

// Position of the best grapple attractor's selected node (owner is re-read and re-tested).
inline bool Simp_Bart_Move_Grapple::GetGrappleAttractorPosition(Asura_Vector_3 &xPosition) const
{
    return GetGrappleAttractorPosition(static_cast<const Simp_ClientEntity_Bart *>(m_pxParentSystem->GetOwner()), xPosition);
}

// Same, for an owner passed in by the caller.
inline bool Simp_Bart_Move_Grapple::GetGrappleAttractorPosition(const Simp_ClientEntity_Bart *pxBart, Asura_Vector_3 &xPosition) const
{
    if (!pxBart) return false;
    const Asura_Attractor_Compiled *pxAttractor = FindGrappleAttractor(pxBart->m_uBestGrappleAttractorID);
    if (!pxAttractor) return false;
    const Asura_Attractor_Node_Data *pxNode = &pxAttractor->m_axNodes[pxBart->m_uGrappleAttractorNode];
    if (!pxNode) return false;
    xPosition = pxNode->m_xPosition;
    return true;
}

// Stay where Bart is, turned (about the vertical axis) towards the grapple attractor.
inline void Simp_Bart_Move_Grapple::FaceGrappleAttractor()
{
    Simp_ClientEntity_Bart *pxBart = static_cast<Simp_ClientEntity_Bart *>(m_pxParentSystem->GetOwner());
    if (pxBart)
    {
        const Asura_Vector_3 *pxPosition = pxBart->GetCurrentPosition();
        Asura_Vector_3 xGrapplePos;
        if (GetGrappleAttractorPosition(xGrapplePos))
        {
            Asura_Vector_3 xDirection = xGrapplePos - *pxPosition;
            xDirection.y = 0.0f;
            Asura_Matrix_3x3 xOrientation;
            Asura_Maths::OrientationFromDirection(xOrientation, xDirection);
            SetTargetPosAndOri(*pxPosition, xOrientation);
        }
    }
}

Simp_Move *Simp_Bart_Move_Grapple::Update()
{
    Simp_ClientEntity_Bart *pxBart = static_cast<Simp_ClientEntity_Bart *>(m_pxParentSystem->GetOwner());
    if (pxBart)
    {
        pxBart->RequestBartman();
    }
    return Simp_Move::Update();
}

Simp_Bart_Move_GrappleThrow::Simp_Bart_Move_GrappleThrow(Simp_Movement_System *pxParentSystem)
    : Simp_Bart_Move_Grapple(pxParentSystem, 0x9d40e32d)    // "Simp_Bart_Move_GrappleThrow"
{
    m_uAnimID = 185;
    m_bUseAnimDuration = true;
}

bool Simp_Bart_Move_GrappleThrow::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Bart_Move_Grapple::ShouldStart(pxStartMsg)) return false;
    return m_pxParentSystem->GetOwner()->m_bGrappleRequested;
}

bool Simp_Bart_Move_GrappleThrow::Start(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Bart_Move_Grapple::Start(pxStartMsg)) return false;
    FaceGrappleAttractor();
    return true;
}

Simp_Bart_Move_GrappleThrowFall::Simp_Bart_Move_GrappleThrowFall(Simp_Movement_System *pxParentSystem)
    : Simp_Bart_Move_Grapple(pxParentSystem, 0x7ec15c28)    // "Simp_Bart_Move_GrappleThrowFall"
{
    m_uAnimID = 184;
    m_bUseAnimDuration = true;
}

bool Simp_Bart_Move_GrappleThrowFall::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Bart_Move_Grapple::ShouldStart(pxStartMsg)) return false;
    return m_pxParentSystem->GetOwner()->m_bGrappleRequested;
}

bool Simp_Bart_Move_GrappleThrowFall::Start(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Bart_Move_Grapple::Start(pxStartMsg)) return false;
    FaceGrappleAttractor();
    return true;
}

Simp_Bart_Move_GrappleFly::Simp_Bart_Move_GrappleFly(Simp_Movement_System *pxParentSystem)
    : Simp_Bart_Move_Grapple(pxParentSystem, 0x438f2e7a), m_fStuckTimer(0.0f), m_fLastDistanceToAttractorSquared(0.0f),    // "Simp_Bart_Move_GrappleFly"
      m_iBartmanGrappleSoundLoopHandle(-1)
{
    m_uAnimID = 186;
    m_fMovementSpeed = 10.0f;
}

bool Simp_Bart_Move_GrappleFly::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    return Simp_Bart_Move_Grapple::ShouldStart(pxStartMsg);
}

bool Simp_Bart_Move_GrappleFly::Start(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Bart_Move_Grapple::Start(pxStartMsg)) return false;
    Simp_ClientEntity_Bart *pxBart = static_cast<Simp_ClientEntity_Bart *>(m_pxParentSystem->GetOwner());
    if (!pxBart) return false;
    Asura_Vector_3 xGrapplePos;
    if (!GetGrappleAttractorPosition(pxBart, xGrapplePos)) return false;
    Asura_PFX_Entity_Effect::Create(xGrapplePos, Asura_Maths::IdentityMatrix3x3, 0x1d110977, 0, 15);    // "Bart_Grapple_E"
    Simp_Rumble_System::PlayRumble(SIMP_RUMBLE_EFFECT_HUD_LIGHT_SHORT, pxBart->Guid);
    pxBart->CreateGrappleBeam(xGrapplePos);
    SetTargetPosAndOri(xGrapplePos, *pxBart->GetCurrentOrientation());
    m_fStuckTimer = 0.0f;
    m_fLastDistanceToAttractorSquared = (xGrapplePos - *pxBart->GetCurrentPosition()).MagnitudeSquared();
    Asura_Sound_Event_System::PlayEvent(Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x85b605c5, false), 0,    // "char_bart_grapple_connect"
                                        &xGrapplePos, 1.0f);
    const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x5e7426e4, false);    // "char_bart_grapple_travel_lp"
    Asura_Sound_Event_System::PlayEvent(pxEvent, &m_iBartmanGrappleSoundLoopHandle, pxBart->GetCurrentPosition(), 1.0f);
    return true;
}

// Keeps the move alive (both timers at 1e30). Counts how long Bart's velocity along the line to the attractor stays
// under 5 units/s, and sets the stuck timer to its finishing value as soon as the distance grows.
Simp_Move *Simp_Bart_Move_GrappleFly::Update()
{
    m_fAbortTimer = 1.0e30f;
    m_fMovementTimer = 1.0e30f;
    Simp_ClientEntity_Bart *pxBart = static_cast<Simp_ClientEntity_Bart *>(m_pxParentSystem->GetOwner());
    Asura_Physics_Object *pxPhysics = pxBart ? pxBart->m_pxDynamicObject : 0;
    if (!pxPhysics) return 0;
    Asura_Vector_3 xLinVelocity;
    Asura_Vector_3 xAngVelocity;
    pxPhysics->GetVelocities(xLinVelocity, xAngVelocity);
    Asura_Vector_3 xToAttractor = m_xTargetPosition - *pxBart->GetCurrentPosition();
    Asura_Vector_3 xDirection = xToAttractor;
    xDirection.Normalise();
    xLinVelocity = xDirection * (xDirection * xLinVelocity);
    if (xLinVelocity.MagnitudeSquared() < 25.0f)
    {
        m_fStuckTimer += Asura_Timers::GetGameTimeSlice();
    }
    else
    {
        m_fStuckTimer = 0.0f;
    }
    float fNewDistanceToAttractorSquared = xToAttractor.MagnitudeSquared();
    if (fNewDistanceToAttractorSquared > m_fLastDistanceToAttractorSquared)
    {
        m_fStuckTimer = 0.1f;
    }
    else
    {
        m_fLastDistanceToAttractorSquared = fNewDistanceToAttractorSquared;
    }
    return Simp_Bart_Move_Grapple::Update();
}

bool Simp_Bart_Move_GrappleFly::HasFinished() const
{
    if (m_fStuckTimer >= 0.1f)
    {
        return true;
    }
    const Simp_ClientEntity_Bart *pxBart = static_cast<const Simp_ClientEntity_Bart *>(m_pxParentSystem->GetOwner());
    if (!pxBart) return true;
    return m_xTargetPosition.ApproximatelyEquals(*pxBart->GetCurrentPosition(), 0.25f);
}

void Simp_Bart_Move_GrappleFly::Finish()
{
    Simp_ClientEntity_Bart *pxBart = static_cast<Simp_ClientEntity_Bart *>(m_pxParentSystem->GetOwner());
    Asura_Sound_Event_System::Stop(m_iBartmanGrappleSoundLoopHandle);
    if (pxBart)
    {
        const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x7010d0cf, false);    // "char_bart_grapple_travel_stp"
        Asura_Sound_Event_System::PlayEvent(pxEvent, 0, pxBart->GetCurrentPosition(), 1.0f);
        pxBart->DestroyGrappleBeam();
    }
    Simp_Move::Finish();
}

// Finish's work, ending in the base Abort.
void Simp_Bart_Move_GrappleFly::Abort()
{
    Simp_ClientEntity_Bart *pxBart = static_cast<Simp_ClientEntity_Bart *>(m_pxParentSystem->GetOwner());
    Asura_Sound_Event_System::Stop(m_iBartmanGrappleSoundLoopHandle);
    if (pxBart)
    {
        const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x7010d0cf, false);    // "char_bart_grapple_travel_stp"
        Asura_Sound_Event_System::PlayEvent(pxEvent, 0, pxBart->GetCurrentPosition(), 1.0f);
        pxBart->DestroyGrappleBeam();
    }
    Simp_Move::Abort();
}
