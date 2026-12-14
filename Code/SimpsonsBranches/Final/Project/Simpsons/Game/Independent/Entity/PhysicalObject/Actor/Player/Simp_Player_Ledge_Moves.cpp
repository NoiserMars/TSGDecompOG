// Player ledge moves. Ledge = attractor, player hangs by the hand marker. Enter from a jump, from above or from a
// wall climb. Climbs up when there's room; shuffles along it or round its corners with the stick, as long as the
// buddy isn't in the way.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Simp_Player_Ledge_Moves.h"
#include "Simp_ClientEntity_Player.h"
#include "Simp_Movement_System.h"
#include "Asura_Chunk_Attractors.h"
#include "Asura_Physics_Object.h"
#include "Asura_Physics_System.h"
#include "Asura_Matrix_3x3.h"
#include "Asura_Vector_2.h"
#include "Asura_Maths.h"
#include "Asura_RGBA.h"
#include "Asura_Random.h"
#include "Asura_Timers.h"
#include "Simp_ServerEntity_InteractionTrigger.h"

// Shows a line in the debug display. Release build shows nothing.
static inline void DebugLine(const Asura_Vector_3 &xStart, const Asura_Vector_3 &xEnd, const Asura_RGBA &xColour,
                             float fRenderTime, unsigned int uID)
{
}

bool Simp_Move_Ledge::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move::ShouldStart(pxStartMsg))
        return false;

    const Asura_Attractor_Compiled *pxAttractor;
    {
        const Asura_Attractor_Compiled **ppxAttractors;
        unsigned int uNumAttractors;
        if (!m_pxParentSystem->GetCachedAttractors(0x06215829, AttractorCanBeUsed_Front, 0, &ppxAttractors,    // "ledge"
                                                   &uNumAttractors))
            return false;
        pxAttractor = ppxAttractors[0];
    }

    Simp_ClientEntity_Actor *pxActor = m_pxParentSystem->GetOwner();
    if (!pxActor)
        return false;

    Asura_Matrix_3x3 xActorOri = *pxActor->GetCurrentOrientation();
    Asura_Vector_3 xActorPos = *pxActor->GetCurrentPosition();

    Asura_Vector_3 xNormal;
    pxAttractor->GetNormal(xNormal);
    Asura_Vector_3 xFacingDir(xActorOri.e13, xActorOri.e23, xActorOri.e33);
    if (xNormal * xFacingDir > -0.5f)
        return false;

    // Only from in front of the ledge, within a metre of it.
    Asura_Vector_3 xFlatActorOffset = xActorPos - pxAttractor->m_axNodes[0].m_xPosition;
    xFlatActorOffset.y = 0.0f;
    float fDot = xNormal * xFlatActorOffset;
    if (fDot < 0.0f || fDot > 1.0f)
        return false;

    SetPendingAttractor(pxAttractor->m_uID);

    return true;
}

bool Simp_Move_Ledge::Start(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move_Attractor::Start(pxStartMsg))
        return false;

    const Asura_Attractor_Compiled *pxAttractor = GetAttractor();

    return pxAttractor != 0;
}

// Hand marker has to be on the ledge, with the player facing it and in front of it.
bool Simp_Move_Ledge::AttractorCanBeUsed_Front(const Asura_Attractor_Compiled *const pxAttractor)
{
    Simp_ClientEntity_Actor *pxActor = Simp_Movement_System::GetCallbackActor();

    Asura_Matrix_3x3 *xActorOri = pxActor->GetCurrentOrientation();
    Asura_Vector_3 *xActorPos = pxActor->GetCurrentPosition();

    Asura_Vector_3 xHandPos;
    pxActor->m_xShapeInstance.GetMarkerLocationFromHash(0xe827a5f5, &xHandPos, 0, true, -1);    // "ledgegrab"
    Asura_Vector_3 xFacingDir(xActorOri->e13, xActorOri->e23, xActorOri->e33);
    if (!pxAttractor->Contains(xHandPos, 0.0f, 0.5f))
        return false;

    Asura_Vector_3 xNormal;
    pxAttractor->GetNormal(xNormal);
    if (xNormal * xFacingDir > -0.5f)
        return false;

    Asura_Vector_3 xFlatActorOffset = *xActorPos - pxAttractor->m_axNodes[0].m_xPosition;
    xFlatActorOffset.y = 0.0f;
    float fDot = xNormal * xFlatActorOffset;
    return fDot > 0.0f && fDot < 1.0f;
}

