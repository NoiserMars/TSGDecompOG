// Bart's wall climb moves. A climbable wall is a wall attractor; Bart holds his wall climb marker against it. Get on
// from the ground, a jump or the top; climb with the stick (moves on to the next wall attractor when he leaves this
// one); get off at the bottom. All wall climb moves keep the Bartman costume on.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Simp_Bart_WallClimb_Moves.h"
#include "Simp_ClientEntity_Bart.h"
#include "Simp_Movement_System.h"
#include "Simp_PlayerUpgrades.h"
#include "Simp_Rumble_System.h"
#include "Asura_Chunk_Attractors.h"
#include "Asura_Physics_Object.h"
#include "Asura_Physics_MovementQuery.h"
#include "Asura_Collision_Object.h"
#include "Asura_OBB.h"
#include "Asura_Animation.h"
#include "Asura_AnimationController_Animation.h"
#include "Asura_Matrix_3x3.h"
#include "Asura_Vector_2.h"
#include "Asura_Maths.h"
#include "Asura_Maths_Scalar.h"
#include "Asura_Quat_FromMatrix.h"
#include "Asura_Quat_Slerp.h"
#include "Asura_Random.h"

// The shape instance's animation.
inline Asura_Animation *Asura_Shape_Instance::GetAnimation() { return m_pxAnimation; }

// The attractor move's jump exit test is inline too, since the wall climb moves' tables refer to it.
inline bool Simp_Move_Attractor::CanJumpExitUp() const
{
    return true;
}

// Rotates towards xInput2 from this one by fDist.
inline void Asura_Quat::Slerp(const Asura_Quat &xInput2, float fDist)
{
    Asura_Quat xTempQuat = *this;
    Slerp(xTempQuat, xInput2, fDist);
}

// Common to every wall climb move: holds Bart's wall climb marker against the wall, ignores gravity and keeps the
// camera behind him.
Simp_Bart_Move_WallClimb::Simp_Bart_Move_WallClimb(Simp_Movement_System *pxParentSystem, unsigned int uHash)
    : Simp_Move_Attractor(pxParentSystem, uHash)
{
    m_bCorrectToAttractorLine = false;
    m_bIgnoreGravity = true;
    m_uOffsetMarkerID = 0x5733c32b;    // "wallclimb"
    m_bLockCameraBehindPlayer = true;
}

// The wall climb marker has to be on the wall (or get there with the stick's step), with Bart facing the wall and
// close to its plane.
bool Simp_Bart_Move_WallClimb::AttractorCanBeUsed_Front(const Asura_Attractor_Compiled *const pxAttractor)
{
    Simp_ClientEntity_Actor *pxActor = Simp_Movement_System::GetCallbackActor();

    Asura_Matrix_3x3 xWallClimbOri;
    Asura_Vector_3 xWallClimbPos;
    if (!pxActor->m_xShapeInstance.GetMarkerLocationFromHash(0x5733c32b, &xWallClimbPos, &xWallClimbOri, true, -1))    // "wallclimb"
        return false;

    Asura_Vector_3 xAttractorNormal;
    pxAttractor->GetNormal(xAttractorNormal);
    Asura_Vector_3 xFacingDir(xWallClimbOri.e13, xWallClimbOri.e23, xWallClimbOri.e33);
    float fDot = xAttractorNormal * xFacingDir;
    if (fDot > -0.5f)
        return false;

    float fDist = Asura_Maths::Abs(xAttractorNormal * (*pxActor->GetCurrentPosition() -
                                                       pxAttractor->m_axNodes[0].m_xPosition));
    if (fDist > 0.5f)
        return false;

    if (!pxAttractor->Contains(xWallClimbPos, 0.0f, 0.0f)) {
        Asura_Vector_3 xOffset;
        if (!GetPlayerMovementOffset(xOffset, (const Simp_ClientEntity_Player *)pxActor))
            return false;
        if (!pxAttractor->Contains(xWallClimbPos + xOffset, 0.0f, 0.0f))
            return false;
    }

    return true;
}

