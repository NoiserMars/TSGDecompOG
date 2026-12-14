// Player pole moves. Pole = attractor, player holds the pole marker against it. Get on (ground or jump); rest; climb
// up; slide down, stop; turn round it in quarter steps; get off at the bottom.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Simp_Player_Pole_Moves.h"
#include "Simp_ClientEntity_Player.h"
#include "Simp_ClientEntity_Homer.h"
#include "Simp_Movement_System.h"
#include "Simp_ServerEntity_InteractionTrigger.h"
#include "Asura_Chunk_Attractors.h"
#include "Asura_Physics_Object.h"
#include "Asura_Animation.h"
#include "Asura_AnimationController_Animation.h"
#include "Asura_Matrix_3x3.h"
#include "Asura_Vector_2.h"
#include "Asura_Maths.h"
#include "Asura_Maths_Scalar.h"
#include "Asura_Euler_3_FromMatrix.h"
#include "Asura_Quat_FromMatrix.h"
#include "Asura_Quat_Slerp.h"
#include "Asura_Random.h"
#include "Asura_Sound_Event_System.h"
#include "Asura_LOS.h"
#include "Asura_LOS_OutputData.h"
#include "Asura_Quat_ToEuler.h"
#include "MSL_math.h"

// Interpolates this rotation towards xInput2 by fDist.
inline void Asura_Quat::Slerp(const Asura_Quat &xInput2, float fDist)
{
    Asura_Quat xTempQuat = *this;
    Slerp(xTempQuat, xInput2, fDist);
}

// Pole moves hold the player's pole marker on the pole.
Simp_Move_Pole::Simp_Move_Pole(Simp_Movement_System *pxParentSystem, unsigned int uHash)
    : Simp_Move_Attractor(pxParentSystem, uHash), m_fLowerHeightLimit(0.0f), m_fUpperHeightLimit(0.0f)
{
    m_uOffsetMarkerID = 0xebb341fd;    // "poleclimb"
    m_bCorrectToAttractorLine = true;
}

// The pole attractor at the player's pole marker gives the range of heights the marker can be at on it.
bool Simp_Move_Pole::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move::ShouldStart(pxStartMsg))
        return false;

    const Asura_Attractor_Compiled **ppxAttractors;
    unsigned int uNumAttractors;
    if (!m_pxParentSystem->GetCachedAttractors(0x003497b8, AttractorCanBeUsed_Front, 0, &ppxAttractors, &uNumAttractors))
        return false;

    const Asura_Attractor_Compiled *pxAttractor = ppxAttractors[0];
    Asura_Vector_3 xLowerLimit;
    Asura_Vector_3 xUpperLimit;
    if (pxAttractor->m_axNodes[0].m_xPosition.y > pxAttractor->m_axNodes[1].m_xPosition.y) {
        xLowerLimit = pxAttractor->m_axNodes[0].m_xPosition;
        xUpperLimit = pxAttractor->m_axNodes[1].m_xPosition;
    } else {
        xLowerLimit = pxAttractor->m_axNodes[1].m_xPosition;
        xUpperLimit = pxAttractor->m_axNodes[0].m_xPosition;
    }

    float fUpperHeight = xUpperLimit.y;
    m_fLowerHeightLimit = xLowerLimit.y - 0.4f;
    m_fUpperHeightLimit = fUpperHeight;

    SetPendingAttractor(pxAttractor->m_uID);

    return true;
}

// Player stops colliding with the polygons a pole passes through.
bool Simp_Move_Pole::Start(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move_Attractor::Start(pxStartMsg))
        return false;

    Simp_ClientEntity_Actor *pxOwner = m_pxParentSystem->GetOwner();
    if (!pxOwner)
        return false;

    Asura_Physics_Object *pxDynamicObject = pxOwner->m_pxDynamicObject;
    if (!pxDynamicObject)
        return false;

    SetOwnerPolysToIgnore(pxDynamicObject->GetFlagsOfPolysToIgnore() | 0x200);

    return true;
}