// Player has to stand on the ledge, facing away from its edge, and behind it.
bool Simp_Move_Ledge::AttractorCanBeUsed_Top(const Asura_Attractor_Compiled *const pxAttractor)
{
    Simp_ClientEntity_Actor *pxActor = Simp_Movement_System::GetCallbackActor();

    Asura_Matrix_3x3 *xActorOri = pxActor->GetCurrentOrientation();
    Asura_Vector_3 *xActorPos = pxActor->GetCurrentPosition();

    if (!pxAttractor->Contains(*xActorPos, 0.0f, 1.0f))
        return false;

    Asura_Vector_3 xFacingDir(xActorOri->e13, xActorOri->e23, xActorOri->e33);
    Asura_Vector_3 xNormal;
    pxAttractor->GetNormal(xNormal);
    if (xNormal * xFacingDir < 0.0f)
        return false;

    Asura_Vector_3 xFlatActorOffset = *xActorPos - pxAttractor->m_axNodes[0].m_xPosition;
    xFlatActorOffset.y = 0.0f;
    float fDot = xNormal * xFlatActorOffset;
    return fDot > 0.0f && fDot < 1.0f;
}

inline void Simp_Move_Ledge::GetHangPositionAndOrientation(Asura_Vector_3 &xPosition, Asura_Matrix_3x3 &xOrientation)
{
    const Asura_Attractor_Compiled *pxAttractor = GetAttractor();
    Simp_ClientEntity_Actor *pxActor = m_pxParentSystem->GetOwner();
    if (pxAttractor && pxActor) {
        Asura_Vector_3 xClosestPoint;
        pxAttractor->GetRelativePosition(*pxActor->GetCurrentPosition(), -0.4f, 0, &xClosestPoint, 0, 0, true);
        Asura_Vector_3 xMarkerPos;
        if (pxActor->m_xShapeInstance.GetMarkerLocationFromHash(0xe827a5f5, &xMarkerPos, 0, false, -1)) {    // "ledgegrab"
            GetOrientOppositeAttractor(xOrientation);
            xPosition = xClosestPoint - xMarkerPos * xOrientation;
            DebugLine(xPosition, xClosestPoint, Asura_RGBA(0xFFFFFF00), 0.0f, 0);
        }
    }
}

Simp_Move_LedgeEnterJump::Simp_Move_LedgeEnterJump(Simp_Movement_System *pxParentSystem)
    : Simp_Move_Ledge(pxParentSystem, 0x2e920065)    // "Simp_Move_LedgeEnterJump"
{
    m_bIgnoreGravity = true;
    m_bResetPosing = false;
    m_bHoldAnimAtEnd = true;

    m_uAnimID = 107;

    m_bUseVelocity = false;

    m_fCheckNextMovesTimer = 0.0f;
}

// Not while ledge grabs are held off, not while still rising, and not into the buddy.
bool Simp_Move_LedgeEnterJump::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move_Ledge::ShouldStart(pxStartMsg))
        return false;

    Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)m_pxParentSystem->m_pxOwner;
    if (!pxPlayer)
        return false;
    if (pxPlayer->IsLedgeGrabPrevented())
        return false;

    if (pxPlayer->m_pxDynamicObject->GetType() == ASURA_PHYSICS_OBJECT_ACTOR) {
        Asura_Vector_3 xJumpV;
        pxPlayer->m_pxDynamicObject->GetActorJumpVelocity(xJumpV);
        if (xJumpV.y < 0.0f)
            return false;
    }

    Simp_ClientEntity_Player *pxOwner = (Simp_ClientEntity_Player *)m_pxParentSystem->GetOwner();
    if (pxOwner->DoesBoxIntersectWithBuddy(Asura_Vector_3(0.0f, 0.0f, 0.0f), false, 0.1f, 0.0f))
        return false;

    return true;
}

