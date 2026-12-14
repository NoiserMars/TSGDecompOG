// Bart's wire grab moves. A wire is a wire attractor. Bartman catches it with his wire grab marker from a jump,
// hangs, slides forward while the way ahead is clear, stops, turns round, drops off. All wire grab moves keep the
// Bartman costume and the wire grab object out, and end at the wire's ends.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"

// One of these per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Simp_Bart_WireGrab_Moves.h"
#include "Simp_ClientEntity_Bart.h"
#include "Simp_Movement_System.h"
#include "Simp_PlayerUpgrades.h"
#include "Asura_Chunk_Attractors.h"
#include "Asura_Physics_Object.h"
#include "Asura_Physics_System.h"
#include "Asura_Collision_Object.h"
#include "Asura_OBB.h"
#include "Asura_Animation.h"
#include "Asura_AnimationController_Animation.h"
#include "Asura_Sound_Event_System.h"
#include "Asura_Matrix_3x3.h"
#include "Asura_Vector_2.h"
#include "Asura_Maths.h"
#include "Asura_Maths_Scalar.h"
#include "Asura_Quat_FromMatrix.h"
#include "Asura_Quat_Slerp.h"
#include "Asura_Random.h"
#include "Asura_Timers.h"

// The shape instance's animation.
inline Asura_Animation *Asura_Shape_Instance::GetAnimation() { return m_pxAnimation; }

// Jump exit test from the attractor move, also inline; the wire grab moves' tables refer to it.
inline bool Simp_Move_Attractor::CanJumpExitUp() const
{
    return true;
}

// Aligned matrix from a matrix: rows transposed into the columns.
inline Asura_AMatrix3x3::Asura_AMatrix3x3(const Asura_Matrix_3x3 &xMatrix)
{
    FromMat3(xMatrix);
}

// Rotates towards xInput2 from this one by fDist.
inline void Asura_Quat::Slerp(const Asura_Quat &xInput2, float fDist)
{
    Asura_Quat xTempQuat = *this;
    Slerp(xTempQuat, xInput2, fDist);
}

// Where Bart's wire grab marker is, for the attractor sort callback.
static Asura_Vector_3 g_xWireGrabPosForSortCallback;

// Every wire grab move ignores gravity, holds Bart's wire grab marker to the wire and keeps the camera behind him.
Simp_Bart_Move_WireGrab::Simp_Bart_Move_WireGrab(Simp_Movement_System *pxParentSystem, unsigned int uHash)
    : Simp_Move_Attractor(pxParentSystem, uHash)
{
    m_xAttractorDir.x = 0.0f;
    m_xAttractorDir.y = 0.0f;
    m_xAttractorDir.z = 1.0f;
    m_uOffsetMarkerID = 0xc4627051;    // "wiregrab"
    m_bCorrectToAttractorLine = true;
    m_bLockCameraBehindPlayer = true;
    m_bIgnoreGravity = true;
    m_bResetPosing = true;
}

// Bartman's wire grab marker must be on a wire, not too near the end he faces. The move then remembers the marker's
// point on the wire and the direction along the wire he faces.
bool Simp_Bart_Move_WireGrab::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_PlayerUpgrades::m_xFlags.m_bBartmanPermitted)
        return false;

    if (!Simp_Move::ShouldStart(pxStartMsg))
        return false;

    Simp_ClientEntity_Actor *pxOwner = m_pxParentSystem->GetOwner();
    if (!pxOwner)
        return false;

    if (!pxOwner->m_xShapeInstance.GetMarkerLocationFromHash(0xc4627051, &g_xWireGrabPosForSortCallback, 0, true, -1))    // "wiregrab"
        return false;

    const Asura_Attractor_Compiled *pxAttractor =
        m_pxParentSystem->GetBestCachedAttractor(0xc4627051, 0, WireGrabSortCallback);    // "wiregrab"
    if (!pxAttractor)
        return false;

    if (!pxAttractor->Contains(g_xWireGrabPosForSortCallback, 0.0f, 0.0f))
        return false;

    float fDistanceAlongAxis;
    pxAttractor->GetRelativePosition(g_xWireGrabPosForSortCallback, 0.0f, &fDistanceAlongAxis, &m_xAttractorPos, 0, 0,
                                     true);

    Asura_Vector_3 xAxisDir;
    pxAttractor->GetAxisDirection(xAxisDir);

    const Asura_Matrix_3x3 &xActorOri = *pxOwner->GetCurrentOrientation();
    Asura_Vector_3 xActorDir(xActorOri.Element[0][2], 0.0f, xActorOri.Element[2][2]);

    float fDot = xAxisDir * xActorDir;
    if (fDot > 0.0f) {
        float fAxisLength = pxAttractor->GetAxisLength();
        if (fDistanceAlongAxis > fAxisLength - 0.4f)
            return false;
    } else if (fDistanceAlongAxis < 0.4f) {
        return false;
    }

    m_xAttractorDir = xAxisDir * Asura_Maths::Sign(fDot);
    SetPendingAttractor(pxAttractor->m_uID);

    return true;
}

