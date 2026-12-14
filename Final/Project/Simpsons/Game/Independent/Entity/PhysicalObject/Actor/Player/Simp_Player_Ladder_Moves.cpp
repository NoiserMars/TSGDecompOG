// Player ladder moves. Ladder = attractor; player holds the ladder marker against it. Get on (ground, jump, top);
// rest; climb up one rung loop at a time; slide down, stop; get off at the bottom or top. Stick's vertical dir picks
// the move.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Simp_Player_Ladder_Moves.h"
#include "Simp_ClientEntity_Player.h"
#include "Simp_Movement_System.h"
#include "Simp_ServerEntity_InteractionTrigger.h"
#include "Asura_Chunk_Attractors.h"
#include "Asura_Physics_Object.h"
#include "Asura_Animation.h"
#include "Asura_AnimationController_Animation.h"
#include "Asura_Sound_Event_System.h"
#include "Asura_Matrix_3x3.h"
#include "Asura_Vector_2.h"
#include "Asura_Maths.h"
#include "Asura_Maths_Scalar.h"
#include "Asura_Random.h"
#include "Asura_Timers.h"
#include "MSL_math.h"

// The shape instance's animation.
inline Asura_Animation *Asura_Shape_Instance::GetAnimation() { return m_pxAnimation; }

// Ladder moves hold the player's ladder marker on the ladder and keep the camera behind the player.
Simp_Move_Ladder::Simp_Move_Ladder(Simp_Movement_System *pxParentSystem, unsigned int uHash)
    : Simp_Move_Attractor(pxParentSystem, uHash), m_fLowerHeightLimit(0.0f), m_fUpperHeightLimit(0.0f)
{
    m_uOffsetMarkerID = 0xbdd14422;    // "ladder"
    m_bCorrectToAttractorLine = true;
    m_bLockCameraBehindPlayer = true;
}

// The ladder attractor in front of the player gives the range of heights the player's feet can be at on it.
bool Simp_Move_Ladder::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move::ShouldStart(pxStartMsg))
        return false;

    const Asura_Attractor_Compiled *pxAttractor =
        m_pxParentSystem->GetBestCachedAttractor(0xbdd14422, AttractorCanBeUsed_Front, 0);    // "ladder"

    if (!pxAttractor)
        return false;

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
    m_fLowerHeightLimit = xLowerLimit.y;
    m_fUpperHeightLimit = fUpperHeight;
    Simp_ClientEntity_Actor *pxOwner = m_pxParentSystem->GetOwner();
    if (pxOwner) {
        m_fLowerHeightLimit -= 0.2f;
        Asura_Vector_3 xMarkerPos;
        pxOwner->m_xShapeInstance.GetMarkerLocationFromHash(0xbdd14422, &xMarkerPos, 0, false, -1);    // "ladder"
        m_fUpperHeightLimit -= xMarkerPos.y;
    }

    SetPendingAttractor(pxAttractor->m_uID);

    return true;
}

// Player stops colliding with the polygons a ladder passes through.
bool Simp_Move_Ladder::Start(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move_Attractor::Start(pxStartMsg))
        return false;

    Simp_ClientEntity_Actor *pxOwner = m_pxParentSystem->GetOwner();
    if (!pxOwner)
        return false;

    Asura_Physics_Object *pxDynamicObject = pxOwner->m_pxDynamicObject;
    if (!pxDynamicObject)
        return false;

    SetOwnerPolysToIgnore(pxDynamicObject->GetFlagsOfPolysToIgnore() | 0x800);

    return true;
}

// Player has to face the ladder from in front, with the ladder marker on it.
bool Simp_Move_Ladder::AttractorCanBeUsed_Front(const Asura_Attractor_Compiled *const pxAttractor)
{
    Simp_ClientEntity_Actor *pxActor = Simp_Movement_System::GetCallbackActor();

    Asura_Matrix_3x3 *xActorOri = pxActor->GetCurrentOrientation();
    Asura_Vector_3 xFacingDir(xActorOri->e13, xActorOri->e23, xActorOri->e33);
    Asura_Vector_3 xAttractorNormal;
    pxAttractor->GetNormal(xAttractorNormal);
    if (xAttractorNormal * xFacingDir > 0.0f)
        return false;

    Asura_Vector_3 xFlatActorOffset = *pxActor->GetCurrentPosition() - pxAttractor->m_axNodes[0].m_xPosition;
    xFlatActorOffset.y = 0.0f;
    if (xFlatActorOffset * xAttractorNormal <= 0.0f)
        return false;

    Asura_Vector_3 xMarkerPos;
    if (!pxActor->m_xShapeInstance.GetMarkerLocationFromHash(0xbdd14422, &xMarkerPos, 0, true, -1))    // "ladder"
        return false;

    xMarkerPos.y += 0.5f;
    return pxAttractor->Contains(xMarkerPos, 0.0f, 0.5f);
}