// Player's pole marker has to be near the pole. Nearer for Homer, since he's wider.
bool Simp_Move_Pole::AttractorCanBeUsed_Front(const Asura_Attractor_Compiled *const pxAttractor)
{
    Simp_ClientEntity_Actor *pxActor = Simp_Movement_System::GetCallbackActor();

    Asura_Vector_3 xMarkerPos;
    if (!pxActor->m_xShapeInstance.GetMarkerLocationFromHash(0xebb341fd, &xMarkerPos, 0, true, -1))    // "poleclimb"
        return false;

    Asura_Vector_3 xFlatActorOffset = xMarkerPos - pxAttractor->m_axNodes[0].m_xPosition;
    xFlatActorOffset.y = 0.0f;

    float fRadius;
    if (Simp_ClientEntity_Homer::s_xList.FindObject(pxActor->GetGuid(), false))
        fRadius = 0.7f;
    else
        fRadius = 0.6f;

    if (xFlatActorOffset.MagnitudeSquared() > fRadius * fRadius)
        return false;

    return true;
}

// True if the buddy is in the way of a box in front of the player at the given height.
inline bool Simp_Move_Pole::IsBuddyInTheWay(float fHeight) const
{
    Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)m_pxParentSystem->GetOwner();
    return pxPlayer->DoesBoxIntersectWithBuddy(Asura_Vector_3(0.0f, fHeight, 0.5f), true, 0.0f, 0.0f);
}

// True if the buddy is in the way of the player climbing up.
bool Simp_Move_Pole::IsBuddyAbove() const
{
    return IsBuddyInTheWay(-0.2f);
}

Simp_Move_Pole_EnterBottom::Simp_Move_Pole_EnterBottom(Simp_Movement_System *pxParentSystem, unsigned int uHash)
    : Simp_Move_Pole(pxParentSystem, uHash)
{
    m_uAnimFlags |= 0x01400000;
    m_bIgnoreGravity = true;
    m_bResetPosing = true;
    m_fMovementSpeed = 30.0f;
    m_bUseAnimDuration = true;
    m_bUseVelocity = false;
    m_bCorrectToAttractorLine = false;
    m_uAnimID = 91;
}