bool Simp_Move_LedgeEnterJump::Start(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move_Ledge::Start(pxStartMsg))
        return false;

    m_bAlwaysCheckNextMoves = false;
    m_fCheckNextMovesTimer = 0.0f;

    ((Simp_ClientEntity_Player *)m_pxParentSystem->m_pxOwner)->m_uJumpCount = 0;

    Asura_Matrix_3x3 xStartOri;
    Asura_Vector_3 xStartPosition(0.0f, 0.0f, 0.0f);
    GetHangPositionAndOrientation(xStartPosition, xStartOri);
    SetTargetPosAndOri(xStartPosition, xStartOri);

    Simp_ServerEntity_InteractionTrigger::ClientTrigger(SIMP_INTERACTION_PLAYER_LEDGE);

    return true;
}

// The next moves are checked once the grab has settled.
Simp_Move *Simp_Move_LedgeEnterJump::Update()
{
    m_fCheckNextMovesTimer += Asura_Timers::GetGameTimeSlice();

    if (m_fCheckNextMovesTimer >= 0.4f)
        m_bAlwaysCheckNextMoves = true;

    return Simp_Move::Update();
}

Simp_Move_LedgeEnterTop::Simp_Move_LedgeEnterTop(Simp_Movement_System *pxParentSystem)
    : Simp_Move_Ledge(pxParentSystem, 0x8de3d23e)    // "Simp_Move_LedgeEnterTop"
{
    m_bIgnoreGravity = true;
    m_bAlwaysCheckNextMoves = true;

    m_bUseVelocity = false;
}

// From standing (or landing) on the ledge, with room for the buddy below.
bool Simp_Move_LedgeEnterTop::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move::ShouldStart(pxStartMsg))
        return false;

    Simp_Move *pxCurrentMove = m_pxParentSystem->m_pxCurrentMove;
    if (!pxCurrentMove || pxCurrentMove->m_uHash != 0x8ad4a49a) {    // "Simp_Move_SmallFall"
        Asura_Vector_3 xVelocity;
        m_pxParentSystem->m_pxOwner->GetCurrentVelocity(xVelocity);
        if (xVelocity.MagnitudeSquared() > 9.0f)
            return false;
    }

    Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)m_pxParentSystem->m_pxOwner;
    if (pxPlayer->DoesBoxIntersectWithBuddy(Asura_Vector_3(0.0f, pxPlayer->GetHeight(), 0.4f), true, 0.0f, 0.0f))
        return false;

    const Asura_Attractor_Compiled **ppxAttractors;
    unsigned int uNumAttractors;
    if (!m_pxParentSystem->GetCachedAttractors(0x06215829, AttractorCanBeUsed_Top, 0, &ppxAttractors, &uNumAttractors))    // "ledge"
        return false;

    SetPendingAttractor(ppxAttractors[0]->m_uID);

    return true;
}

bool Simp_Move_LedgeEnterTop::Start(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move_Ledge::Start(pxStartMsg))
        return false;

    m_uAnimID = 12;

    Asura_Vector_3 xTargetPos;
    Asura_Matrix_3x3 xTargetOri;
    GetHangPositionAndOrientation(xTargetPos, xTargetOri);
    SetTargetPosAndOri(xTargetPos, xTargetOri);

    Simp_ServerEntity_InteractionTrigger::ClientTrigger(SIMP_INTERACTION_PLAYER_LEDGE);

    return true;
}

bool Simp_Move_LedgeEnterTop::HasFinished() const
{
    if (Simp_Move_Attractor::HasFinished())
        return true;
    return IsAtTargetPosition(true);
}

void Simp_Move_LedgeEnterTop::Finish()
{
    Asura_Matrix_3x3 xActorOri = Asura_Maths::IdentityMatrix3x3;
    Asura_Vector_3 xFinalActorPos(0.0f, 0.0f, 0.0f);
    GetHangPositionAndOrientation(xFinalActorPos, xActorOri);
    SetTargetPosAndOri(xFinalActorPos, xActorOri);

    Simp_Move_Attractor::Finish();
}

inline void Simp_Move_Ledge::GetMovementStick(Asura_Vector_2 &xInput) const
{
    xInput = ((Simp_ClientEntity_Player *)m_pxParentSystem->m_pxOwner)->m_xMovementStickDirection;
}