// Nearest rung height at or below the player's ladder marker, counted from the top of the ladder down.
float Simp_Move_Ladder::GetRungHeight() const
{
    Simp_ClientEntity_Actor *pxOwner = m_pxParentSystem->GetOwner();
    if (!pxOwner)
        return m_fLowerHeightLimit;

    Asura_Vector_3 xMarkerPos;
    pxOwner->m_xShapeInstance.GetMarkerLocationFromHash(0xbdd14422, &xMarkerPos, 0, true, -1);    // "ladder"
    float fMarkerHeight = xMarkerPos.y;
    return fMarkerHeight + (float)fmod(0.2f + m_fLowerHeightLimit - fMarkerHeight, 0.25);
}

// The owner as the player.
inline Simp_ClientEntity_Player *Simp_Move_Ladder::GetPlayer() const
{
    return (Simp_ClientEntity_Player *)m_pxParentSystem->GetOwner();
}

// Stick's vertical direction: -1 pushed up, 1 pulled down, else 0 (also when the player is missing or the stick is
// barely moved).
#define SIMP_LADDER_STICK_DIRECTION(iDirection)                      \
    {                                                                \
        Simp_ClientEntity_Player *pxStickPlayer = GetPlayer();       \
        if (!pxStickPlayer) {                                        \
            iDirection = 0;                                          \
        } else {                                                     \
            Asura_Vector_2 xInput;                                   \
            float fSpeed;                                            \
            pxStickPlayer->GetInputMovement(0, &xInput, &fSpeed);    \
            if (fSpeed < 0.9f)                                       \
                iDirection = 0;                                      \
            else if (xInput.y > Asura_Maths::Abs(xInput.x))          \
                iDirection = -1;                                     \
            else                                                     \
                iDirection = -xInput.y > Asura_Maths::Abs(xInput.x); \
        }                                                            \
    }

// The stick's vertical direction, as SIMP_LADDER_STICK_DIRECTION gives it.
int Simp_Move_Ladder::GetStickDirection() const
{
    Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)m_pxParentSystem->GetOwner();
    if (!pxPlayer)
        return 0;

    Asura_Vector_2 xInput;
    float fSpeed;
    pxPlayer->GetInputMovement(0, &xInput, &fSpeed);
    if (fSpeed < 0.9f)
        return 0;

    if (xInput.y > Asura_Maths::Abs(xInput.x))
        return -1;

    return -xInput.y > Asura_Maths::Abs(xInput.x);
}

// True if the buddy is in the way of a box just below the player.
bool Simp_Move_Ladder::IsBuddyBelow() const
{
    Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)m_pxParentSystem->GetOwner();
    return pxPlayer->DoesBoxIntersectWithBuddy(Asura_Vector_3(0.0f, -0.5f, 0.0f), false, 0.0f, 0.0f);
}

// True if the buddy is in the way of a box above the player.
bool Simp_Move_Ladder::IsBuddyAbove() const
{
    Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)m_pxParentSystem->GetOwner();
    return pxPlayer->DoesBoxIntersectWithBuddy(Asura_Vector_3(0.0f, 1.5f, 0.0f), false, 0.0f, 0.0f);
}

// True if the buddy is in the way of the player getting onto the ladder.
bool Simp_Move_Ladder::IsBuddyInTheWay() const
{
    Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)m_pxParentSystem->GetOwner();
    return pxPlayer->DoesBoxIntersectWithBuddy(Asura_Vector_3(0.0f, 0.0f, 0.0f), false, 0.1f, 0.3f);
}