// Each stick axis counts as -1, 0 or 1. The step is a fifth of a metre in the player's orientation.
bool Simp_Bart_Move_WallClimb::GetPlayerMovementOffset(Asura_Vector_3 &xOffset, const Simp_ClientEntity_Player *pxPlayer)
{
    if (!pxPlayer)
        return false;

    Asura_Vector_2 xInput;
    xInput = pxPlayer->m_xMovementStickDirection;
    if (Asura_Maths::Abs(xInput.x) <= 0.1f)
        xInput.x = 0.0f;
    else
        xInput.x = Asura_Maths::Sign(xInput.x);

    if (Asura_Maths::Abs(xInput.y) <= 0.1f)
        xInput.y = 0.0f;
    else
        xInput.y = Asura_Maths::Sign(xInput.y);

    if (xInput.MagnitudeSquared() <= 0.01f)
        return false;

    xOffset = Asura_Vector_3(xInput.x, -xInput.y, 0.0f) * 0.2f * *pxPlayer->GetCurrentOrientation();

    return true;
}

inline bool Simp_Bart_Move_WallClimb::IsPushingStick() const
{
    Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)m_pxParentSystem->m_pxOwner;
    if (!pxPlayer)
        return false;
    Asura_Vector_2 xInput;
    xInput = pxPlayer->m_xMovementStickDirection;
    return !(xInput.Magnitude() < 0.1f);
}

inline bool Simp_Bart_Move_WallClimb::IsPullingDown() const
{
    Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)m_pxParentSystem->m_pxOwner;
    if (!pxPlayer)
        return false;
    Asura_Vector_2 xInput;
    xInput = pxPlayer->m_xMovementStickDirection;
    return !(xInput.y > -0.1f);
}

inline bool Simp_Bart_Move_WallClimb::IsPullingStraightDown() const
{
    Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)m_pxParentSystem->m_pxOwner;
    if (!pxPlayer)
        return false;
    Asura_Vector_2 xInput;
    xInput = pxPlayer->m_xMovementStickDirection;
    if (xInput.y > -0.1f)
        return false;
    return !(Asura_Maths::Abs(xInput.x) > Asura_Maths::Abs(xInput.y));
}

// Needs the Bartman upgrade and a wall attractor in front of Bart.
inline bool Simp_Bart_Move_WallClimb::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_PlayerUpgrades::m_xFlags.m_bBartmanPermitted)
        return false;
    if (!Simp_Move::ShouldStart(pxStartMsg))
        return false;

    const Asura_Attractor_Compiled **ppxAttractors;
    unsigned int uNumAttractors;
    if (!m_pxParentSystem->GetCachedAttractors(0x003791ca, AttractorCanBeUsed_Front, 0, &ppxAttractors,   // "wall"
                                               &uNumAttractors))
        return false;

    SetPendingAttractor(ppxAttractors[0]->m_uID);
    return true;
}

// Bart turns into Bartman and stops colliding with the polygons a wall climb passes through. Starting the climb from
// another move rumbles.
bool Simp_Bart_Move_WallClimb::Start(const Simp_Msg_Move_Start *pxStartMsg)
{
    Simp_ClientEntity_Bart *pxBart = (Simp_ClientEntity_Bart *)m_pxParentSystem->GetOwner();
    if (!pxBart)
        return false;

    pxBart->RequestBartman();

    if (!Simp_Move_Attractor::Start(pxStartMsg))
        return false;

    Asura_Physics_Object *pxDynamicObject = pxBart->m_pxDynamicObject;
    if (pxDynamicObject) {
        unsigned short usFlagsToIgnore = pxDynamicObject->GetFlagsOfPolysToIgnore();
        SetOwnerPolysToIgnore((unsigned short)(usFlagsToIgnore & ~0x100) | 0x400);
    }

    bool bRumble = false;
    Simp_Movement_System *pxMovementSystem = pxBart->m_pxMovementSystem;
    if (pxMovementSystem) {
        Simp_Move *pxCurrentMove = pxMovementSystem->m_pxCurrentMove;
        if (pxCurrentMove) {
            switch (pxCurrentMove->m_uHash) {
            case 0x7eb6a079:    // "Simp_Bart_Move_WallClimb_EnterBottom"
            case 0x5303f31e:    // "Simp_Bart_Move_WallClimb_Rest"
            case 0x0caa18ab:    // "Simp_Bart_Move_WallClimb_Climb"
            case 0xba17fc93:    // "Simp_Bart_Move_WallClimb_ExitBottom"
            case 0x12390dc7:    // "Simp_Bart_Move_WallClimb_EnterTop"
            case 0x34e435fc:    // "Simp_Bart_Move_WallClimb_EnterJump"
                break;
            default:
                bRumble = true;
            }
        } else {
            bRumble = true;
        }
    }
    if (bRumble)
        Simp_Rumble_System::PlayRumble(SIMP_RUMBLE_EFFECT_HUD_LIGHT_SHORT, pxBart->Guid);

    return true;
}