// Puts the Bartman costume and the wire grab object on.
bool Simp_Bart_Move_WireGrab::Start(const Simp_Msg_Move_Start *pxStartMsg)
{
    Simp_ClientEntity_Bart *pxBart = (Simp_ClientEntity_Bart *)m_pxParentSystem->GetOwner();
    if (!pxBart)
        return false;

    pxBart->RequestBartman();
    pxBart->RequestWireGrab(MoveDisplaysSparks());

    return Simp_Move_Attractor::Start(pxStartMsg);
}

// Finished once the wire grab marker leaves the wire or nears the end Bart faces.
bool Simp_Bart_Move_WireGrab::HasFinished() const
{
    Simp_ClientEntity_Actor *pxOwner = m_pxParentSystem->GetOwner();
    Asura_Vector_3 xWireGrabPos;
    if (!pxOwner || !pxOwner->m_xShapeInstance.GetMarkerLocationFromHash(0xc4627051, &xWireGrabPos, 0, true, -1))    // "wiregrab"
        return true;

    Asura_Attractor_Compiled *pxAttractor = GetAttractor();
    if (!pxAttractor->Contains(xWireGrabPos, 0.0f, 0.0f))
        return true;

    float fDistanceAlongAxis;
    pxAttractor->GetRelativePosition(xWireGrabPos, 0.0f, &fDistanceAlongAxis, 0, 0, 0, true);

    Asura_Vector_3 xAxisDir;
    pxAttractor->GetAxisDirection(xAxisDir);

    const Asura_Matrix_3x3 &xActorOri = *pxOwner->GetCurrentOrientation();
    Asura_Vector_3 xActorDir(xActorOri.Element[0][2], 0.0f, xActorOri.Element[2][2]);

    if (xAxisDir * xActorDir > 0.0f) {
        float fAxisLength = pxAttractor->GetAxisLength();
        if (fDistanceAlongAxis > fAxisLength - 0.4f)
            return true;
    } else if (fDistanceAlongAxis < 0.4f) {
        return true;
    }

    return Simp_Move_Attractor::HasFinished();
}

// Wires that contain the marker come first; between two of those, the one nearer the marker.
int Simp_Bart_Move_WireGrab::WireGrabSortCallback(const void *pxA, const void *pxB)
{
    const Asura_Attractor_Compiled *pxAttractor0 = *(const Asura_Attractor_Compiled *const *)pxA;
    const Asura_Attractor_Compiled *pxAttractor1 = *(const Asura_Attractor_Compiled *const *)pxB;

    if (!pxAttractor0->Contains(g_xWireGrabPosForSortCallback, 0.0f, 0.0f))
        return 1;
    if (!pxAttractor1->Contains(g_xWireGrabPosForSortCallback, 0.0f, 0.0f))
        return -1;

    float fDist0, fDist1;
    pxAttractor0->GetRelativePosition(g_xWireGrabPosForSortCallback, 0.0f, 0, 0, &fDist0, 0, true);
    pxAttractor1->GetRelativePosition(g_xWireGrabPosForSortCallback, 0.0f, 0, 0, &fDist1, 0, true);

    return fDist0 < fDist1 ? -1 : 1;
}