// The stick (or the airborne control override) has to move the player towards the pole, with the pole marker between
// the pole's heights and room beside the buddy. The target faces the pole in the nearest of eight directions.
bool Simp_Move_Pole_EnterBottom::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move_Pole::ShouldStart(pxStartMsg))
        return false;

    const Asura_Attractor_Compiled *pxAttractor = GetPendingAttractor();
    Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)m_pxParentSystem->GetOwner();
    if (!pxPlayer)
        return false;

    Asura_Vector_3 xJumpV;
    pxPlayer->m_pxDynamicObject->GetActorJumpVelocity(xJumpV);
    if (xJumpV.y < 0.0f)
        return false;

    Asura_Vector_3 xMovementDir;
    Asura_Vector_2 xAirbourneControlOverride;
    if (pxPlayer->GetAirbourneControlOverride(&xAirbourneControlOverride)) {
        xMovementDir.x = xAirbourneControlOverride.x;
        xMovementDir.y = 0.0f;
        xMovementDir.z = xAirbourneControlOverride.y;
        if (xMovementDir.MagnitudeSquared() < 0.25f)
            return false;
    } else {
        float fSpeed;
        pxPlayer->GetInputMovement(&xMovementDir, 0, &fSpeed);
        if (fSpeed < 0.5f)
            return false;
        xMovementDir.y = 0.0f;
    }
    xMovementDir.Normalise();

    Asura_Vector_3 xActorOffset = pxAttractor->m_axNodes[0].m_xPosition - *pxPlayer->GetCurrentPosition();
    xActorOffset.y = 0.0f;
    if (xActorOffset.ApproximatelyEquals(Asura_Maths::ZeroVector3, 1e-6f))
        return false;
    xActorOffset.Normalise();
    if (xActorOffset * xMovementDir < 0.0f)
        return false;

    Asura_Vector_3 xWorldspaceOffset;
    if (!pxPlayer->m_xShapeInstance.GetMarkerLocationFromHash(m_uOffsetMarkerID, &xWorldspaceOffset, 0, true, -1))
        return false;
    if (xWorldspaceOffset.y < m_fUpperHeightLimit)
        return false;
    if (xWorldspaceOffset.y > m_fLowerHeightLimit)
        return false;

    if (IsBuddyInTheWay(0.0f))
        return false;

    Asura_Vector_3 xDesiredOffset;
    if (!pxPlayer->m_xShapeInstance.GetMarkerLocationFromHash(m_uOffsetMarkerID, &xDesiredOffset, 0, false, -1))
        return false;

    Asura_Vector_3 xNormal;
    pxAttractor->GetNormal(xNormal);
    xNormal.y = 0.0f;
    xNormal.Normalise();

    Asura_Matrix_3x3 xPoleOri;
    Asura_Maths::OrientationFromDirection(xPoleOri, -xNormal);
    Asura_Euler_3 xPoleEuler;
    xPoleEuler.FromMatrix(xPoleOri);
    xPoleEuler.z = 0.0f;
    xPoleEuler.x = 0.0f;

    Asura_Vector_3 xPoleSpaceOffset = xPoleOri.ApplyTranspose(xActorOffset);
    float fRot;
    if (xPoleSpaceOffset.z > 0.92388f)
        fRot = 0.0f;
    else if (xPoleSpaceOffset.z > 0.38268f)
        fRot = 0.785398163397f;
    else if (xPoleSpaceOffset.z > -0.38268f)
        fRot = 1.57079632679f;
    else if (xPoleSpaceOffset.z > -0.92388f)
        fRot = 2.35619449019f;
    else
        fRot = 3.14159265359f;
    fRot *= (xPoleSpaceOffset.x > 0.0f) ? 1.0f : ((xPoleSpaceOffset.x < 0.0f) ? -1.0f : 0.0f);

    xPoleEuler.y = Asura_Maths::RadiansToZeroCentredRange(xPoleEuler.y + fRot);
    xPoleEuler.ToMatrix(xPoleOri);

    Asura_Vector_3 xStartPosition = pxAttractor->m_axNodes[0].m_xPosition;
    xStartPosition.y = pxPlayer->GetCurrentPosition()->y;
    Asura_Vector_3 xDelta = xStartPosition - *pxPlayer->GetCurrentPosition();
    if (pxPlayer->DoesBoxIntersectWithBuddy(xDelta, false, 0.0f, 0.0f))
        return false;

    Asura_Vector_3 xRotatedOffset = xDesiredOffset * xPoleOri;
    xRotatedOffset.y = 0.0f;
    xStartPosition -= xRotatedOffset;
    SetTargetPosAndOri(xStartPosition, xPoleOri);

    return true;
}

bool Simp_Move_Pole_EnterBottom::Start(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move_Pole::Start(pxStartMsg))
        return false;

    Simp_ServerEntity_InteractionTrigger::ClientTrigger(SIMP_INTERACTION_PLAYER_POLE);

    return true;
}

// Player moves from where the move started to the target over the first fifth of the animation.
void Simp_Move_Pole_EnterBottom::GetPosition(Asura_Vector_3 &xPosition) const
{
    Simp_ClientEntity_Actor *pxOwner = m_pxParentSystem->GetOwner();
    xPosition = m_xInitialPosition;
    if (!pxOwner)
        return;

    Asura_Animation *pxAnimation = pxOwner->m_xShapeInstance.m_pxAnimation;
    Asura_AnimationController_Animation *pxController = pxAnimation->GetControllerAnimationFromHash(m_uControllerAnimationHash);
    if (!pxController)
        return;

    float fDistance = Asura_Maths::ClampToRange(5.0f * pxController->GetParametricTimer(), 0.0f, 1.0f);
    xPosition = m_xInitialPosition + (m_xTargetPosition - m_xInitialPosition) * fDistance;
}