Simp_Move_LedgeEnterWallClimb::Simp_Move_LedgeEnterWallClimb(Simp_Movement_System *pxParentSystem)
    : Simp_Move_Ledge(pxParentSystem, 0xfcd5c154)    // "Simp_Move_LedgeEnterWallClimb"
{
    m_bIgnoreGravity = true;
    m_bResetPosing = false;
    m_bHoldAnimAtEnd = true;

    m_uAnimID = 107;

    m_bUseVelocity = false;
}

// While pushing up, unless the buddy is in the way.
bool Simp_Move_LedgeEnterWallClimb::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move_Ledge::ShouldStart(pxStartMsg))
        return false;

    Asura_Vector_2 xInput;
    GetMovementStick(xInput);
    if (xInput.y < 0.1f)
        return false;

    Simp_ClientEntity_Player *pxOwner = (Simp_ClientEntity_Player *)m_pxParentSystem->GetOwner();
    return !pxOwner->DoesBoxIntersectWithBuddy(Asura_Vector_3(0.0f, 0.0f, 0.0f), false, 0.1f, 0.0f);
}

bool Simp_Move_LedgeEnterWallClimb::Start(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move_Ledge::Start(pxStartMsg))
        return false;

    ((Simp_ClientEntity_Player *)m_pxParentSystem->m_pxOwner)->m_uJumpCount = 0;

    Asura_Matrix_3x3 xStartOri;
    Asura_Vector_3 xStartPosition(0.0f, 0.0f, 0.0f);
    GetHangPositionAndOrientation(xStartPosition, xStartOri);
    SetTargetPosAndOri(xStartPosition, xStartOri);

    Simp_ServerEntity_InteractionTrigger::ClientTrigger(SIMP_INTERACTION_PLAYER_LEDGE);

    return true;
}

Simp_Move_LedgeRest::Simp_Move_LedgeRest(Simp_Movement_System *pxParentSystem)
    : Simp_Move_Ledge(pxParentSystem, 0xd3b98b15)    // "Simp_Move_LedgeRest"
{
    m_bIgnoreGravity = true;
    m_bAlwaysCheckNextMoves = true;
    m_bResetPosing = true;

    m_uAnimID = 101;
    m_bLoopAnim = true;
    m_bOrientationOppositeAttractor = true;
}

// Hanging follows any ledge move that has finished.
bool Simp_Move_LedgeRest::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move_Ledge::ShouldStart(pxStartMsg))
        return false;

    if (m_pxParentSystem->IsMoveInProgress() && !m_pxParentSystem->m_pxCurrentMove->HasFinished())
        return false;

    return true;
}

// Pulling down lets go.
bool Simp_Move_LedgeRest::HasFinished() const
{
    const Simp_ClientEntity_Player *pxPlayer = Simp_ClientEntity_Player::FindEntity(m_pxParentSystem->GetOwnerGuid());
    if (!pxPlayer)
        return true;

    Asura_Vector_2 xInput;
    xInput = pxPlayer->m_xMovementStickDirection;
    if (xInput.y < -0.9f)
        return true;

    return Simp_Move_Attractor::HasFinished();
}

// Letting go holds off the next ledge grab for a moment.
void Simp_Move_LedgeRest::Finish()
{
    Simp_Move_Attractor::Finish();

    Simp_ClientEntity_Player *pxPlayer =
        (Simp_ClientEntity_Player *)Simp_ClientEntity_Player::FindEntity(m_pxParentSystem->GetOwnerGuid());
    if (pxPlayer)
        pxPlayer->PreventLedgeGrab();
}

unsigned int Simp_Move_LedgeRest::GetFidgetAnim() const
{
    return Asura_Random::GetInt(102, 105);
}

Simp_Move_LedgeExitTop::Simp_Move_LedgeExitTop(Simp_Movement_System *pxParentSystem)
    : Simp_Move_Ledge(pxParentSystem, 0x15100896)    // "Simp_Move_LedgeExitTop"
{
    m_bIgnoreGravity = true;
    m_bAlwaysCheckNextMoves = true;
    m_bResetPosing = true;

    m_uAnimID = 108;
    m_bUseVelocity = false;
}

// Pushing up climbs up when the player fits where the climb ends.
inline bool Simp_Move_LedgeExitTop::IsPushingUp() const
{
    Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)m_pxParentSystem->m_pxOwner;
    if (!pxPlayer)
        return false;
    Asura_Vector_2 xInput;
    xInput = pxPlayer->m_xMovementStickDirection;
    return !(xInput.y <= 0.9f);
}