Simp_Move_LadderEnter::Simp_Move_LadderEnter(Simp_Movement_System *pxParentSystem)
    : Simp_Move_Ladder(pxParentSystem, 0x21b9c33d)
{
    m_bIgnoreGravity = true;
    m_bHoldAnimAtEnd = true;
    m_fMovementSpeed = 4.0f;
    m_uAnimID = 76;
    m_bUseVelocity = false;
}

// Stick has to push the player towards the ladder from at least its foot, with room beside the buddy.
bool Simp_Move_LadderEnter::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move_Ladder::ShouldStart(pxStartMsg))
        return false;

    const Asura_Attractor_Compiled *pxAttractor = GetPendingAttractor();
    if (!pxAttractor)
        return false;

    Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)m_pxParentSystem->GetOwner();
    if (!pxPlayer)
        return false;

    const Asura_Vector_3 *xPlayerPos = pxPlayer->GetCurrentPosition();
    if (xPlayerPos->y < m_fUpperHeightLimit)
        return false;

    Asura_Vector_3 xActorOffset = pxAttractor->m_axNodes[0].m_xPosition - *xPlayerPos;
    xActorOffset.y = 0.0f;

    Asura_Vector_3 xInputDir;
    float fInputSpeed;
    pxPlayer->GetInputMovement(&xInputDir, 0, &fInputSpeed);
    if (fInputSpeed < 0.1f)
        return false;

    if (xInputDir * xActorOffset < 0.0f)
        return false;

    return !IsBuddyInTheWay();
}

bool Simp_Move_LadderEnter::Start(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move_Ladder::Start(pxStartMsg))
        return false;

    Asura_Matrix_3x3 xTargetOri;
    GetOrientOppositeAttractor(xTargetOri);
    Asura_Vector_3 xTargetPos;
    AlignMarkerWithAttractor(0xbdd14422, xTargetOri, m_xInitialPosition, xTargetPos);    // "ladder"
    SetTargetPosAndOri(xTargetPos, xTargetOri);
    Simp_ServerEntity_InteractionTrigger::ClientTrigger(SIMP_INTERACTION_PLAYER_LADDER);

    return true;
}

Simp_Move_LadderEnterJump::Simp_Move_LadderEnterJump(Simp_Movement_System *pxParentSystem)
    : Simp_Move_Ladder(pxParentSystem, 0xcae812bc)    // "Simp_Move_LadderEnterJump"
{
    m_bIgnoreGravity = true;
    m_bLoopAnim = true;
    m_fMovementSpeed = 4.0f;
    m_uAnimID = 73;
    m_bUseVelocity = false;
}

// Player has to be jumping upwards between the ladder's heights, with room beside the buddy.
bool Simp_Move_LadderEnterJump::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move_Ladder::ShouldStart(pxStartMsg))
        return false;

    if (!GetPendingAttractor())
        return false;

    Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)m_pxParentSystem->GetOwner();
    if (!pxPlayer)
        return false;

    float fHeight = pxPlayer->GetCurrentPosition()->y;
    if (fHeight < m_fUpperHeightLimit)
        return false;

    if (fHeight > m_fLowerHeightLimit)
        return false;

    Asura_Vector_3 xJumpV;
    pxPlayer->m_pxDynamicObject->GetActorJumpVelocity(xJumpV);
    if (xJumpV.y < 0.0f)
        return false;

    return !IsBuddyInTheWay();
}

bool Simp_Move_LadderEnterJump::Start(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move_Ladder::Start(pxStartMsg))
        return false;

    Asura_Matrix_3x3 xTargetOri;
    GetOrientOppositeAttractor(xTargetOri);
    Asura_Vector_3 xTargetPos;
    AlignMarkerWithAttractor(0xbdd14422, xTargetOri, m_xInitialPosition, xTargetPos);    // "ladder"

    Asura_Vector_3 xMarkerPos;
    m_pxParentSystem->GetOwner()->m_xShapeInstance.GetMarkerLocationFromHash(0xbdd14422, &xMarkerPos, 0, false, -1);    // "ladder"
    xTargetPos.y = GetRungHeight() - xMarkerPos.y;

    SetTargetPosAndOri(xTargetPos, xTargetOri);
    Simp_ServerEntity_InteractionTrigger::ClientTrigger(SIMP_INTERACTION_PLAYER_LADDER);

    return true;
}