// The animation's velocity turned along the wire, corrected towards the wire.
void Simp_Bart_Move_WireGrab::GetVelocity(Asura_Vector_3 &xVelocity) const
{
    Simp_ClientEntity_Actor *pxOwner = m_pxParentSystem->GetOwner();
    if (!pxOwner)
        return;

    xVelocity.x = xVelocity.y = xVelocity.z = 0.0f;

    Asura_Animation *pxAnimation = pxOwner->m_xShapeInstance.GetAnimation();
    if (pxAnimation) {
        if (pxAnimation->GetVelocity(xVelocity)) {
            Asura_Matrix_3x3 xAttractorOri;
            Asura_Maths::OrientationFromDirection(xAttractorOri, m_xAttractorDir);
            xVelocity = xVelocity * xAttractorOri;
        }
    }

    xVelocity *= 1.0f;
    ApplyAttractorVelocityCorrection(xVelocity);
}

// Keeps the Bartman costume on.
Simp_Move *Simp_Bart_Move_WireGrab::Update()
{
    Simp_Move *pxNextMove = Simp_Move::Update();

    Simp_ClientEntity_Bart *pxBart = (Simp_ClientEntity_Bart *)m_pxParentSystem->GetOwner();
    if (pxBart)
        pxBart->RequestBartman();

    return pxNextMove;
}

// Puts the wire grab object away.
void Simp_Bart_Move_WireGrab::Abort()
{
    Simp_Move_Attractor::Abort();

    Simp_ClientEntity_Bart *pxBart = (Simp_ClientEntity_Bart *)m_pxParentSystem->GetOwner();
    if (pxBart)
        pxBart->DismissWireGrab();
}

// Puts the wire grab object away.
void Simp_Bart_Move_WireGrab::Finish()
{
    Simp_Move_Attractor::Finish();

    Simp_ClientEntity_Bart *pxBart = (Simp_ClientEntity_Bart *)m_pxParentSystem->GetOwner();
    if (pxBart)
        pxBart->DismissWireGrab();
}

// Along the wire's axis on the side Bart faces, flat.
inline void Simp_Bart_Move_WireGrab::GetTargetOrient(Asura_Matrix_3x3 &xOrient)
{
    Simp_ClientEntity_Actor *pxOwner = m_pxParentSystem->GetOwner();
    if (pxOwner) {
        Asura_Attractor_Compiled *pxAttractor = GetAttractor();
        if (pxAttractor) {
            Asura_Matrix_3x3 xActorOri = *pxOwner->GetCurrentOrientation();
            Asura_Vector_3 xActorDir(xActorOri.Element[0][2], xActorOri.Element[1][2], xActorOri.Element[2][2]);
            Asura_Vector_3 xAxisDir;
            pxAttractor->GetAxisDirection(xAxisDir);
            Asura_Vector_3 xFacingDir = xAxisDir * Asura_Maths::Sign(xAxisDir * xActorDir);
            Asura_Vector_3 xDir(xFacingDir.x, 0.0f, xFacingDir.z);
            Asura_Maths::OrientationFromDirection(xOrient, xDir);
        }
    }
}

// The stick tests: forward, hard left, hard right, pushed at all.
inline bool Simp_Bart_Move_WireGrab::IsPushingForward() const
{
    Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)m_pxParentSystem->GetOwner();
    if (!pxPlayer)
        return false;
    Asura_Vector_2 xInput;
    xInput = pxPlayer->m_xMovementStickDirection;
    return xInput.y >= 0.707f;
}

inline bool Simp_Bart_Move_WireGrab::IsPushingLeft() const
{
    Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)m_pxParentSystem->GetOwner();
    if (!pxPlayer)
        return false;
    Asura_Vector_2 xInput;
    xInput = pxPlayer->m_xMovementStickDirection;
    return xInput.x <= -0.9f;
}

inline bool Simp_Bart_Move_WireGrab::IsPushingRight() const
{
    Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)m_pxParentSystem->GetOwner();
    if (!pxPlayer)
        return false;
    Asura_Vector_2 xInput;
    xInput = pxPlayer->m_xMovementStickDirection;
    return xInput.x >= 0.9f;
}