bool Simp_Move_LedgeExitTop::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move_Ledge::ShouldStart(pxStartMsg))
        return false;

    if (!IsPushingUp())
        return false;

    Simp_ClientEntity_Actor *pxActor = m_pxParentSystem->m_pxOwner;
    Asura_Vector_3 *xActorPos = pxActor->GetCurrentPosition();
    Asura_Matrix_3x3 *xActorOri = pxActor->GetCurrentOrientation();

    Asura_Vector_3 xEndPos;
    m_pxParentSystem->GetAnimEndPosition(xEndPos, m_uAnimID, *xActorPos, *xActorOri, 1.0f);
    xEndPos.y -= 0.2f;

    Asura_Physics_Object *pxDynamicObject = pxActor->m_pxDynamicObject;
    if (!pxDynamicObject)
        return false;
    const Asura_Collision_Object *pxCollisionObject = pxDynamicObject->GetCollisionObject();
    if (!pxCollisionObject)
        return false;

    unsigned short usFlagsOfPolysToIgnore = pxDynamicObject->GetFlagsOfPolysToIgnore();
    return Asura_Physics_System::CanPlaceObjectAt(xEndPos, *xActorOri, *pxCollisionObject, usFlagsOfPolysToIgnore, -1,
                                                  0xFFFF, false, false);
}

Simp_Move_LedgeMove::Simp_Move_LedgeMove(Simp_Movement_System *pxParentSystem)
    : Simp_Move_Ledge(pxParentSystem, 0xd3b76b12), m_bLeft(false), m_bShouldFinish(false)    // "Simp_Move_LedgeMove"
{
    m_bIgnoreGravity = true;
    m_bAlwaysCheckNextMoves = true;
    m_bResetPosing = true;
    m_bLoopAnim = true;

    m_bCorrectToAttractorLine = true;
    m_bOrientationOppositeAttractor = true;
}

bool Simp_Move_LedgeMove::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move_Ledge::ShouldStart(pxStartMsg))
        return false;

    if (!IsInputCorrect())
        return false;

    const Asura_Attractor_Compiled *pxAttractor = GetPendingAttractor();
    return CanMove(pxAttractor);
}

bool Simp_Move_LedgeMove::Start(const Simp_Msg_Move_Start *pxStartMsg)
{
    m_bShouldFinish = false;
    return Simp_Move_Ledge::Start(pxStartMsg);
}

// Finished at the end of the ledge or when asked to stop.
bool Simp_Move_LedgeMove::HasFinished() const
{
    if (Simp_Move_Attractor::HasFinished())
        return true;

    const Asura_Attractor_Compiled *pxAttractor = GetAttractor();
    if (!pxAttractor)
        return true;

    if (CanMove(pxAttractor))
        return m_bShouldFinish;

    return true;
}

// Letting go of the stick, or turning it the other way, stops the move.
Simp_Move *Simp_Move_LedgeMove::Update()
{
    bool bWasLeft = m_bLeft;

    if (!IsInputCorrect()) {
        m_bShouldFinish = true;
    } else if (bWasLeft != m_bLeft) {
        m_bShouldFinish = true;
    }

    return Simp_Move::Update();
}

inline bool Simp_Move_LedgeMove::IsBuddyBeside(float fSide) const
{
    Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)m_pxParentSystem->m_pxOwner;
    return pxPlayer->DoesBoxIntersectWithBuddy(Asura_Vector_3(fSide, 0.0f, 0.0f), true, 0.0f, 0.0f);
}

bool Simp_Move_LedgeMove::IsInputCorrect()
{
    Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)m_pxParentSystem->m_pxOwner;
    if (!pxPlayer)
        return false;

    Asura_Vector_2 xInput;
    xInput = pxPlayer->m_xMovementStickDirection;
    if (xInput.x <= -0.75f) {
        m_bLeft = true;
        m_uAnimID = 110;
        return true;
    }
    if (xInput.x >= 0.75f) {
        m_bLeft = false;
        m_uAnimID = 111;
        return true;
    }

    if (m_bLeft) {
        if (IsBuddyBeside(-0.2f))
            return false;
    } else {
        if (IsBuddyBeside(0.2f))
            return false;
    }

    return false;
}