bool Simp_Move_LadderEnterJump::HasFinished() const
{
    if (!m_pxParentSystem->GetOwner())
        return true;

    if (IsAtTargetPosition(true) && IsAtTargetOrientation(true))
        return true;

    return false;
}

Simp_Move_LadderRest::Simp_Move_LadderRest(Simp_Movement_System *pxParentSystem)
    : Simp_Move_Ladder(pxParentSystem, 0xa9eb0acd)
{
    m_bIgnoreGravity = true;
    m_bLoopAnim = true;
    m_bAnimatedTween = false;
    m_uAnimID = 73;
    m_bAlwaysCheckNextMoves = true;
    m_bCorrectToAttractorLine = true;
}

// Rest from at least the ladder's foot, unless the buddy is in the way below or another move is still running.
bool Simp_Move_LadderRest::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move_Ladder::ShouldStart(pxStartMsg))
        return false;

    Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)m_pxParentSystem->GetOwner();
    if (!pxPlayer)
        return false;

    if (pxPlayer->GetCurrentPosition()->y < m_fUpperHeightLimit)
        return false;

    if (IsBuddyBelow())
        return true;

    if (m_pxParentSystem->IsMoveInProgress() && !m_pxParentSystem->m_pxCurrentMove->HasFinished())
        return false;

    return true;
}

unsigned int Simp_Move_LadderRest::GetFidgetAnim() const
{
    return Asura_Random::GetInt(74, 75);
}

// Pulling the stick down ends the rest once the player is above the ladder's lower height.
bool Simp_Move_LadderRest::HasFinished() const
{
    Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)m_pxParentSystem->GetOwner();
    if (!pxPlayer)
        return true;

    if (pxPlayer->GetCurrentPosition()->y > m_fLowerHeightLimit && GetStickDirection() == 1)
        return true;

    return Simp_Move_Attractor::HasFinished();
}

Simp_Move_LadderClimbUp::Simp_Move_LadderClimbUp(Simp_Movement_System *pxParentSystem)
    : Simp_Move_Ladder(pxParentSystem, 0x998287b5), m_fDistanceMovedPerLoop(0.0f)
{
    m_bIgnoreGravity = true;
    m_bLoopAnim = true;
    m_uAnimID = 83;
    m_bCorrectToAttractorLine = true;
    m_bAlwaysCheckNextMoves = false;
    m_fAnimTweenInDuration = 0.0f;
    m_bAnimatedTween = false;
    m_bUseVelocity = false;
}

// Pushing the stick up climbs while the player is above the ladder's upper height and the buddy isn't in the way.
bool Simp_Move_LadderClimbUp::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move_Ladder::ShouldStart(pxStartMsg))
        return false;

    int iDirection;
    SIMP_LADDER_STICK_DIRECTION(iDirection);
    if (iDirection != -1)
        return false;

    Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)m_pxParentSystem->GetOwner();
    if (!pxPlayer)
        return false;

    if (pxPlayer->GetCurrentPosition()->y <= m_fUpperHeightLimit + 0.01f)
        return false;

    return !IsBuddyBelow();
}

// One loop of the climb animation moves the player up by its end position's height.
bool Simp_Move_LadderClimbUp::Start(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move_Ladder::Start(pxStartMsg))
        return false;

    Asura_Vector_3 xEndPos = Asura_Maths::ZeroVector3;
    m_pxParentSystem->GetAnimEndPosition(xEndPos, m_uAnimID, Asura_Maths::ZeroVector3, Asura_Maths::IdentityMatrix3x3,
                                         1.0f);
    m_fDistanceMovedPerLoop = xEndPos.y;

    return true;
}

// Each time the climb animation loops, the start and target positions move up a loop.
Simp_Move *Simp_Move_LadderClimbUp::Update()
{
    Asura_AnimationController_Animation *pxAnim = m_pxParentSystem->GetOwner()->GetCurrentAnimationController();
    if (pxAnim && pxAnim->HasLoopedThisFrame()) {
        m_xInitialPosition.y += m_fDistanceMovedPerLoop;
        m_xTargetPosition = m_xInitialPosition;
    }

    return Simp_Move::Update();
}