inline bool Simp_Bart_Move_WireGrab::IsPushingStick() const
{
    Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)m_pxParentSystem->GetOwner();
    if (!pxPlayer)
        return false;
    Asura_Vector_2 xInput;
    xInput = pxPlayer->m_xMovementStickDirection;
    return !(xInput.Magnitude() < 0.01f);
}

// Catching the wire from a jump. The ctor keeps the base move's flag store ahead of its own.
#pragma recon_keep_overwritten_stores on
Simp_Bart_Move_WireGrab_Mount::Simp_Bart_Move_WireGrab_Mount(Simp_Movement_System *pxParentSystem)
    : Simp_Bart_Move_WireGrab(pxParentSystem, 0xa47d2d61)    // "Simp_Bart_Move_WireGrab_Mount"
{
    m_uAnimID = 164;
    m_bCorrectToAttractorLine = false;
    m_fMovementSpeed = 8.0f;
    m_bUseAnimDuration = true;
    m_bUseVelocity = false;
    m_fCheckNextMovesTimer = 0.0f;
}
#pragma recon_keep_overwritten_stores reset

// Bart must be moving, and his wire grab marker heading towards the wire.
bool Simp_Bart_Move_WireGrab_Mount::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Bart_Move_WireGrab::ShouldStart(pxStartMsg))
        return false;

    Simp_ClientEntity_Actor *pxPlayer = m_pxParentSystem->GetOwner();
    if (!pxPlayer)
        return false;

    if (!pxPlayer->m_pxDynamicObject)
        return false;

    Asura_Vector_3 xLinearVelocity;
    Asura_Vector_3 xAngularVelocity;
    pxPlayer->m_pxDynamicObject->GetVelocities(xLinearVelocity, xAngularVelocity);
    if (xLinearVelocity.Magnitude() < 0.01f)
        return false;

    Asura_Vector_3 xWireGrabPos;
    if (!pxPlayer->m_xShapeInstance.GetMarkerLocationFromHash(0xc4627051, &xWireGrabPos, 0, true, -1))    // "wiregrab"
        return false;

    Asura_Vector_3 xDir = m_xAttractorPos - xWireGrabPos;
    if (xDir.Magnitude() < 0.1f)
        return false;

    float fDot = xDir * xLinearVelocity;
    return !(fDot <= 0.01f);
}

// Pulls Bart so his wire grab marker lands on the wire, facing along it.
bool Simp_Bart_Move_WireGrab_Mount::Start(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Bart_Move_WireGrab::Start(pxStartMsg))
        return false;

    Simp_ClientEntity_Actor *pxPlayer = m_pxParentSystem->GetOwner();
    if (!pxPlayer)
        return false;

    Asura_Matrix_3x3 xOrient;
    GetTargetOrient(xOrient);

    Asura_Vector_3 xRelativePos;
    pxPlayer->m_xShapeInstance.GetAnimation()->GetMarkerLocationFromHash(0xc4627051, &xRelativePos, 0, false, -1);    // "wiregrab"
    xRelativePos = xRelativePos * xOrient;

    SetTargetPosAndOri(m_xAttractorPos - xRelativePos, xOrient);

    m_fCheckNextMovesTimer = 0.0f;
    m_bAlwaysCheckNextMoves = false;

    return true;
}

// The next moves are checked from a short time in.
Simp_Move *Simp_Bart_Move_WireGrab_Mount::Update()
{
    m_fCheckNextMovesTimer += Asura_Timers::GetGameTimeSlice();
    if (m_fCheckNextMovesTimer >= 0.4f)
        m_bAlwaysCheckNextMoves = true;

    return Simp_Bart_Move_WireGrab::Update();
}

bool Simp_Bart_Move_WireGrab_Mount::HasFinished() const
{
    return Simp_Bart_Move_WireGrab::HasFinished();
}

// From the start position to the target over the first tenth of the move's animation.
void Simp_Bart_Move_WireGrab_Mount::GetPosition(Asura_Vector_3 &xPosition) const
{
    Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)m_pxParentSystem->GetOwner();

    xPosition = m_xInitialPosition;

    if (pxPlayer) {
        Asura_AnimationController_Animation *pxController =
            pxPlayer->m_xShapeInstance.GetAnimation()->GetControllerAnimationFromHash(m_uControllerAnimationHash);
        if (pxController) {
            float fDistance = Asura_Maths::ClampToRange(10.0f * pxController->GetParametricTimer(), 0.0f, 1.0f);
            xPosition = m_xInitialPosition + (m_xTargetPosition - m_xInitialPosition) * fDistance;
        }
    }
}