// Player turns from the starting orientation to the target over the first fifth of the animation.
void Simp_Move_Pole_EnterBottom::GetOrient(Asura_Matrix_3x3 &xOrient) const
{
    Simp_ClientEntity_Actor *pxOwner = m_pxParentSystem->GetOwner();
    if (!pxOwner) {
        m_xInitialOrient.ToMatrix(xOrient);
    } else {
        Asura_Quat xCurrentQuat;
        xCurrentQuat.FromMatrix(*pxOwner->GetCurrentOrientation());
        Asura_Animation *pxAnimation = pxOwner->m_xShapeInstance.m_pxAnimation;
        Asura_AnimationController_Animation *pxController = pxAnimation->GetControllerAnimationFromHash(m_uControllerAnimationHash);
        if (pxController) {
            Asura_Quat xInitialQuat = m_xInitialOrient;
            float fDistance = Asura_Maths::ClampToRange(5.0f * pxController->GetParametricTimer(), 0.0f, 1.0f);
            xInitialQuat.Slerp(m_xTargetOrient, fDistance);
            xInitialQuat.ToMatrix(xOrient);
        }
    }
}

Simp_Move_Pole_EnterJump::Simp_Move_Pole_EnterJump(Simp_Movement_System *pxParentSystem)
    : Simp_Move_Pole_EnterBottom(pxParentSystem, 0x1eddede6)
{
    m_uAnimID = 92;
}

// The owner as the player.
inline Simp_ClientEntity_Player *Simp_Move_Pole::GetPlayer() const
{
    return (Simp_ClientEntity_Player *)m_pxParentSystem->GetOwner();
}

// Stick direction, read from the owner's input when it's pushed far enough.
inline bool Simp_Move_Pole::IsStickPushedUp() const
{
    Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)m_pxParentSystem->GetOwner();
    if (!pxPlayer)
        return false;
    Asura_Vector_2 xInput;
    float fSpeed;
    pxPlayer->GetInputMovement(0, &xInput, &fSpeed);
    if (fSpeed < 0.9f)
        return false;
    return !(xInput.y <= Asura_Maths::Abs(xInput.x));
}

inline bool Simp_Move_Pole::IsStickPushedDown() const
{
    Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)m_pxParentSystem->GetOwner();
    if (!pxPlayer)
        return false;
    Asura_Vector_2 xInput;
    float fSpeed;
    pxPlayer->GetInputMovement(0, &xInput, &fSpeed);
    if (fSpeed < 0.9f)
        return false;
    return !(-xInput.y <= Asura_Maths::Abs(xInput.x));
}

inline bool Simp_Move_Pole::IsStickPushedLeft() const
{
    Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)m_pxParentSystem->GetOwner();
    if (!pxPlayer)
        return false;
    Asura_Vector_2 xInput;
    float fSpeed;
    pxPlayer->GetInputMovement(0, &xInput, &fSpeed);
    if (fSpeed < 0.9f)
        return false;
    return !(-xInput.x <= Asura_Maths::Abs(xInput.y));
}

inline bool Simp_Move_Pole::IsStickPushedRight() const
{
    Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)m_pxParentSystem->GetOwner();
    if (!pxPlayer)
        return false;
    Asura_Vector_2 xInput;
    float fSpeed;
    pxPlayer->GetInputMovement(0, &xInput, &fSpeed);
    if (fSpeed < 0.9f)
        return false;
    return !(xInput.x <= Asura_Maths::Abs(xInput.y));
}