Simp_Move *Simp_Bart_Move_WallClimb::Update()
{
    Simp_ClientEntity_Bart *pxBart = (Simp_ClientEntity_Bart *)m_pxParentSystem->GetOwner();
    if (pxBart)
        pxBart->RequestBartman();

    return Simp_Move::Update();
}

Simp_Bart_Move_WallClimb_EnterBottom::Simp_Bart_Move_WallClimb_EnterBottom(Simp_Movement_System *pxParentSystem,
                                                                           unsigned int uHash)
    : Simp_Bart_Move_WallClimb(pxParentSystem, uHash)
{
    m_bAlwaysCheckNextMoves = true;

    m_uAnimID = 144;

    m_fMovementSpeed = 40.0f;

    m_bUseVelocity = false;
}

// Not while Bart is falling.
bool Simp_Bart_Move_WallClimb_EnterBottom::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Bart_Move_WallClimb::ShouldStart(pxStartMsg))
        return false;

    Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)m_pxParentSystem->GetOwner();
    if (!pxPlayer)
        return false;

    Asura_Vector_3 xJumpV;
    pxPlayer->m_pxDynamicObject->GetActorJumpVelocity(xJumpV);
    if (xJumpV.y < 0.0f)
        return false;

    return IsInputCorrect();
}

// Bart's target: where he stands, moved along the wall's normal until his wall climb marker is on the wall, facing
// the wall.
bool Simp_Bart_Move_WallClimb_EnterBottom::Start(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Bart_Move_WallClimb::Start(pxStartMsg))
        return false;

    Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)m_pxParentSystem->GetOwner();
    if (!pxPlayer)
        return false;

    const Asura_Attractor_Compiled *pxAttractor = GetAttractor();
    if (!pxAttractor)
        return false;

    Asura_Matrix_3x3 xTargetOrient;
    Asura_Vector_3 xNormal;
    pxAttractor->GetNormal(xNormal);

    Asura_Vector_3 xWallClimbOffset;
    if (!pxPlayer->m_xShapeInstance.GetMarkerLocationFromHash(m_uOffsetMarkerID, &xWallClimbOffset, 0, false, -1))
        return false;
    float fOffset = xWallClimbOffset.z;

    Asura_Vector_3 xPos = *pxPlayer->GetCurrentPosition();
    Asura_Vector_3 xBaseTargetPos = xPos;

    float fDot = xNormal * (xPos - pxAttractor->m_axNodes[0].m_xPosition);

    Asura_Vector_3 xReverseNormal;
    if (fDot >= fOffset) {
        fDot = fDot - fOffset;
        xReverseNormal = -xNormal;
    } else {
        fDot = fOffset - fDot;
        xReverseNormal = xNormal;
    }

    xBaseTargetPos = xBaseTargetPos + xReverseNormal * fDot;

    Asura_Maths::OrientationFromDirection(xTargetOrient, -xNormal);

    SetTargetPosAndOri(xBaseTargetPos, xTargetOrient);

    return true;
}

// The stick must push into the wall, with Bart in front of it.
#pragma auto_inline off
bool Simp_Bart_Move_WallClimb_EnterBottom::IsInputCorrect() const
{
    Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)m_pxParentSystem->GetOwner();
    if (!pxPlayer)
        return false;

    Asura_Vector_3 xInput;
    float fSpeed;
    pxPlayer->GetInputMovement(&xInput, 0, &fSpeed);
    if (fSpeed < 0.1f)
        return false;

    const Asura_Attractor_Compiled *pxAttractor = GetPendingAttractor();
    if (!pxAttractor)
        return false;

    Asura_Vector_3 xNormal;
    pxAttractor->GetNormal(xNormal);
    if (xNormal * xInput >= 0.0f)
        return false;

    return !(xNormal * (*pxPlayer->GetCurrentPosition() - pxAttractor->m_axNodes[0].m_xPosition) <= 0.0f);
}
#pragma auto_inline reset

// From the start position to the target over the first fifth of the move's animation.
void Simp_Bart_Move_WallClimb_EnterBottom::GetPosition(Asura_Vector_3 &xPosition) const
{
    Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)m_pxParentSystem->GetOwner();

    xPosition = m_xInitialPosition;

    if (pxPlayer) {
        Asura_AnimationController_Animation *pxController =
            pxPlayer->m_xShapeInstance.GetAnimation()->GetControllerAnimationFromHash(m_uControllerAnimationHash);
        if (pxController) {
            float fDistance = Asura_Maths::ClampToRange(5.0f * pxController->GetParametricTimer(), 0.0f, 1.0f);
            xPosition = m_xInitialPosition + (m_xTargetPosition - m_xInitialPosition) * fDistance;
        }
    }
}