// From the start orientation to the target over the first tenth of the move's animation.
void Simp_Bart_Move_WireGrab_Mount::GetOrient(Asura_Matrix_3x3 &xOrient) const
{
    Simp_ClientEntity_Actor *pxPlayer = m_pxParentSystem->GetOwner();
    if (!pxPlayer) {
        m_xInitialOrient.ToMatrix(xOrient);
        return;
    }

    Asura_Quat xCurrentQuat;
    xCurrentQuat.FromMatrix(*pxPlayer->GetCurrentOrientation());

    Asura_AnimationController_Animation *pxController =
        pxPlayer->m_xShapeInstance.GetAnimation()->GetControllerAnimationFromHash(m_uControllerAnimationHash);
    if (pxController) {
        Asura_Quat xInitialQuat;
        xInitialQuat = m_xInitialOrient;
        xInitialQuat.Slerp(m_xTargetOrient, Asura_Maths::ClampToRange(10.0f * pxController->GetParametricTimer(), 0.0f, 1.0f));
        xInitialQuat.ToMatrix(xOrient);
    }
}

// Hanging on the wire.
Simp_Bart_Move_WireGrab_Idle::Simp_Bart_Move_WireGrab_Idle(Simp_Movement_System *pxParentSystem)
    : Simp_Bart_Move_WireGrab(pxParentSystem, 0x57e1058c)    // "Simp_Bart_Move_WireGrab_Idle"
{
    m_uAnimID = 158;
    m_bCorrectToAttractorLine = false;
    m_bAlwaysCheckNextMoves = true;
    m_bAnimatedTween = true;
    m_bLoopAnim = true;
}

// Once the current move has finished.
bool Simp_Bart_Move_WireGrab_Idle::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Bart_Move_WireGrab::ShouldStart(pxStartMsg))
        return false;

    if (m_pxParentSystem->IsMoveInProgress() && !m_pxParentSystem->m_pxCurrentMove->HasFinished())
        return false;

    return true;
}

// Hangs where Bart is, facing along the wire.
bool Simp_Bart_Move_WireGrab_Idle::Start(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Bart_Move_WireGrab::Start(pxStartMsg))
        return false;

    Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)m_pxParentSystem->GetOwner();
    if (!pxPlayer)
        return false;

    pxPlayer->m_uJumpCount = 0;

    Asura_Matrix_3x3 xTargetOrient;
    GetTargetOrient(xTargetOrient);

    Asura_Vector_3 xPos = *pxPlayer->GetCurrentPosition();
    SetTargetPosAndOri(xPos, xTargetOrient);

    return true;
}

bool Simp_Bart_Move_WireGrab_Idle::HasFinished() const
{
    return Simp_Bart_Move_WireGrab::HasFinished();
}

// One of four fidgets.
unsigned int Simp_Bart_Move_WireGrab_Idle::GetFidgetAnim() const
{
    return 159 + Asura_Random::GetIntU() % 4;
}

// Sliding forward along the wire.
Simp_Bart_Move_WireGrab_Forward::Simp_Bart_Move_WireGrab_Forward(Simp_Movement_System *pxParentSystem)
    : Simp_Bart_Move_WireGrab(pxParentSystem, 0x0775520d)    // "Simp_Bart_Move_WireGrab_Forward"
{
    m_uAnimID = 169;
    m_bAlwaysCheckNextMoves = true;
    m_bAnimatedTween = true;
    m_bLoopAnim = true;
    m_iMoveForwardSoundHandle = -1;
}

// While the stick is pushed forward and the way ahead is clear.
bool Simp_Bart_Move_WireGrab_Forward::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Bart_Move_WireGrab::ShouldStart(pxStartMsg))
        return false;

    if (!IsPushingForward())
        return false;

    return IsForwardClear();
}