// Finds a compiled attractor by ID in the attractor system's hashed list.
static inline Asura_Attractor_Compiled *FindPoleAttractor(unsigned int uID)
{
    Asura_Attractor_System *pxSystem = Asura_Attractor_System::s_pxInstance;
    if (uID == 999)
        return 0;
    const Asura_Hashed_List<Asura_Attractor_Compiled> &xList = pxSystem->m_xHandler.m_xAttractorList;
    Asura_Attractor_Compiled *pxAttractor;
    Asura_Hashed_Node<Asura_Attractor_Compiled> *pxNode = xList.m_ppxHeadOfList[uID & (xList.m_uHashSize - 1)];
    for (; pxNode; pxNode = pxNode->m_pxNext) {
        pxAttractor = pxNode->m_pxObject;
        if (uID == pxAttractor->m_uID && !pxNode->m_bDeleted)
            return pxAttractor;
    }
    return 0;
}

Simp_Move_Pole_Rest::Simp_Move_Pole_Rest(Simp_Movement_System *pxParentSystem)
    : Simp_Move_Pole(pxParentSystem, 0x9b9d70f4)
{
    m_bIgnoreGravity = true;
    m_bResetPosing = true;
    m_bAlwaysCheckNextMoves = true;
    m_bLoopAnim = true;
    m_uAnimID = 86;
}

// Rest once no other move is still running.
bool Simp_Move_Pole_Rest::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move_Pole::ShouldStart(pxStartMsg))
        return false;

    if (m_pxParentSystem->IsMoveInProgress() && !m_pxParentSystem->m_pxCurrentMove->HasFinished())
        return false;

    return true;
}

// Pulling the stick down ends the rest once the player is above the pole's lower height.
bool Simp_Move_Pole_Rest::HasFinished() const
{
    Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)m_pxParentSystem->GetOwner();
    if (!pxPlayer)
        return true;

    if (pxPlayer->GetCurrentPosition()->y > m_fLowerHeightLimit) {
        Asura_Vector_2 xInputDir;
        float fDesiredMoveSpeed;
        pxPlayer->GetInputMovement(0, &xInputDir, &fDesiredMoveSpeed);
        if (fDesiredMoveSpeed < 0.9f)
            return false;
        return !(-xInputDir.y <= Asura_Maths::Abs(xInputDir.x));
    }

    return Simp_Move_Attractor::HasFinished();
}

unsigned int Simp_Move_Pole_Rest::GetFidgetAnim() const
{
    return Asura_Random::GetInt(87, 90);
}

Simp_Move_Pole_ClimbUp::Simp_Move_Pole_ClimbUp(Simp_Movement_System *pxParentSystem)
    : Simp_Move_Pole(pxParentSystem, 0x088152f0)
{
    m_bIgnoreGravity = true;
    m_bResetPosing = true;
    m_bAlwaysCheckNextMoves = true;
    m_bLoopAnim = true;
    m_uAnimID = 96;
    m_bCorrectToAttractorLine = true;
}

// Pushing the stick up climbs while the pole marker is below the pole's upper height and the buddy isn't in the way.
bool Simp_Move_Pole_ClimbUp::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move_Pole::ShouldStart(pxStartMsg))
        return false;

    if (!IsStickPushedUp())
        return false;

    Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)m_pxParentSystem->GetOwner();
    if (!pxPlayer)
        return false;

    Asura_Vector_3 xUpperPosition;
    if (!pxPlayer->m_xShapeInstance.GetMarkerLocationFromHash(m_uOffsetMarkerID, &xUpperPosition, 0, true, -1))
        return false;
    if (xUpperPosition.y <= m_fUpperHeightLimit)
        return false;

    return !IsBuddyAbove();
}

// Climb ends at the pole's upper height or under the buddy. Releasing the stick lets the loop end.
bool Simp_Move_Pole_ClimbUp::HasFinished() const
{
    if (Simp_Move_Attractor::HasFinished())
        return true;

    Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)m_pxParentSystem->GetOwner();
    if (!pxPlayer)
        return true;

    Asura_Vector_3 xUpperPosition;
    if (!pxPlayer->m_xShapeInstance.GetMarkerLocationFromHash(m_uOffsetMarkerID, &xUpperPosition, 0, true, -1))
        return false;
    if (xUpperPosition.y <= m_fUpperHeightLimit)
        return true;

    if (IsBuddyAbove())
        return true;

    if (!IsStickPushedUp()) {
        Asura_Animation *pxAnimation = pxPlayer->m_xShapeInstance.m_pxAnimation;
        Asura_AnimationController_Animation *pxController = pxAnimation->GetControllerAnimationFromHash(m_uControllerAnimationHash);
        if (pxController)
            pxController->SetLooped(false);
    }

    return false;
}