// Climb ends at the upper height, or when the buddy is in the way or the player jumps. Letting go of the stick stops
// the animation looping.
bool Simp_Move_LadderClimbUp::HasFinished() const
{
    if (Simp_Move_Attractor::HasFinished())
        return true;

    Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)m_pxParentSystem->GetOwner();
    if (!pxPlayer)
        return true;

    if (pxPlayer->GetCurrentPosition()->y <= m_fUpperHeightLimit + 0.01f)
        return true;

    if (IsBuddyBelow())
        return true;

    if (pxPlayer->m_bJumpRequested)
        return true;

    int iDirection;
    SIMP_LADDER_STICK_DIRECTION(iDirection);
    if (iDirection != -1) {
        Asura_AnimationController_Animation *pxController =
            pxPlayer->m_xShapeInstance.GetAnimation()->GetControllerAnimationFromHash(m_uControllerAnimationHash);
        if (pxController)
            pxController->SetLooped(false);
    }

    return false;
}

Simp_Move_LadderSlideDown::Simp_Move_LadderSlideDown(Simp_Movement_System *pxParentSystem)
    : Simp_Move_Ladder(pxParentSystem, 0x6c0d3338), m_fCurrentSpeedProportion(0.0f), m_iSoundHandle(-1)
{
    m_bIgnoreGravity = true;
    m_bLoopAnim = true;
    m_uAnimID = 84;
    m_bCorrectToAttractorLine = true;
    m_bAlwaysCheckNextMoves = true;
}

// Pulling the stick down slides while the player is below the ladder's lower height and the buddy isn't in the way.
bool Simp_Move_LadderSlideDown::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move_Ladder::ShouldStart(pxStartMsg))
        return false;

    int iDirection;
    SIMP_LADDER_STICK_DIRECTION(iDirection);
    if (iDirection != 1)
        return false;

    Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)m_pxParentSystem->GetOwner();
    if (!pxPlayer)
        return false;

    if (pxPlayer->GetCurrentPosition()->y > m_fLowerHeightLimit)
        return false;

    return !IsBuddyAbove();
}

bool Simp_Move_LadderSlideDown::Start(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move_Ladder::Start(pxStartMsg))
        return false;

    m_fCurrentSpeedProportion = 0.0f;
    const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xc50d51df, false);    // "char_hand_slide_lp_mtl"
    Asura_Sound_Event_System::PlayEvent(pxEvent, &m_iSoundHandle, m_pxParentSystem->GetOwner()->GetCurrentPosition(),
                                        1.0f);

    return true;
}

// The slide speeds up while the stick is held down.
Simp_Move *Simp_Move_LadderSlideDown::Update()
{
    if (!m_pxParentSystem->GetOwner())
        return 0;

    int iDirection;
    SIMP_LADDER_STICK_DIRECTION(iDirection);
    if (iDirection == 1)
        m_fCurrentSpeedProportion += Asura_Timers::GetGameTimeSlice();
    else
        m_fCurrentSpeedProportion = 0.0f;
    m_fCurrentSpeedProportion = Asura_Maths::ClampToRange(m_fCurrentSpeedProportion, 0.0f, 1.0f);

    return Simp_Move::Update();
}

void Simp_Move_LadderSlideDown::Finish()
{
    Asura_Sound_Event_System::Stop(m_iSoundHandle);
    Simp_Move_Attractor::Finish();
}

void Simp_Move_LadderSlideDown::Abort()
{
    Asura_Sound_Event_System::Stop(m_iSoundHandle);
    Simp_Move_Attractor::Abort();
}

bool Simp_Move_LadderSlideDown::HasFinished() const
{
    if (Simp_Move_Attractor::HasFinished())
        return true;

    int iDirection;
    SIMP_LADDER_STICK_DIRECTION(iDirection);
    return iDirection != 1;
}

void Simp_Move_LadderSlideDown::GetVelocity(Asura_Vector_3 &xVelocity) const
{
    Simp_Move_Attractor::GetVelocity(xVelocity);
    xVelocity *= m_fCurrentSpeedProportion;
}