// Slides from where Bart is, facing along the wire, with the slide sound.
bool Simp_Bart_Move_WireGrab_Forward::Start(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Bart_Move_WireGrab::Start(pxStartMsg))
        return false;

    Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)m_pxParentSystem->GetOwner();
    if (!pxPlayer)
        return false;

    pxPlayer->m_uJumpCount = 0;

    Asura_Matrix_3x3 xTargetOrient;
    GetTargetOrient(xTargetOrient);

    const Asura_Vector_3 *xCurrentPlayerPos = pxPlayer->GetCurrentPosition();
    SetTargetPosAndOri(*xCurrentPlayerPos, xTargetOrient);

    const Asura_Sound_Event *pxSoundEvent = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xc92c7193, false);    // "code_bart_wiregrab_move"
    if (pxSoundEvent)
        Asura_Sound_Event_System::PlayEvent(pxSoundEvent, &m_iMoveForwardSoundHandle, xCurrentPlayerPos, 1.0f);

    return true;
}

// Stops the slide sound.
void Simp_Bart_Move_WireGrab_Forward::Abort()
{
    Simp_Bart_Move_WireGrab::Abort();
    Asura_Sound_Event_System::Stop(m_iMoveForwardSoundHandle);
}

// Stops the slide sound.
void Simp_Bart_Move_WireGrab_Forward::Finish()
{
    Simp_Bart_Move_WireGrab::Finish();
    Asura_Sound_Event_System::Stop(m_iMoveForwardSoundHandle);
}

// The slide sound follows Bart.
Simp_Move *Simp_Bart_Move_WireGrab_Forward::Update()
{
    Simp_Move *pxNextMove = Simp_Bart_Move_WireGrab::Update();

    if (m_iMoveForwardSoundHandle != -1) {
        Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)m_pxParentSystem->GetOwner();
        if (pxPlayer)
            Asura_Sound_Event_System::UpdatePosition(m_iMoveForwardSoundHandle, *pxPlayer->GetCurrentPosition());
    }

    return pxNextMove;
}

// Done once the stick is released or the way ahead is blocked.
bool Simp_Bart_Move_WireGrab_Forward::HasFinished() const
{
    if (!IsPushingForward())
        return true;

    if (!IsForwardClear())
        return true;

    return Simp_Bart_Move_WireGrab::HasFinished();
}

// Bart's box, moved ahead of him (and again), must not hit any dynamic object.
bool Simp_Bart_Move_WireGrab_Forward::IsForwardClear() const
{
    Simp_ClientEntity_Actor *pxOwner = m_pxParentSystem->GetOwner();
    if (!pxOwner)
        return true;

    if (!pxOwner->m_pxDynamicObject)
        return true;

    Asura_Vector_3 xPos = *pxOwner->GetCurrentPosition();
    const Asura_Matrix_3x3 &xOri = *pxOwner->GetCurrentOrientation();
    Asura_Vector_3 xOffset = Asura_Vector_3(0.0f, 0.0f, 0.6f) * xOri;
    xPos += xOffset;

    const Asura_Bounding_Box &xBB = pxOwner->m_pxDynamicObject->GetCollisionObject()->GetBoundingBox();
    xPos.y -= 0.5f * Asura_Vector_3(xBB.MaxX - xBB.MinX, xBB.MaxY - xBB.MinY, xBB.MaxZ - xBB.MinZ).y;

    Asura_OBB xOBB(xBB, Asura_AVector3(xPos), Asura_AMatrix3x3(xOri));
    if (Asura_Physics_System::DoesOBBIntersectDynamicObjects(xOBB, pxOwner->m_pxDynamicObject->GetHandle()))
        return false;

    xOBB.SetCentre(Asura_AVector3(xPos + xOffset));
    return !Asura_Physics_System::DoesOBBIntersectDynamicObjects(xOBB, pxOwner->m_pxDynamicObject->GetHandle());
}

// Stopping on the wire.
Simp_Bart_Move_WireGrab_Stop::Simp_Bart_Move_WireGrab_Stop(Simp_Movement_System *pxParentSystem)
    : Simp_Bart_Move_WireGrab(pxParentSystem, 0x57e5cdba)    // "Simp_Bart_Move_WireGrab_Stop"
{
    m_uAnimID = 170;
    m_bAlwaysCheckNextMoves = true;
    m_bAnimatedTween = true;
}