Simp_Move_Pole_SlideDown::Simp_Move_Pole_SlideDown(Simp_Movement_System *pxParentSystem)
    : Simp_Move_Pole(pxParentSystem, 0x228640b3), m_iSlideSoundID(-1)
{
    m_bIgnoreGravity = true;
    m_bResetPosing = true;
    m_bAlwaysCheckNextMoves = true;
    m_bLoopAnim = true;
    m_uAnimID = 99;
    m_bCorrectToAttractorLine = true;
}

// Pulling the stick down slides while the player is below the pole's lower height and the buddy isn't in the way.
bool Simp_Move_Pole_SlideDown::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move_Pole::ShouldStart(pxStartMsg))
        return false;

    if (!IsStickPushedDown())
        return false;

    Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)m_pxParentSystem->GetOwner();
    if (!pxPlayer)
        return false;

    if (pxPlayer->GetCurrentPosition()->y > m_fLowerHeightLimit)
        return false;

    return !IsBuddyInTheWay(0.7f);
}

// The slide plays its sound.
bool Simp_Move_Pole_SlideDown::Start(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move_Pole::Start(pxStartMsg))
        return false;

    const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xc50d51df, false);    // "char_hand_slide_lp_mtl"
    Asura_Sound_Event_System::PlayEvent(pxEvent, &m_iSlideSoundID, m_pxParentSystem->GetOwner()->GetCurrentPosition(), 1.0f);

    return true;
}

void Simp_Move_Pole_SlideDown::Finish()
{
    Asura_Sound_Event_System::Stop(m_iSlideSoundID);
    Simp_Move_Attractor::Finish();
}

void Simp_Move_Pole_SlideDown::Abort()
{
    Asura_Sound_Event_System::Stop(m_iSlideSoundID);
    Simp_Move_Attractor::Abort();
}

// Slide ends at the pole's lower height, above the buddy, or when the stick is released.
bool Simp_Move_Pole_SlideDown::HasFinished() const
{
    Simp_ClientEntity_Actor *pxOwner = m_pxParentSystem->GetOwner();
    if (!pxOwner)
        return true;

    if (pxOwner->GetCurrentPosition()->y >= m_fLowerHeightLimit)
        return true;

    if (IsBuddyInTheWay(0.7f))
        return true;

    return !IsStickPushedDown();
}

Simp_Move_Pole_SlideStop::Simp_Move_Pole_SlideStop(Simp_Movement_System *pxParentSystem)
    : Simp_Move_Pole(pxParentSystem, 0x228d2413)
{
    m_uAnimID = 100;
    m_bCorrectToAttractorLine = true;
    m_bIgnoreGravity = true;
    m_bResetPosing = true;
    m_bAlwaysCheckNextMoves = true;
}

// Stop once no other move is still running.
bool Simp_Move_Pole_SlideStop::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move_Pole::ShouldStart(pxStartMsg))
        return false;

    if (m_pxParentSystem->IsMoveInProgress() && !m_pxParentSystem->m_pxCurrentMove->HasFinished())
        return false;

    return true;
}

Simp_Move_Pole_TurnLeft::Simp_Move_Pole_TurnLeft(Simp_Movement_System *pxParentSystem)
    : Simp_Move_Pole(pxParentSystem, 0xd9231f24)
{
    m_uAnimID = 97;
    m_bIgnoreGravity = true;
    m_bResetPosing = true;
    m_bAlwaysCheckNextMoves = true;
    m_bWaitForAnim = true;
    m_bUseVelocity = false;
}