// From the start orientation to the target over the first fifth of the move's animation.
void Simp_Bart_Move_WallClimb_EnterBottom::GetOrient(Asura_Matrix_3x3 &xOrient) const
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
        xInitialQuat.Slerp(m_xTargetOrient, Asura_Maths::ClampToRange(5.0f * pxController->GetParametricTimer(), 0.0f, 1.0f));
        xInitialQuat.ToMatrix(xOrient);
    }
}

Simp_Bart_Move_WallClimb_EnterJump::Simp_Bart_Move_WallClimb_EnterJump(Simp_Movement_System *pxParentSystem)
    : Simp_Bart_Move_WallClimb_EnterBottom(pxParentSystem, 0x34e435fc)    // "Simp_Bart_Move_WallClimb_EnterJump"
{
}

Simp_Bart_Move_WallClimb_Rest::Simp_Bart_Move_WallClimb_Rest(Simp_Movement_System *pxParentSystem)
    : Simp_Bart_Move_WallClimb(pxParentSystem, 0x5303f31e)    // "Simp_Bart_Move_WallClimb_Rest"
{
    m_uAnimID = 139;

    m_bAlwaysCheckNextMoves = true;
    m_bResetPosing = true;
    m_bLoopAnim = true;
}

// Once the current move has finished.
bool Simp_Bart_Move_WallClimb_Rest::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Bart_Move_WallClimb::ShouldStart(pxStartMsg))
        return false;

    if (m_pxParentSystem->IsMoveInProgress() && !m_pxParentSystem->m_pxCurrentMove->HasFinished())
        return false;

    return true;
}

unsigned int Simp_Bart_Move_WallClimb_Rest::GetFidgetAnim() const
{
    return Asura_Random::GetInt(140, 143);
}

Simp_Bart_Move_WallClimb_Climb::Simp_Bart_Move_WallClimb_Climb(Simp_Movement_System *pxParentSystem)
    : Simp_Bart_Move_WallClimb(pxParentSystem, 0x0caa18ab)    // "Simp_Bart_Move_WallClimb_Climb"
{
    m_uAnimID = 150;

    m_bAlwaysCheckNextMoves = true;
    m_bResetPosing = true;
    m_bLoopAnim = true;
}

// Needs the stick pushed and room in Bart's box for the step. A blocked step only starts the climb if it's upwards
// and Bart is close to the ground.
bool Simp_Bart_Move_WallClimb_Climb::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    Asura_Physics_Object *pxDynamicObject;
    if (!Simp_Bart_Move_WallClimb::ShouldStart(pxStartMsg))
        return false;

    if (!IsPushingStick())
        return false;

    Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)m_pxParentSystem->GetOwner();
    if (!pxPlayer)
        return false;

    pxDynamicObject = pxPlayer->m_pxDynamicObject;
    if (!pxDynamicObject || !pxDynamicObject->GetCollisionObject())
        return false;

    Asura_Vector_3 xOffset;
    if (!GetPlayerMovementOffset(xOffset, pxPlayer))
        return false;

    Asura_AVector3 xCharacterOffset(xOffset);
    Asura_OBB xOBB(pxDynamicObject->GetCollisionObject()->GetBoundingBox());
    Asura_AVector3 xCharacterPosition(*pxPlayer->GetCurrentPosition() -
                                      Asura_Vector_3(0.0f, xOBB.GetHalfExtentY(), 0.0f));

    Asura_Physics_MovementQuery xMQInput(xCharacterPosition, xCharacterOffset, xOBB,
                                         Asura_Physics_MovementQuery::ASURA_PMQCP_OBB,
                                         pxDynamicObject->GetFlagsOfPolysToIgnore(), false, false, false, false, true,
                                         false, 0xFFFFFFFF, 0xFFFFFFFF);

    Asura_Physics_MovementQuery_Results xResults(xMQInput);

    if (xResults.GetEndPosition().ApproximatelyEquals(xCharacterPosition, 0.01f)) {
        if (xCharacterOffset.GetY() >= 0.1f) {
            Asura_Animation *pxAnimation = pxPlayer->m_xShapeInstance.m_pxAnimation;
            if (pxAnimation) {
                float fYOffset;
                pxAnimation->GetGroundYPosition(&fYOffset, 0.0f);
                return fYOffset <= 0.5f;
            }
        }
        return false;
    }

    return true;
}