// Once the current move has finished.
bool Simp_Bart_Move_WireGrab_Stop::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (m_pxParentSystem->IsMoveInProgress() && !m_pxParentSystem->m_pxCurrentMove->HasFinished())
        return false;

    if (!Simp_Bart_Move_WireGrab::ShouldStart(pxStartMsg))
        return false;

    return true;
}

// Stops where Bart is, facing along the wire.
bool Simp_Bart_Move_WireGrab_Stop::Start(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Bart_Move_WireGrab::Start(pxStartMsg))
        return false;

    Simp_ClientEntity_Actor *pxPlayer = m_pxParentSystem->GetOwner();
    if (!pxPlayer)
        return false;

    Asura_Matrix_3x3 xTargetOrient;
    GetTargetOrient(xTargetOrient);

    Asura_Vector_3 xPos = *pxPlayer->GetCurrentPosition();
    SetTargetPosAndOri(xPos, xTargetOrient);

    return true;
}

// Turning round to the left.
Simp_Bart_Move_WireGrab_Turn_Left::Simp_Bart_Move_WireGrab_Turn_Left(Simp_Movement_System *pxParentSystem)
    : Simp_Bart_Move_WireGrab(pxParentSystem, 0x7af3abd1)    // "Simp_Bart_Move_WireGrab_Turn_Left"
{
    m_uAnimID = 171;
    m_bWaitForAnim = true;
    m_bUseVelocity = false;
    m_bAlwaysCheckNextMoves = true;
}

// When the stick is pushed hard left.
bool Simp_Bart_Move_WireGrab_Turn_Left::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Bart_Move_WireGrab::ShouldStart(pxStartMsg))
        return false;

    return IsPushingLeft();
}

// Turning round to the right.
Simp_Bart_Move_WireGrab_Turn_Right::Simp_Bart_Move_WireGrab_Turn_Right(Simp_Movement_System *pxParentSystem)
    : Simp_Bart_Move_WireGrab(pxParentSystem, 0xe3d82f92)    // "Simp_Bart_Move_WireGrab_Turn_Right"
{
    m_uAnimID = 172;
    m_bWaitForAnim = true;
    m_bUseVelocity = false;
    m_bAlwaysCheckNextMoves = true;
}

// When the stick is pushed hard right.
bool Simp_Bart_Move_WireGrab_Turn_Right::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Bart_Move_WireGrab::ShouldStart(pxStartMsg))
        return false;

    Simp_ClientEntity_Player *pxOwner = (Simp_ClientEntity_Player *)m_pxParentSystem->GetOwner();
    if (!pxOwner)
        return false;

    Asura_Vector_2 xInputLength;
    Asura_Vector_2 xInputMovement;
    Asura_Vector_2 xInputDir;
    xInputDir = pxOwner->m_xMovementStickDirection;
    xInputLength = xInputDir;
    if (xInputLength.Magnitude() < 0.01f)
        return false;

    xInputMovement = xInputDir;
    return xInputMovement.x >= 0.9f;
}

// Dropping off the wire.
Simp_Bart_Move_WireGrab_ExitDrop::Simp_Bart_Move_WireGrab_ExitDrop(Simp_Movement_System *pxParentSystem)
    : Simp_Move(pxParentSystem, 0x4be752c5)    // "Simp_Bart_Move_WireGrab_ExitDrop"
{
    m_bIgnoreGravity = true;
    m_bResetPosing = true;
}

// Whether the stick is pulled hard back.
inline bool Simp_Bart_Move_WireGrab_ExitDrop::IsPullingBack() const
{
    Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)m_pxParentSystem->GetOwner();
    if (!pxPlayer)
        return false;
    Asura_Vector_2 xInput;
    xInput = pxPlayer->m_xMovementStickDirection;
    return !(xInput.y > -0.9f);
}

// When the stick is pulled hard back.
bool Simp_Bart_Move_WireGrab_ExitDrop::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move::ShouldStart(pxStartMsg))
        return false;

    return IsPullingBack();
}