bool Simp_Move_Pole_TurnLeft::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move_Pole::ShouldStart(pxStartMsg))
        return false;

    return IsStickPushedLeft();
}

// Keeps the pole marker on the pole. The position along the pole is kept; the marker offset turns with the player.
void Simp_Move_Pole_TurnLeft::GetPosition(Asura_Vector_3 &xPosition) const
{
    Simp_Move_Attractor::GetPosition(xPosition);
    if (!m_uOffsetMarkerID)
        return;

    const Asura_Attractor_Compiled *pxAttractor = FindPoleAttractor(m_uAttractorID);
    if (!pxAttractor)
        return;

    Asura_Vector_3 xEnd0ToEnd1 = pxAttractor->m_axNodes[1].m_xPosition - pxAttractor->m_axNodes[0].m_xPosition;
    xEnd0ToEnd1.Normalise();
    Asura_Vector_3 xOffsetEnd0 = pxAttractor->m_axNodes[0].m_xPosition;

    Simp_ClientEntity_Actor *pxOwner = m_pxParentSystem->GetOwner();
    if (!pxOwner)
        return;

    Asura_Vector_3 xPoleOffset;
    pxOwner->m_xShapeInstance.GetMarkerLocationFromHash(m_uOffsetMarkerID, &xPoleOffset, 0, false, -1);
    Asura_Matrix_3x3 xOrient;
    GetOrient(xOrient);
    xOffsetEnd0 -= xPoleOffset * xOrient;

    Asura_Vector_3 xEnd0ToCharacter = xPosition - xOffsetEnd0;
    Asura_Vector_3 xOffsetAlongLine = xEnd0ToEnd1 * (xEnd0ToCharacter * xEnd0ToEnd1);
    xPosition = xOffsetEnd0 + xOffsetAlongLine;
}

// A quarter turn to the left over the animation.
void Simp_Move_Pole_TurnLeft::GetOrient(Asura_Matrix_3x3 &xOrient) const
{
    Simp_ClientEntity_Actor *pxOwner = m_pxParentSystem->GetOwner();
    if (!pxOwner) {
        m_xInitialOrient.ToMatrix(xOrient);
    } else {
        Asura_Animation *pxAnimation = pxOwner->m_xShapeInstance.m_pxAnimation;
        Asura_AnimationController_Animation *pxController =
            pxAnimation ? pxAnimation->GetControllerAnimationFromHash(m_uControllerAnimationHash) : 0;
        if (pxController) {
            float fTimer = Asura_Maths::ClampToRange(pxController->m_fParametricTimer, 0.0f, 1.0f);
            Asura_Euler_3 xEuler;
            m_xInitialOrient.ToEuler(xEuler);
            xEuler.y += 0.785398163397f * fTimer;
            xEuler.ToMatrix(xOrient);
        } else {
            Simp_Move_Attractor::GetOrient(xOrient);
        }
    }
}

Simp_Move_Pole_TurnRight::Simp_Move_Pole_TurnRight(Simp_Movement_System *pxParentSystem)
    : Simp_Move_Pole(pxParentSystem, 0x4b97269f)
{
    m_uAnimID = 98;
    m_bIgnoreGravity = true;
    m_bResetPosing = true;
    m_bAlwaysCheckNextMoves = true;
    m_bWaitForAnim = true;
    m_bUseVelocity = false;
}

bool Simp_Move_Pole_TurnRight::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move_Pole::ShouldStart(pxStartMsg))
        return false;

    return IsStickPushedRight();
}