Simp_Move_LadderSlideStop::Simp_Move_LadderSlideStop(Simp_Movement_System *pxParentSystem)
    : Simp_Move_Ladder(pxParentSystem, 0xce9748e9)    // "Simp_Move_LadderSlideStop"
{
    m_bIgnoreGravity = true;
    m_bLoopAnim = false;
    m_bUseAnimDuration = true;
    m_bUseVelocity = false;
    m_bCorrectToAttractorLine = false;
    m_uAnimID = 85;
}

// Slide stops when the buddy is in the way below, or the stick is no longer held down above the lower height.
bool Simp_Move_LadderSlideStop::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move_Ladder::ShouldStart(pxStartMsg))
        return false;

    if (IsBuddyAbove())
        return true;

    int iDirection;
    SIMP_LADDER_STICK_DIRECTION(iDirection);
    if (iDirection > 0) {
        Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)m_pxParentSystem->GetOwner();
        if (!pxPlayer)
            return false;

        if (pxPlayer->GetCurrentPosition()->y <= m_fLowerHeightLimit)
            return false;
    }

    return true;
}

// The player stops on the nearest rung.
bool Simp_Move_LadderSlideStop::Start(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move_Ladder::Start(pxStartMsg))
        return false;

    Simp_ClientEntity_Actor *pxOwner = m_pxParentSystem->GetOwner();
    if (!pxOwner)
        return false;

    Asura_Vector_3 xTargetPos = *pxOwner->GetCurrentPosition();
    xTargetPos.y = GetRungHeight();
    Asura_Vector_3 xMarkerPos;
    pxOwner->m_xShapeInstance.GetMarkerLocationFromHash(0xbdd14422, &xMarkerPos, 0, false, -1);    // "ladder"
    xTargetPos.y -= xMarkerPos.y;

    Asura_Matrix_3x3 xTargetOri;
    GetOrientOppositeAttractor(xTargetOri);
    SetTargetPosAndOri(xTargetPos, xTargetOri);

    return true;
}

Simp_Move_LadderExitBottom::Simp_Move_LadderExitBottom(Simp_Movement_System *pxParentSystem)
    : Simp_Move_Ladder(pxParentSystem, 0xff811b02)
{
    m_bIgnoreGravity = true;
    m_bAllowReentry = true;
    m_uAnimID = 80;
}

// Pulling the stick down at the ladder's lower height gets off when the ground is close.
bool Simp_Move_LadderExitBottom::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move_Ladder::ShouldStart(pxStartMsg))
        return false;

    Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)m_pxParentSystem->GetOwner();
    if (!pxPlayer)
        return false;

    if (GetStickDirection() <= 0)
        return false;

    if (pxPlayer->GetCurrentPosition()->y > m_fLowerHeightLimit) {
        float fHeightAboveGround;
        pxPlayer->GetShadowYPosition(&fHeightAboveGround, 0.0f);
        if (fHeightAboveGround <= 0.5f)
            return true;
    }

    return false;
}

Simp_Move_LadderExitTop::Simp_Move_LadderExitTop(Simp_Movement_System *pxParentSystem)
    : Simp_Move_Ladder(pxParentSystem, 0x03a4c4ad)    // "Simp_Move_LadderExitTop"
{
    m_bIgnoreGravity = true;
    m_bUseVelocity = false;
    m_bCorrectToAttractorLine = false;
    m_bAlwaysCheckNextMoves = true;
    m_uAnimID = 79;
}

// Pushing the stick up at the ladder's upper height gets off at the top.
bool Simp_Move_LadderExitTop::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move_Ladder::ShouldStart(pxStartMsg))
        return false;

    Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)m_pxParentSystem->GetOwner();
    if (!pxPlayer)
        return false;

    int iDirection;
    SIMP_LADDER_STICK_DIRECTION(iDirection);
    if (iDirection != -1)
        return false;

    return pxPlayer->GetCurrentPosition()->y <= m_fUpperHeightLimit + 0.01f;
}

// Player ends at the ladder's upper height, facing the way it faces now.
bool Simp_Move_LadderExitTop::Start(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move_Ladder::Start(pxStartMsg))
        return false;

    Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)m_pxParentSystem->GetOwner();
    if (!pxPlayer)
        return false;

    Asura_Vector_3 xTargetPos = *pxPlayer->GetCurrentPosition();
    xTargetPos.y = m_fUpperHeightLimit;
    SetTargetPosAndOri(xTargetPos, *pxPlayer->GetCurrentOrientation());

    return true;
}