// Moves on to the next wall attractor when the stick's step leaves this one (plain wall climb update if there isn't
// one), and plays the climb animation for the stick's direction.
Simp_Move *Simp_Bart_Move_WallClimb_Climb::Update()
{
    Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)m_pxParentSystem->GetOwner();
    if (!pxPlayer)
        return 0;

    const Asura_Attractor_Compiled *pxAttractor = GetAttractor();
    if (!pxAttractor)
        return 0;

    Asura_Vector_3 xWallClimbPos;
    if (!pxPlayer->m_xShapeInstance.GetMarkerLocationFromHash(m_uOffsetMarkerID, &xWallClimbPos, 0, true, -1))
        return 0;

    if (!pxAttractor->Contains(xWallClimbPos, 0.0f, 0.0f)) {
        Asura_Vector_3 xOffset;
        if (GetPlayerMovementOffset(xOffset, pxPlayer) && !pxAttractor->Contains(xWallClimbPos + xOffset, 0.0f, 0.0f)) {
            const Asura_Attractor_Compiled *pxNewAttractor = 0;
            {
                const Asura_Attractor_Compiled **ppxAttractors;
                unsigned int uNumAttractors;
                if (m_pxParentSystem->GetCachedAttractors(0x003791ca, AttractorCanBeUsed_Front, 0, &ppxAttractors,   // "wall"
                                                          &uNumAttractors)) {
                    pxNewAttractor = ppxAttractors[0];
                    if (!pxNewAttractor->Contains(xWallClimbPos, 0.0f, 0.0f))
                        pxNewAttractor = 0;
                }
            }

            if (!pxNewAttractor)
                return Simp_Bart_Move_WallClimb::Update();

            m_uAttractorID = pxNewAttractor->m_uID;
        }
    }

    Asura_Vector_2 xInputDir;
    xInputDir = pxPlayer->m_xMovementStickDirection;

    unsigned int uAnimID = 139;
    if (Asura_Maths::Abs(xInputDir.x) < 0.1f && xInputDir.y > 0.1f)
        uAnimID = 150;
    else if (Asura_Maths::Abs(xInputDir.x) < 0.1f && xInputDir.y < -0.1f)
        uAnimID = 153;
    else if (Asura_Maths::Abs(xInputDir.y) < 0.1f && xInputDir.x < -0.1f)
        uAnimID = 156;
    else if (Asura_Maths::Abs(xInputDir.y) < 0.1f && xInputDir.x > 0.1f)
        uAnimID = 157;
    else if (xInputDir.y > 0.1f && xInputDir.x < -0.1f)
        uAnimID = 151;
    else if (xInputDir.y > 0.1f && xInputDir.x > 0.1f)
        uAnimID = 152;
    else if (xInputDir.y < -0.1f && xInputDir.x < -0.1f)
        uAnimID = 154;
    else if (xInputDir.y < -0.1f && xInputDir.x > 0.1f)
        uAnimID = 155;

    if (uAnimID != m_uAnimID) {
        m_uAnimID = uAnimID;
        StartAnim();
    }

    return Simp_Bart_Move_WallClimb::Update();
}

// Finished when the stick is let go, the step leaves the wall attractor, or Bart stops (unless he's climbing down
// close to the ground).
bool Simp_Bart_Move_WallClimb_Climb::HasFinished() const
{
    if (!IsPushingStick())
        return true;

    Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)m_pxParentSystem->m_pxOwner;
    if (!pxPlayer)
        return false;

    const Asura_Attractor_Compiled *pxAttractor = GetAttractor();
    if (!pxAttractor)
        return false;

    Asura_Vector_3 xWallClimbPos;
    if (!pxPlayer->m_xShapeInstance.GetMarkerLocationFromHash(m_uOffsetMarkerID, &xWallClimbPos, 0, true, -1))
        return true;

    if (!pxAttractor->Contains(xWallClimbPos, 0.0f, 0.0f)) {
        Asura_Vector_3 xOffset;
        if (GetPlayerMovementOffset(xOffset, pxPlayer) && !pxAttractor->Contains(xWallClimbPos + xOffset, 0.0f, 0.0f))
            return true;
    }

    Asura_Physics_Object *pxDynamicObject = pxPlayer->GetPhysicsObject();
    if (!pxDynamicObject)
        return true;

    bool bNearFloor = false;
    Asura_Vector_2 xInput;
    xInput = pxPlayer->m_xMovementStickDirection;
    if (xInput.y <= -0.1f) {
        Asura_Animation *pxAnimation = pxPlayer->m_xShapeInstance.m_pxAnimation;
        if (pxAnimation) {
            float fYOffset;
            pxAnimation->GetGroundYPosition(&fYOffset, 0.0f);
            bNearFloor = fYOffset <= 0.5f;
        }
    }

    if (!bNearFloor && pxDynamicObject->GetLinImpulse().MagnitudeSquared() < 0.01f)
        return true;

    return Simp_Move_Attractor::HasFinished();
}