// Room to shuffle: buddy isn't beside the player, and the hand stays on the ledge.
bool Simp_Move_LedgeMove::CanMove(const Asura_Attractor_Compiled *pxAttractor) const
{
    Simp_ClientEntity_Actor *pxActor = m_pxParentSystem->m_pxOwner;
    if (!pxActor || !pxAttractor)
        return false;

    Asura_Vector_3 xMarkerPos;
    if (!pxActor->m_xShapeInstance.GetMarkerLocationFromHash(0xe827a5f5, &xMarkerPos, 0, true, -1))    // "ledgegrab"
        return false;

    Asura_Vector_3 xTurnMarkerPos;
    if (!pxActor->m_xShapeInstance.GetMarkerLocationFromHash(0x4f5c0487, &xTurnMarkerPos, 0, false, -1))    // "ledgegrab_turn"
        return false;

    if (m_bLeft) {
        if (IsBuddyBeside(-0.2f))
            return false;
    } else {
        if (IsBuddyBeside(0.2f))
            return false;
    }

    float fOffset = -xTurnMarkerPos.x;
    float fDistanceAlongAxis = 0.0f;
    pxAttractor->GetRelativePosition(xMarkerPos, 0.0f, &fDistanceAlongAxis, 0, 0, 0, false);

    Asura_Matrix_3x3 *xOri = pxActor->GetCurrentOrientation();
    Asura_Vector_3 xMovementDir(xOri->e11, xOri->e21, xOri->e31);
    if (m_bLeft)
        xMovementDir = -xMovementDir;
    Asura_Vector_3 xAxis = pxAttractor->m_axNodes[1].m_xPosition - pxAttractor->m_axNodes[0].m_xPosition;
    bool bApproachingNode0 = xMovementDir * xAxis < 0.0f;

    if (bApproachingNode0) {
        if (fDistanceAlongAxis < fOffset)
            return false;
    } else {
        if (fDistanceAlongAxis > pxAttractor->GetAxisLength() - fOffset)
            return false;
    }

    return true;
}

Simp_Move_LedgeCorner::Simp_Move_LedgeCorner(Simp_Movement_System *pxParentSystem)
    : Simp_Move_Ledge(pxParentSystem, 0xb276d556)    // "Simp_Move_LedgeCorner"
{
    m_bIgnoreGravity = true;
    m_bResetPosing = true;
    m_bUseVelocity = false;
}

inline bool Simp_Move_LedgeCorner::IsTurnBlocked(unsigned int uAnimID, float fSide) const
{
    Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)m_pxParentSystem->m_pxOwner;
    Asura_Vector_3 xEndPos;
    m_pxParentSystem->GetAnimEndPosition(xEndPos, uAnimID, Asura_Maths::ZeroVector3, Asura_Maths::IdentityMatrix3x3, 1.0f);
    if (pxPlayer->DoesBoxIntersectWithBuddy(xEndPos, true, 0.0f, 0.0f))
        return true;
    return pxPlayer->DoesBoxIntersectWithBuddy(Asura_Vector_3(fSide, 0.0f, 0.0f), true, 0.0f, 0.0f);
}

// Turning needs a corner ledge, a move that can be cut short, and room for the turn's end position.
bool Simp_Move_LedgeCorner::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move_Ledge::ShouldStart(pxStartMsg))
        return false;

    if (!IsInputCorrect())
        return false;

    if (!m_pxParentSystem->m_pxOwner)
        return false;
    if (m_pxParentSystem->IsMoveInProgress() && !m_pxParentSystem->m_pxCurrentMove->CanBeAborted())
        return false;

    if (m_bLeft) {
        if (IsTurnBlocked(112, -0.2f))
            return false;
    } else {
        if (IsTurnBlocked(113, 0.2f))
            return false;
    }

    const Asura_Attractor_Compiled **ppxAttractors;
    unsigned int uNumAttractors;
    if (m_pxParentSystem->GetCachedAttractors(0x06215829,    // "ledge"
                                              m_bLeft ? AttractorCanBeUsed_CornerLeft : AttractorCanBeUsed_CornerRight,
                                              0, &ppxAttractors, &uNumAttractors))
        return true;

    return false;
}