Simp_Move_LadderEnterTop::Simp_Move_LadderEnterTop(Simp_Movement_System *pxParentSystem)
    : Simp_Move_Attractor(pxParentSystem, 0x71e69907)    // "Simp_Move_LadderEnterTop"
{
    m_bIgnoreGravity = true;
    m_bUseVelocity = false;
    m_uAnimID = 77;
}

// From the top of a ladder the player turns round onto it, feet marker on the ladder's top, as long as the buddy
// isn't in the way.
bool Simp_Move_LadderEnterTop::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move::ShouldStart(pxStartMsg))
        return false;

    Simp_ClientEntity_Player *pxPlayer;
    const Asura_Attractor_Compiled *pxAttractor =
        m_pxParentSystem->GetBestCachedAttractor(0xbdd14422, AttractorCanBeUsed_Top, 0);    // "ladder"
    if (!pxAttractor)
        return false;

    pxPlayer = (Simp_ClientEntity_Player *)m_pxParentSystem->GetOwner();
    Asura_Vector_3 xMarkerPos;
    if (!pxPlayer->m_xShapeInstance.GetMarkerLocationFromHash(0x2d9b53b8, &xMarkerPos, 0, false, -1))    // "ladder_top"
        return false;

    Asura_Vector_3 xLadderTop;
    if (pxAttractor->m_axNodes[0].m_xPosition.y > pxAttractor->m_axNodes[1].m_xPosition.y)
        xLadderTop = pxAttractor->m_axNodes[1].m_xPosition;
    else
        xLadderTop = pxAttractor->m_axNodes[0].m_xPosition;

    Asura_Matrix_3x3 xTargetOri;
    Asura_Vector_3 xAttractorNormal;
    pxAttractor->GetNormal(xAttractorNormal);
    Asura_Maths::OrientationFromDirection(xTargetOri, xAttractorNormal);
    xMarkerPos = xMarkerPos * xTargetOri;
    Asura_Vector_3 xTargetPos = xLadderTop - xMarkerPos;

    Asura_Vector_3 xOffset = xTargetPos - *pxPlayer->GetCurrentPosition();
    if (pxPlayer->DoesBoxIntersectWithBuddy(
            Asura_Vector_3(0.0f, 0.2f + pxPlayer->GetHeight(), 0.4f) * xTargetOri + xOffset, false, 0.0f, 0.0f))
        return false;

    if (pxPlayer->DoesBoxIntersectWithBuddy(Asura_Vector_3(0.0f, 0.2f, 0.3f) * xTargetOri + xOffset, false, 0.0f,
                                            0.0f))
        return false;

    SetTargetPosAndOri(xTargetPos, xTargetOri);
    SetPendingAttractor(pxAttractor->m_uID);

    return true;
}

// Player has to stand at the ladder's top facing away from it, with the feet marker on it.
bool Simp_Move_LadderEnterTop::AttractorCanBeUsed_Top(const Asura_Attractor_Compiled *const pxAttractor)
{
    Simp_ClientEntity_Actor *pxActor = Simp_Movement_System::GetCallbackActor();

    Asura_Matrix_3x3 *xActorOri = pxActor->GetCurrentOrientation();
    Asura_Vector_3 xFacingDir(xActorOri->e13, xActorOri->e23, xActorOri->e33);
    Asura_Vector_3 xAttractorNormal;
    pxAttractor->GetNormal(xAttractorNormal);
    if (xAttractorNormal * xFacingDir < 0.0f)
        return false;

    Asura_Vector_3 xMarkerPos;
    if (!pxActor->m_xShapeInstance.GetMarkerLocationFromHash(0x2d9b53b8, &xMarkerPos, 0, true, -1))    // "ladder_top"
        return false;

    float fTopY = Asura_Maths::Min(pxAttractor->m_axNodes[0].m_xPosition.y, pxAttractor->m_axNodes[1].m_xPosition.y);
    if (Asura_Maths::Abs(fTopY - xMarkerPos.y) > 0.1f)
        return false;

    return pxAttractor->Contains(xMarkerPos, 0.1f, 0.0f);
}