// Keeps the wall climb marker on the wall's plane.
void Simp_Bart_Move_WallClimb_Climb::GetVelocity(Asura_Vector_3 &xVelocity) const
{
    Simp_Move_Attractor::GetVelocity(xVelocity);

    Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)m_pxParentSystem->GetOwner();
    if (pxPlayer) {
        const Asura_Attractor_Compiled *pxAttractor = GetAttractor();
        if (pxAttractor) {
            Asura_Vector_3 xNormal;
            pxAttractor->GetNormal(xNormal);

            Asura_Vector_3 xWallClimbOffset;
            if (pxPlayer->m_xShapeInstance.GetMarkerLocationFromHash(m_uOffsetMarkerID, &xWallClimbOffset, 0, false,
                                                                    -1)) {
                float fOffset = xWallClimbOffset.z;

                Asura_Vector_3 xPos = *pxPlayer->GetCurrentPosition();

                float fDot = xNormal * (xPos - pxAttractor->m_axNodes[0].m_xPosition);

                Asura_Vector_3 xReverseNormal;
                if (fDot >= fOffset) {
                    fDot = fDot - fOffset;
                    xReverseNormal = -xNormal;
                } else {
                    fDot = fOffset - fDot;
                    xReverseNormal = xNormal;
                }

                xVelocity += xReverseNormal * fDot;
            }
        }
    }
}

Simp_Bart_Move_WallClimb_ExitBottom::Simp_Bart_Move_WallClimb_ExitBottom(Simp_Movement_System *pxParentSystem)
    : Simp_Bart_Move_WallClimb(pxParentSystem, 0xba17fc93)    // "Simp_Bart_Move_WallClimb_ExitBottom"
{
    m_bResetPosing = true;
    m_bAllowReentry = true;

    m_uAnimID = 147;

    m_bAlwaysCheckNextMoves = true;
}

// Pulling down with Bart's feet on the floor and close to the ground.
bool Simp_Bart_Move_WallClimb_ExitBottom::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Bart_Move_WallClimb::ShouldStart(pxStartMsg))
        return false;

    if (!IsPullingDown())
        return false;

    Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)m_pxParentSystem->GetOwner();
    if (!pxPlayer)
        return false;

    Asura_Physics_Object *pxDynamicObject = pxPlayer->m_pxDynamicObject;
    if (!pxDynamicObject)
        return false;

    if (!pxDynamicObject->IsInContactWithFloor())
        return false;

    Asura_Animation *pxAnimation = pxPlayer->m_xShapeInstance.m_pxAnimation;
    if (!pxAnimation)
        return false;

    float fYOffset;
    pxAnimation->GetGroundYPosition(&fYOffset, 0.0f);
    return !(fYOffset > 0.5f);
}

Simp_Bart_Move_WallClimb_EnterTop::Simp_Bart_Move_WallClimb_EnterTop(Simp_Movement_System *pxParentSystem)
    : Simp_Bart_Move_WallClimb(pxParentSystem, 0x12390dc7)    // "Simp_Bart_Move_WallClimb_EnterTop"
{
    m_bResetPosing = true;

    m_uAnimID = 139;
}

// Pulling straight down; the entry animation follows the stick's sideways push.
bool Simp_Bart_Move_WallClimb_EnterTop::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Bart_Move_WallClimb::ShouldStart(pxStartMsg))
        return false;

    if (!IsPullingStraightDown())
        return false;

    Asura_Vector_2 xInputDir;
    xInputDir = ((Simp_ClientEntity_Player *)m_pxParentSystem->GetOwner())->m_xMovementStickDirection;

    if (xInputDir.x > 0.1f) {
        m_uAnimID = 155;
    } else if (xInputDir.x < -0.1f) {
        m_uAnimID = 154;
    } else {
        m_uAnimID = 153;
    }

    return true;
}