// Same position as the left turn.
void Simp_Move_Pole_TurnRight::GetPosition(Asura_Vector_3 &xPosition) const
{
    Simp_Move_Attractor::GetPosition(xPosition);
    if (!m_uOffsetMarkerID)
        return;

    const Asura_Attractor_Compiled *pxAttractor = FindPoleAttractor(m_uAttractorID);
    if (!pxAttractor)
        return;

    Asura_Vector_3 xEnd0ToEnd1 = pxAttractor->m_axNodes[1].m_xPosition - pxAttractor->m_axNodes[0].m_xPosition;
    xEnd0ToEnd1.Normalise();
    Asura_Vector_3 xOffsetEnd0 = pxAttractor->m_axNodes[0].m_xPosition;

    Simp_ClientEntity_Actor *pxOwner = m_pxParentSystem->GetOwner();
    if (!pxOwner)
        return;

    Asura_Vector_3 xPoleOffset;
    pxOwner->m_xShapeInstance.GetMarkerLocationFromHash(m_uOffsetMarkerID, &xPoleOffset, 0, false, -1);
    Asura_Matrix_3x3 xOrient;
    GetOrient(xOrient);
    xOffsetEnd0 -= xPoleOffset * xOrient;

    Asura_Vector_3 xEnd0ToCharacter = xPosition - xOffsetEnd0;
    Asura_Vector_3 xOffsetAlongLine = xEnd0ToEnd1 * (xEnd0ToCharacter * xEnd0ToEnd1);
    xPosition = xOffsetEnd0 + xOffsetAlongLine;
}

// A quarter turn to the right over the animation.
void Simp_Move_Pole_TurnRight::GetOrient(Asura_Matrix_3x3 &xOrient) const
{
    Simp_ClientEntity_Actor *pxOwner = m_pxParentSystem->GetOwner();
    if (!pxOwner) {
        m_xInitialOrient.ToMatrix(xOrient);
    } else {
        Asura_Animation *pxAnimation = pxOwner->m_xShapeInstance.m_pxAnimation;
        Asura_AnimationController_Animation *pxController =
            pxAnimation ? pxAnimation->GetControllerAnimationFromHash(m_uControllerAnimationHash) : 0;
        if (pxController) {
            float fTimer = Asura_Maths::ClampToRange(pxController->m_fParametricTimer, 0.0f, 1.0f);
            Asura_Euler_3 xEuler;
            m_xInitialOrient.ToEuler(xEuler);
            xEuler.y -= 0.785398163397f * fTimer;
            xEuler.ToMatrix(xOrient);
        } else {
            Simp_Move_Attractor::GetOrient(xOrient);
        }
    }
}

#pragma recon_keep_overwritten_stores on
Simp_Move_Pole_ExitBottom::Simp_Move_Pole_ExitBottom(Simp_Movement_System *pxParentSystem)
    : Simp_Move_Pole(pxParentSystem, 0x0f5541e9)
{
    m_bResetPosing = true;
    m_bCorrectToAttractorLine = false;
    m_bAllowReentry = true;
    m_uAnimID = 93;
}
#pragma recon_keep_overwritten_stores reset

// Pulling the stick down at the pole's foot gets off when there's ground below.
bool Simp_Move_Pole_ExitBottom::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move_Pole::ShouldStart(pxStartMsg))
        return false;

    Simp_ClientEntity_Player *pxHumanOwner = (Simp_ClientEntity_Player *)m_pxParentSystem->GetOwner();
    if (!pxHumanOwner)
        return false;

    if (pxHumanOwner->GetCurrentPosition()->y < m_fLowerHeightLimit)
        return false;

    Asura_Vector_2 xInputDir;
    float fDesiredMoveSpeed;
    pxHumanOwner->GetInputMovement(0, &xInputDir, &fDesiredMoveSpeed);
    if (fDesiredMoveSpeed < 0.9f)
        return false;
    if (-xInputDir.y <= Asura_Maths::Abs(xInputDir.x))
        return false;

    Asura_LOS_InputData xInput;
    xInput.Initialise(*pxHumanOwner->GetCurrentPosition(), Asura_Vector_3(0.0f, 1.0f, 0.0f), 999, 0.7f);
    const Asura_LOS_OutputData *pxOutput = Asura_LOS::TestAgainstEnvironment(&xInput);
    return pxOutput->m_bHitEnvironment;
}