// Stick check is a call here, not inlined.
#pragma auto_inline off
bool Simp_Move_LedgeCorner::IsInputCorrect()
{
    Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)m_pxParentSystem->m_pxOwner;
    if (!pxPlayer)
        return false;

    Asura_Vector_2 xInput;
    xInput = pxPlayer->m_xMovementStickDirection;
    if (xInput.x <= -0.75f) {
        m_bLeft = true;
        m_uAnimID = 112;
        return true;
    }
    if (xInput.x >= 0.75f) {
        m_bLeft = false;
        m_uAnimID = 113;
        return true;
    }

    return false;
}

#pragma auto_inline reset

bool Simp_Move_LedgeCorner::AttractorCanBeUsed_CornerLeft(const Asura_Attractor_Compiled *const pxAttractor)
{
    return AttractorCanBeUsed_Corner(pxAttractor, true);
}

bool Simp_Move_LedgeCorner::AttractorCanBeUsed_CornerRight(const Asura_Attractor_Compiled *const pxAttractor)
{
    return AttractorCanBeUsed_Corner(pxAttractor, false);
}

// Corner ledge: faces across the player's path, shares an end with the current ledge, and holds the turn marker.
bool Simp_Move_LedgeCorner::AttractorCanBeUsed_Corner(const Asura_Attractor_Compiled *const pxAttractor, bool bLeft)
{
    Simp_ClientEntity_Actor *pxActor = Simp_Movement_System::GetCallbackActor();

    Asura_Matrix_3x3 *xActorOri = pxActor->GetCurrentOrientation();
    Asura_Vector_3 xFacingDir(xActorOri->e13, xActorOri->e23, xActorOri->e33);

    const Asura_Vector_3 &xNode0 = pxAttractor->m_axNodes[0].m_xPosition;

    Asura_Vector_3 xMovementDir(xActorOri->e11, xActorOri->e21, xActorOri->e31);
    if (bLeft)
        xMovementDir = -xMovementDir;

    Asura_Vector_3 xNormal;
    pxAttractor->GetNormal(xNormal);
    float fNormalDotProd = xNormal * xMovementDir;

    if (fNormalDotProd < 0.9f)
        return false;

    Simp_Move_Attractor *pxCurrentMove = (Simp_Move_Attractor *)pxActor->m_pxMovementSystem->m_pxCurrentMove;
    if (pxCurrentMove) {
        const Asura_Attractor_Compiled *pxCurrentAttractor = pxCurrentMove->GetAttractor();
        if (pxCurrentAttractor) {
            const Asura_Vector_3 &xA1 = pxAttractor->m_axNodes[1].m_xPosition;
            const Asura_Vector_3 &xC0 = pxCurrentAttractor->m_axNodes[0].m_xPosition;
            const Asura_Vector_3 &xC1 = pxCurrentAttractor->m_axNodes[1].m_xPosition;
            const Asura_Vector_3 &xA0 = pxAttractor->m_axNodes[0].m_xPosition;
            if (!xA0.ApproximatelyEquals(xC0, 1e-6f) && !xA0.ApproximatelyEquals(xC1, 1e-6f) &&
                !xA1.ApproximatelyEquals(xC0, 1e-6f) && !xA1.ApproximatelyEquals(xC1, 1e-6f))
                return false;
        }
    }

    Asura_Vector_3 xMarkerPosition;
    pxActor->m_xShapeInstance.GetMarkerLocationFromHash(0x4f5c0487, &xMarkerPosition, 0, false, -1);    // "ledgegrab_turn"
    if (!bLeft)
        xMarkerPosition.x = -xMarkerPosition.x;
    xMarkerPosition = xMarkerPosition * *xActorOri;
    xMarkerPosition += *pxActor->GetCurrentPosition();
    DebugLine(xMarkerPosition, xMarkerPosition + Asura_Vector_3(0.0f, -1.0f, 0.0f), Asura_RGBA(0xFFFFFFFF), 0.0f, 0);

    if (!pxAttractor->Contains(xMarkerPosition, 0.4f, 0.0f))
        return false;

    Asura_Vector_3 xAttractorToMarker = xMarkerPosition - xNode0;
    float fLateralDistanceToAttractor = xAttractorToMarker * xNormal;

    return fLateralDistanceToAttractor > 0.0f;
}
