// NPC moves. Punch, stunned, jump and land, the ladder moves, the Chocolate Bunny's attack, playing a server
// animation, mob attack and build, the hover/fly damage reactions and the dash attack.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_NPC_Moves.h"
#include "Simp_Movement_System.h"
#include "Simp_ClientEntity_Actor.h"
#include "Simp_ClientEntity_Player.h"
#include "Simp_ClientActor_NPC.h"
#include "Simp_ClientActor_Bunny.h"
#include "Simp_Player_Ladder_Moves.h"
#include "Simp_ServerEntity_Actor.h"
#include "Simp_PhysicalObject_Message.h"
#include "Asura_Chunk_Attractors.h"
#include "Asura_Physics_Object.h"
#include "Asura_Dynamic_Extents.h"
#include "Asura_Animation.h"
#include "Asura_AnimationController_Animation.h"
#include "Asura_AnimationBlend.h"
#include "Asura_Sound_Event_System.h"
#include "Asura_Bounding_Box.h"
#include "Asura_Matrix_3x3.h"
#include "Asura_Maths.h"
#include "Asura_Maths_Scalar.h"
#include "Asura_Maths_Sqrt.h"
#include "Asura_HashedList.h"
#include "MSL_math.h"
#include "Simp_Messages.h"

// One per engine file; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Whether the actor is stunned.
static inline bool IsActorStunned(const Simp_ClientEntity_Actor *pxActor)
{
    return pxActor->m_fStunTimer > 0.0f;
}

// True if a move has finished but isn't marked finished yet.
static inline bool IsMoveFinishing(const Simp_Move *pxMove)
{
    return pxMove->HasFinished() && !pxMove->m_bFinished;
}

// Height of the rung nearest the owner's ladder marker. Rungs are a quarter unit apart, counted from the top of the
// ladder in front of the owner. Returns the owner's height if there's no ladder.
static inline float GetNPCRungHeight(const Simp_Movement_System *pxSystem)
{
    Simp_ClientEntity_Actor *pxOwner = pxSystem->GetOwner();
    const Asura_Attractor_Compiled *pxLadder =
        pxSystem->GetBestCachedAttractor(0xbdd14422, Simp_Move_Ladder::AttractorCanBeUsed_Front, 0);    // "ladder"
    if (!pxLadder)
        return pxOwner->GetCurrentPosition()->y;
    Asura_Vector_3 xMarkerPos;
    pxOwner->m_xShapeInstance.GetMarkerLocationFromHash(0xbdd14422, &xMarkerPos, 0, true, -1);    // "ladder"
    float fMarkerHeight = xMarkerPos.y;
    float fLowerHeightLimit = pxLadder->m_axNodes[0].m_xPosition.y > pxLadder->m_axNodes[1].m_xPosition.y
                                  ? pxLadder->m_axNodes[0].m_xPosition.y
                                  : pxLadder->m_axNodes[1].m_xPosition.y;
    return fMarkerHeight + (float)fmod(0.4f + fLowerHeightLimit - fMarkerHeight, 0.25);
}

// Finds a compiled attractor by ID in the attractor system's hashed list; 999 is no attractor.
static inline const Asura_Attractor_Compiled *FindNPCMoveAttractor(unsigned int uID)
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

//-----------------------------------------------------------------------------
// Simp_NPC_Move_Punch
//-----------------------------------------------------------------------------
Simp_NPC_Move_Punch::Simp_NPC_Move_Punch(Simp_Movement_System *pxParentSystem)
    : Simp_Move_Melee(pxParentSystem, 0xbb3051e4)    // "Simp_NPC_Move_Punch"
{
    m_uAnimID = 30;
}

// Needs the actor to have asked for a punch; starting the punch takes the request.
bool Simp_NPC_Move_Punch::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    Simp_ClientEntity_Actor *pxActor = m_pxParentSystem->GetOwner();
    if (pxActor && pxActor->IsPunchRequested() && Simp_Move::ShouldStart(pxStartMsg)) {
        pxActor->RequestPunch(false);
        return true;
    }
    return false;
}

//-----------------------------------------------------------------------------
// Simp_NPC_Move_Stunned
//-----------------------------------------------------------------------------
Simp_NPC_Move_Stunned::Simp_NPC_Move_Stunned(Simp_Movement_System *pxParentSystem)
    : Simp_Move(pxParentSystem, 0x4dc909c9)    // "Simp_NPC_Move_Stunned"
{
    m_uAnimID = 40;
    m_bLoopAnim = true;
}

bool Simp_NPC_Move_Stunned::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    Simp_ClientEntity_Actor *pxActor = m_pxParentSystem->GetOwner();
    if (pxActor && IsActorStunned(pxActor))
        return Simp_Move::ShouldStart(pxStartMsg);
    return false;
}

bool Simp_NPC_Move_Stunned::HasFinished() const
{
    Simp_ClientEntity_Actor *pxActor = m_pxParentSystem->GetOwner();
    if (pxActor && !IsActorStunned(pxActor))
        return true;
    return Simp_Move::HasFinished();
}

//-----------------------------------------------------------------------------
// Simp_NPC_Move_Jump
//-----------------------------------------------------------------------------
Simp_NPC_Move_Jump::Simp_NPC_Move_Jump(Simp_Movement_System *pxParentSystem)
    : Simp_Move(pxParentSystem, 0xe4fed4b8)    // "Simp_NPC_Move_Jump"
{
    m_pxReservedPositionObject = 0;
    m_pxSoundEvent = 0;
    m_bAlwaysCheckNextMoves = false;
}

Simp_NPC_Move_Jump::~Simp_NPC_Move_Jump()
{
    if (m_pxReservedPositionObject) {
        Asura_Physics_Object::Destroy(m_pxReservedPositionObject);
        m_pxReservedPositionObject = 0;
    }
}

// Jumps to the start message's target position. High enough to clear 2.8 units, or, if the message asks for it, to
// get half a unit above a target that's higher still.
bool Simp_NPC_Move_Jump::Start(const Simp_Msg_Move_Start *pxStartMsg)
{
    m_uAnimID = 17;
    if (!Simp_Move::Start(pxStartMsg))
        return false;

    Simp_ClientEntity_Actor *pxActor = m_pxParentSystem->GetOwner();
    if (!pxActor)
        return false;

    Asura_Vector_3 *xActorPos = pxActor->GetCurrentPosition();
    const Asura_Vector_3 *xTargetPos = &pxStartMsg->m_xTargetPosition;
    Asura_Vector_3 xDirection = *xTargetPos - *xActorPos;
    if (xDirection.MagnitudeSquared() < 0.1f * 0.1f)
        return false;

    Asura_Vector_3 xHorizontalDir(xDirection.x, 0.0f, xDirection.z);
    Asura_Matrix_3x3 xTargetOri;
    Asura_Maths::OrientationFromDirection(xTargetOri, xDirection);
    SetTargetPosAndOri(*xTargetPos, xTargetOri);

    float fVerticalDistance = 2.8f;
    if (pxStartMsg->m_bJumpDown && xDirection.y < 0.0f)
        fVerticalDistance = 0.5f - xDirection.y;
    float fVerticalDistanceFromApex = xDirection.y + fVerticalDistance;
    if (fVerticalDistanceFromApex < 0.0f)
        return false;

    float fVerticalImpulse = Asura_Maths::Sqrt(72.0f * fVerticalDistance);
    float fTimeToApex = (1.0f / 30.0f) * fVerticalImpulse;
    float fTimeFromApex = Asura_Maths::Sqrt((1.0f / 30.0f) * (2.0f * fVerticalDistanceFromApex));
    float fTotalTime = fTimeToApex + fTimeFromApex;
    m_xHorizontalVelocity = xHorizontalDir / fTotalTime;

    Asura_Vector_3 xImpulse(0.0f, -fVerticalImpulse, 0.0f);
    Asura_Message *pxMessage = Asura_Network::CreateMessage(SIMP_MSGID_IMPULSE, sizeof(Simp_Msg_Impulse), 0, 0);
    if (pxMessage) {
        unsigned int uGuid = pxActor->Guid;
        pxMessage->To = uGuid;
        pxMessage->From = uGuid;
        Simp_Msg_Impulse *pxData = (Simp_Msg_Impulse *)pxMessage->m_pData;
        if (pxData) {
            pxData->m_xVector = xImpulse;
            pxData->m_bKillMomentum = true;
            pxData->m_bIsForce = false;
            pxData->m_bLimitedImpulse = false;
        }
        Asura_Network::Send(pxMessage, true, true);
    }

    if (m_pxSoundEvent)
        Asura_Sound_Event_System::PlayEvent(m_pxSoundEvent, 0, xActorPos, 1.0f);

    ReserveJumpPosition();
    return true;
}

// Plays the falling animation once the actor drops back to two units above where it jumped from.
Simp_Move *Simp_NPC_Move_Jump::Update()
{
    Simp_ClientEntity_Actor *pxActor = m_pxParentSystem->GetOwner();
    if (pxActor && m_uAnimID == 17) {
        Asura_Vector_3 *xActorPos = pxActor->GetCurrentPosition();
        float fCurrentHeight = xActorPos->y - m_xInitialPosition.y;
        if (fCurrentHeight < 2.0f) {
            m_uAnimID = 22;
            StartAnim();
        }
    }
    return Simp_Move::Update();
}

void Simp_NPC_Move_Jump::GetVelocity(Asura_Vector_3 &xVelocity) const
{
    xVelocity.x = m_xHorizontalVelocity.x;
    xVelocity.y = m_xHorizontalVelocity.y;
    xVelocity.z = m_xHorizontalVelocity.z;
}

void Simp_NPC_Move_Jump::GetOrient(Asura_Matrix_3x3 &xOrient) const
{
    Asura_Maths::OrientationFromDirection(xOrient, m_xHorizontalVelocity);
}

// Done once the actor's distance from its start, across the ground, is more than the target's.
bool Simp_NPC_Move_Jump::HasFinished() const
{
    if (Simp_Move::HasFinished())
        return true;
    Simp_ClientEntity_Actor *pxActor = m_pxParentSystem->GetOwner();
    if (!pxActor)
        return true;
    Asura_Vector_3 *xActorPos = pxActor->GetCurrentPosition();
    Asura_Vector_3 xJumpHorizontal = m_xTargetPosition - m_xInitialPosition;
    Asura_Vector_3 xCurrentHorizontal = *xActorPos - m_xInitialPosition;
    xJumpHorizontal.y = 0.0f;
    xCurrentHorizontal.y = 0.0f;
    return xCurrentHorizontal.MagnitudeSquared() > xJumpHorizontal.MagnitudeSquared();
}

void Simp_NPC_Move_Jump::Abort()
{
    Simp_Move::Abort();
    ReleaseJumpPosition();
}

void Simp_NPC_Move_Jump::Finish()
{
    Simp_Move::Finish();
    ReleaseJumpPosition();
}

// Destroys the landing spot's object and lets the actor collide with dynamic objects again.
inline void Simp_NPC_Move_Jump::ReleaseJumpPosition() const
{
    if (m_pxReservedPositionObject) {
        Asura_Physics_Object::Destroy(m_pxReservedPositionObject);
        m_pxReservedPositionObject = 0;
        Simp_ServerEntity_Actor *pxServerActor = Simp_ServerEntity_Actor::FindEntity(m_pxParentSystem->GetOwnerGuid());
        if (pxServerActor && pxServerActor->GetPhysicsObject())
            pxServerActor->GetPhysicsObject()->SetIgnoreDynamicObjects(false);
    }
}

// While a solid box waits on the landing spot the actor ignores dynamic objects. The box and the actor ignore each
// other.
void Simp_NPC_Move_Jump::ReserveJumpPosition() const
{
    Simp_ServerEntity_Actor *pxServerActor = Simp_ServerEntity_Actor::FindEntity(m_pxParentSystem->GetOwnerGuid());
    if (!pxServerActor)
        return;
    if (pxServerActor->GetPhysicsObject())
        pxServerActor->GetPhysicsObject()->SetIgnoreDynamicObjects(true);
    ReleaseJumpPosition();
    m_pxReservedPositionObject = Asura_Physics_Object::Create(ASURA_PHYSICS_OBJECT_EXTERNALCONTROL);
    if (m_pxReservedPositionObject) {
        m_pxReservedPositionObject->SetCollisionObject(Asura_Dynamic_Extents::GetCollisionObject(0, 0, 999));
        m_pxReservedPositionObject->SetCollisionProxy(Asura_Physics_Object::COLLISION_PROXY_OBB);
        m_pxReservedPositionObject->SetIgnore(false);
        m_pxReservedPositionObject->SetHandleToIgnore(
            !pxServerActor->GetPhysicsObject() ? -1 : pxServerActor->GetPhysicsObject()->GetHandle());
        m_pxReservedPositionObject->SetActorsShouldSlideOffMe(true);
        int iHandle = m_pxReservedPositionObject->GetHandle();
        if (pxServerActor->GetPhysicsObject())
            pxServerActor->GetPhysicsObject()->SetHandleToIgnore(iHandle);
        m_pxReservedPositionObject->TeleportTo(m_xTargetPosition);
    }
}

//-----------------------------------------------------------------------------
// Simp_NPC_Move_Land
//-----------------------------------------------------------------------------
Simp_NPC_Move_Land::Simp_NPC_Move_Land(Simp_Movement_System *pxParentSystem)
    : Simp_Move(pxParentSystem, 0xe4ff7275)    // "Simp_NPC_Move_Land"
{
    m_uAnimID = 18;
}

bool Simp_NPC_Move_Land::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    Simp_Move *pxMove = m_pxParentSystem->m_pxCurrentMove;
    if (pxMove && pxMove->m_uHash == 0xe366da00) {    // "Simp_Move_Flung"
        if (pxMove->HasFinished() || IsMoveFinishing(pxMove))
            return true;
    } else {
        return true;
    }
    return false;
}

// Tells the server the NPC has landed.
void Simp_NPC_Move_Land::Abort()
{
    Simp_Move::Abort();
    Asura_Message *pxMessage = Asura_Network::CreateMessage(SIMP_MSGID_REFRESH_ROUTE, 0, 0, 0);
    if (pxMessage) {
        pxMessage->To = m_pxParentSystem->GetOwnerGuid();
        pxMessage->From = m_pxParentSystem->GetOwnerGuid();
        Asura_Network::Send(pxMessage, true, true);
    }
}

void Simp_NPC_Move_Land::Finish()
{
    Simp_Move::Finish();
    Asura_Message *pxMessage = Asura_Network::CreateMessage(SIMP_MSGID_REFRESH_ROUTE, 0, 0, 0);
    if (pxMessage) {
        pxMessage->To = m_pxParentSystem->GetOwnerGuid();
        pxMessage->From = m_pxParentSystem->GetOwnerGuid();
        Asura_Network::Send(pxMessage, true, true);
    }
}

//-----------------------------------------------------------------------------
// Simp_NPC_Move_Ladder
//-----------------------------------------------------------------------------
// The NPC stops feeling gravity once it is on the ladder.
bool Simp_NPC_Move_Ladder::Start(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move_Attractor::Start(pxStartMsg))
        return false;
    Simp_ServerEntity_Actor *pxServerActor = Simp_ServerEntity_Actor::FindEntity(m_pxParentSystem->GetOwner()->Guid);
    if (pxServerActor)
        pxServerActor->GetPhysicsObject()->SetFeelsGravity(false);
    return true;
}

void Simp_NPC_Move_Ladder::Abort()
{
    Simp_ServerEntity_Actor *pxServerActor = Simp_ServerEntity_Actor::FindEntity(m_pxParentSystem->GetOwner()->Guid);
    if (pxServerActor)
        pxServerActor->GetPhysicsObject()->SetFeelsGravity(true);
    Simp_Move_Attractor::Abort();
}

void Simp_NPC_Move_Ladder::Finish()
{
    Simp_ServerEntity_Actor *pxServerActor = Simp_ServerEntity_Actor::FindEntity(m_pxParentSystem->GetOwner()->Guid);
    if (pxServerActor)
        pxServerActor->GetPhysicsObject()->SetFeelsGravity(true);
    Simp_Move_Attractor::Finish();
}

//-----------------------------------------------------------------------------
// Simp_NPC_Move_LadderEnter
//-----------------------------------------------------------------------------
Simp_NPC_Move_LadderEnter::Simp_NPC_Move_LadderEnter(Simp_Movement_System *pxParentSystem)
    : Simp_NPC_Move_Ladder(pxParentSystem, 0xea7a582c), m_bClimbingUp(true)    // "Simp_NPC_Move_LadderEnter"
{
    m_bHoldAnimAtEnd = false;
    m_bUseVelocity = false;
    m_fMovementSpeed = 4.0f;
}

// Gets on at the nearer end of the ladder. From the bottom, the ladder marker is lined up with the ladder; from the
// top, the NPC steps back from the top end.
bool Simp_NPC_Move_LadderEnter::Start(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!pxStartMsg)
        return false;
    unsigned int uAttractorID = ((const Simp_Msg_Move_Attractor_Start *)pxStartMsg)->m_uAttractorID;
    const Asura_Attractor_Compiled *pxAttractor = FindNPCMoveAttractor(uAttractorID);
    if (!pxAttractor)
        return false;

    Asura_Vector_3 xAxisPoint0 = pxAttractor->m_axNodes[0].m_xPosition;
    Asura_Vector_3 xAxisPoint1 = pxAttractor->m_axNodes[1].m_xPosition;
    Asura_Vector_3 xLowerAxisPoint = xAxisPoint0;
    Asura_Vector_3 xHigherAxisPoint = xAxisPoint1;
    if (xAxisPoint1.y > xAxisPoint0.y) {
        xLowerAxisPoint = xAxisPoint1;
        xHigherAxisPoint = xAxisPoint0;
    }

    Simp_ClientEntity_Actor *pxActor = (Simp_ClientEntity_Actor *)m_pxParentSystem->GetOwner();
    Asura_Vector_3 xOurPos = *pxActor->GetCurrentPosition();
    float fOurYToLowerY = Asura_Maths::Abs(xLowerAxisPoint.y - xOurPos.y);
    float fOurYToHigherY = Asura_Maths::Abs(xHigherAxisPoint.y - xOurPos.y);
    if (fOurYToLowerY < fOurYToHigherY) {
        m_uAnimID = 76;
        m_bClimbingUp = true;
    } else {
        m_uAnimID = 77;
        m_bClimbingUp = false;
    }

    SetPendingAttractor(uAttractorID);
    if (!Simp_NPC_Move_Ladder::Start(pxStartMsg))
        return false;

    if (m_bClimbingUp) {
        Asura_Matrix_3x3 xTargetOri;
        GetOrientOppositeAttractor(xTargetOri);
        Asura_Vector_3 xTargetPos;
        AlignMarkerWithAttractor(0xbdd14422, xTargetOri, xOurPos, xTargetPos);    // "ladder"
        SetTargetPosAndOri(xTargetPos, xTargetOri);
    } else {
        Asura_Vector_3 xMarkerPos;
        if (!pxActor->m_xShapeInstance.GetMarkerLocationFromHash(0x2d9b53b8, &xMarkerPos, 0, false, -1))    // "ladder_top"
            return false;
        Asura_Vector_3 xAttractorNormal;
        pxAttractor->GetNormal(xAttractorNormal);
        Asura_Matrix_3x3 xTargetOri;
        Asura_Maths::OrientationFromDirection(xTargetOri, xAttractorNormal);
        xMarkerPos = xMarkerPos * xTargetOri;
        Asura_Vector_3 xTargetPos = xHigherAxisPoint - xMarkerPos;
        SetTargetPosAndOri(xTargetPos, xTargetOri);
    }
    return true;
}

//-----------------------------------------------------------------------------
// Simp_NPC_Move_LadderClimbUp
//-----------------------------------------------------------------------------
Simp_NPC_Move_LadderClimbUp::Simp_NPC_Move_LadderClimbUp(Simp_Movement_System *pxParentSystem)
    : Simp_NPC_Move_Ladder(pxParentSystem, 0xc7774864), m_fLowerHeightLimit(0.0f), m_fUpperHeightLimit(0.0f),    // "Simp_NPC_Move_LadderClimbUp"
      m_fDistanceMovedPerLoop(0.0f)
{
    m_bLoopAnim = true;
    m_bUseVelocity = false;
    m_bCorrectToAttractorLine = true;
    m_bOrientationOppositeAttractor = true;
    m_uOffsetMarkerID = 0xbdd14422;    // "ladder"
    m_uAnimID = 83;
}

// Follows a ladder entry that climbs up, or another ladder move.
bool Simp_NPC_Move_LadderClimbUp::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move::ShouldStart(pxStartMsg))
        return false;
    Simp_Move *pxMove = m_pxParentSystem->m_pxCurrentMove;
    if (pxMove && pxMove->HasFinished()) {
        if (pxMove->m_uHash == 0xea7a582c) {    // "Simp_NPC_Move_LadderEnter"
            if (((Simp_NPC_Move_LadderEnter *)pxMove)->m_bClimbingUp)
                return true;
        } else if (((Simp_NPC_Move_LadderIdle *)pxMove)->m_bClimbingUp) {
            return true;
        }
    }
    return false;
}

// Climbs between the attractor's ends, measuring how far one animation loop moves the NPC.
bool Simp_NPC_Move_LadderClimbUp::Start(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_NPC_Move_Ladder::Start(pxStartMsg))
        return false;
    const Asura_Attractor_Compiled *pxAttractor = ((Simp_Move_Attractor *)m_pxPrevMove)->GetAttractor();
    if (!pxAttractor)
        return false;
    m_uAttractorID = pxAttractor->m_uID;

    Asura_Vector_3 xLowerLimit, xUpperLimit, xEndPos;
    if (pxAttractor->m_axNodes[0].m_xPosition.y > pxAttractor->m_axNodes[1].m_xPosition.y) {
        xLowerLimit = pxAttractor->m_axNodes[0].m_xPosition;
        xUpperLimit = pxAttractor->m_axNodes[1].m_xPosition;
    } else {
        xLowerLimit = pxAttractor->m_axNodes[1].m_xPosition;
        xUpperLimit = pxAttractor->m_axNodes[0].m_xPosition;
    }
    float fUpperHeightLimit = xUpperLimit.y;
    float fLowerHeightLimit = xLowerLimit.y;
    m_fLowerHeightLimit = fLowerHeightLimit;
    m_fUpperHeightLimit = fUpperHeightLimit;
    Simp_ClientEntity_Actor *pxActor = m_pxParentSystem->GetOwner();
    if (pxActor) {
        m_fLowerHeightLimit -= 0.4f;
        Asura_Vector_3 xMarkerPos;
        if (pxActor->m_xShapeInstance.GetMarkerLocationFromHash(0xbdd14422, &xMarkerPos, 0, false, -1))    // "ladder"
            m_fUpperHeightLimit -= xMarkerPos.y;
    }

    xEndPos = Asura_Maths::ZeroVector3;
    m_pxParentSystem->GetAnimEndPosition(xEndPos, m_uAnimID, Asura_Maths::ZeroVector3, Asura_Maths::IdentityMatrix3x3,
                                         1.0f);
    m_fDistanceMovedPerLoop = xEndPos.y;
    m_bAlwaysCheckNextMoves = false;
    m_bJustStarted = true;
    return true;
}

// Stops below a player in the way; otherwise moves the start position up by one loop's distance each loop.
Simp_Move *Simp_NPC_Move_LadderClimbUp::Update()
{
    if (m_bJustStarted)
        m_bJustStarted = false;

    Simp_ClientEntity_Actor *pxActor = m_pxParentSystem->GetOwner();
    Asura_AnimationController_Animation *pxAnim = pxActor->GetCurrentAnimationController();
    if (pxAnim) {
        for (Asura_Hashed_List_ConstIt<Simp_ClientEntity_Player> xIt(&Simp_ClientEntity_Player::s_xList); !xIt.Done();
             xIt.Next()) {
            const Simp_ClientEntity_Player *pxPlayer = xIt.GetCurrent();
            if (pxPlayer->m_eCharacterType != pxActor->m_eCharacterType && pxPlayer->m_eCharacterType != 6) {
                Asura_Bounding_Box xPlayerBox = pxPlayer->m_pxDynamicObject->GetBoundingBox();
                Asura_Bounding_Box xBox =
                    Simp_ServerEntity_Actor::FindEntity(pxActor->Guid)->GetPhysicsObject()->GetBoundingBox();
                xBox.Grow(0.5f);
                xBox.MaxY -= 0.5f;
                xBox.Displace(Asura_Vector_3(0.0f, m_fDistanceMovedPerLoop, 0.0f));
                if (xPlayerBox.Intersects(xBox) &&
                    pxPlayer->GetCurrentPosition()->y <= pxActor->GetCurrentPosition()->y) {
                    m_bAlwaysCheckNextMoves = true;
                    return Simp_Move::Update();
                }
            }
        }

        if (pxAnim->HasLoopedThisFrame()) {
            m_xInitialPosition.y += m_fDistanceMovedPerLoop;
            m_xTargetPosition = m_xInitialPosition;
        }
    }
    return Simp_Move::Update();
}

bool Simp_NPC_Move_LadderClimbUp::HasFinished() const
{
    if (Simp_Move_Attractor::HasFinished())
        return true;
    Simp_ClientEntity_Actor *pxActor = m_pxParentSystem->GetOwner();
    if (!pxActor)
        return true;
    bool bFinished = pxActor->GetCurrentPosition()->y <= 0.01f + m_fUpperHeightLimit;
    return bFinished;
}

void Simp_NPC_Move_LadderClimbUp::GetPosition(Asura_Vector_3 &xPosition) const
{
    if (m_bJustStarted)
        xPosition = m_xInitialPosition;
    else
        Simp_Move_Attractor::GetPosition(xPosition);
}

//-----------------------------------------------------------------------------
// Simp_NPC_Move_LadderClimbDown
//-----------------------------------------------------------------------------
Simp_NPC_Move_LadderClimbDown::Simp_NPC_Move_LadderClimbDown(Simp_Movement_System *pxParentSystem)
    : Simp_NPC_Move_Ladder(pxParentSystem, 0xc6bf102b), m_fLowerHeightLimit(0.0f), m_fUpperHeightLimit(0.0f)    // "Simp_NPC_Move_LadderClimbDown"
{
    m_bLoopAnim = true;
    m_bUseVelocity = false;
    m_bCorrectToAttractorLine = true;
    m_bOrientationOppositeAttractor = true;
    m_uOffsetMarkerID = 0xbdd14422;    // "ladder"
    m_uAnimID = 84;
}

// Follows a ladder entry from the top, or a wait on the ladder that climbs down.
bool Simp_NPC_Move_LadderClimbDown::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move::ShouldStart(pxStartMsg))
        return false;
    Simp_Move *pxMove = m_pxParentSystem->m_pxCurrentMove;
    if (pxMove && pxMove->HasFinished()) {
        if (pxMove->m_uHash == 0xea7a582c) {    // "Simp_NPC_Move_LadderEnter"
            if (!((Simp_NPC_Move_LadderEnter *)pxMove)->m_bClimbingUp)
                return true;
        } else if (!((Simp_NPC_Move_LadderIdle *)pxMove)->m_bClimbingUp) {
            return true;
        }
    }
    return false;
}

bool Simp_NPC_Move_LadderClimbDown::Start(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_NPC_Move_Ladder::Start(pxStartMsg))
        return false;
    const Asura_Attractor_Compiled *pxAttractor = ((Simp_Move_Attractor *)m_pxPrevMove)->GetAttractor();
    if (!pxAttractor)
        return false;
    m_uAttractorID = pxAttractor->m_uID;

    Asura_Vector_3 xLowerLimit, xUpperLimit, xEndPos;
    if (pxAttractor->m_axNodes[0].m_xPosition.y > pxAttractor->m_axNodes[1].m_xPosition.y) {
        xLowerLimit = pxAttractor->m_axNodes[0].m_xPosition;
        xUpperLimit = pxAttractor->m_axNodes[1].m_xPosition;
    } else {
        xLowerLimit = pxAttractor->m_axNodes[1].m_xPosition;
        xUpperLimit = pxAttractor->m_axNodes[0].m_xPosition;
    }
    float fUpperHeightLimit = xUpperLimit.y;
    float fLowerHeightLimit = xLowerLimit.y;
    m_fLowerHeightLimit = fLowerHeightLimit;
    m_fUpperHeightLimit = fUpperHeightLimit;
    Simp_ClientEntity_Actor *pxActor = m_pxParentSystem->GetOwner();
    if (pxActor) {
        m_fLowerHeightLimit -= 0.4f;
        m_fUpperHeightLimit += pxActor->GetHeight();
    }

    xEndPos = Asura_Maths::ZeroVector3;
    m_pxParentSystem->GetAnimEndPosition(xEndPos, m_uAnimID, Asura_Maths::ZeroVector3, Asura_Maths::IdentityMatrix3x3,
                                         1.0f);
    m_fDistanceMovedPerLoop = xEndPos.y;
    m_bAlwaysCheckNextMoves = false;
    m_bJustStarted = true;
    return true;
}

// Stops above a player in the way; otherwise moves the start position down by one loop's distance each loop.
Simp_Move *Simp_NPC_Move_LadderClimbDown::Update()
{
    if (m_bJustStarted)
        m_bJustStarted = false;

    Simp_ClientEntity_Actor *pxActor = m_pxParentSystem->GetOwner();
    Asura_AnimationController_Animation *pxAnim = pxActor->GetCurrentAnimationController();
    if (pxAnim) {
        for (Asura_Hashed_List_ConstIt<Simp_ClientEntity_Player> xIt(&Simp_ClientEntity_Player::s_xList); !xIt.Done();
             xIt.Next()) {
            const Simp_ClientEntity_Player *pxPlayer = xIt.GetCurrent();
            if (pxPlayer->m_eCharacterType != pxActor->m_eCharacterType && pxPlayer->m_eCharacterType != 6) {
                Asura_Bounding_Box xPlayerBox = pxPlayer->m_pxDynamicObject->GetBoundingBox();
                Asura_Bounding_Box xBox =
                    Simp_ServerEntity_Actor::FindEntity(pxActor->Guid)->GetPhysicsObject()->GetBoundingBox();
                xBox.Displace(Asura_Vector_3(0.0f, 1.75f, 0.0f));
                xBox.Grow(0.5f);
                xBox.MinY += 0.5f;
                if (xPlayerBox.Intersects(xBox)) {
                    m_bAlwaysCheckNextMoves = true;
                    return Simp_Move::Update();
                }
                xBox.Displace(Asura_Vector_3(0.0f, 1.75f, 0.0f));
                if (xPlayerBox.Intersects(xBox)) {
                    m_bAlwaysCheckNextMoves = true;
                    return Simp_Move::Update();
                }
            }
        }

        if (pxAnim->HasLoopedThisFrame()) {
            m_xInitialPosition.y += m_fDistanceMovedPerLoop;
            m_xTargetPosition = m_xInitialPosition;
        }
    }
    return Simp_Move::Update();
}

bool Simp_NPC_Move_LadderClimbDown::HasFinished() const
{
    if (Simp_Move_Attractor::HasFinished())
        return true;
    Simp_ClientEntity_Actor *pxActor = m_pxParentSystem->GetOwner();
    if (!pxActor)
        return true;
    bool bFinished = pxActor->GetCurrentPosition()->y >= m_fLowerHeightLimit;
    return bFinished;
}

void Simp_NPC_Move_LadderClimbDown::GetPosition(Asura_Vector_3 &xPosition) const
{
    if (m_bJustStarted)
        xPosition = m_xInitialPosition;
    else
        Simp_Move_Attractor::GetPosition(xPosition);
}

//-----------------------------------------------------------------------------
// Simp_NPC_Move_LadderExit
//-----------------------------------------------------------------------------
Simp_NPC_Move_LadderExit::Simp_NPC_Move_LadderExit(Simp_Movement_System *pxParentSystem)
    : Simp_NPC_Move_Ladder(pxParentSystem, 0x415eed4a)    // "Simp_NPC_Move_LadderExit"
{
    m_bUseVelocity = false;
}

bool Simp_NPC_Move_LadderExit::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move::ShouldStart(pxStartMsg))
        return false;
    Simp_Move *pxMove = m_pxParentSystem->m_pxCurrentMove;
    if (pxMove && pxMove->HasFinished())
        return true;
    return false;
}

// Gets off at whichever end of the ladder is nearer.
bool Simp_NPC_Move_LadderExit::Start(const Simp_Msg_Move_Start *pxStartMsg)
{
    const Asura_Attractor_Compiled *pxAttractor =
        ((Simp_Move_Attractor *)m_pxParentSystem->m_pxCurrentMove)->GetAttractor();
    if (!pxAttractor)
        return false;
    SetPendingAttractor(pxAttractor->m_uID);

    Asura_Vector_3 xAxisPoint0 = pxAttractor->m_axNodes[0].m_xPosition;
    Asura_Vector_3 xAxisPoint1 = pxAttractor->m_axNodes[1].m_xPosition;
    Asura_Vector_3 xHigherAxisPoint = xAxisPoint0;
    Asura_Vector_3 xLowerAxisPoint = xAxisPoint1;
    if (xAxisPoint1.y < xAxisPoint0.y) {
        xHigherAxisPoint = xAxisPoint1;
        xLowerAxisPoint = xAxisPoint0;
    }
    Asura_Vector_3 xOurPos = *m_pxParentSystem->GetOwner()->GetCurrentPosition();
    float fOurYToLowerY = Asura_Maths::Abs(xLowerAxisPoint.y - xOurPos.y);
    float fOurYToHigherY = Asura_Maths::Abs(xHigherAxisPoint.y - xOurPos.y);
    if (fOurYToLowerY < fOurYToHigherY)
        m_uAnimID = 80;
    else
        m_uAnimID = 79;

    if (!Simp_NPC_Move_Ladder::Start(pxStartMsg))
        return false;
    m_bJustStarted = true;
    return true;
}

Simp_Move *Simp_NPC_Move_LadderExit::Update()
{
    if (m_bJustStarted)
        m_bJustStarted = false;
    return Simp_Move::Update();
}

void Simp_NPC_Move_LadderExit::GetPosition(Asura_Vector_3 &xPosition) const
{
    if (m_bJustStarted)
        xPosition = m_xInitialPosition;
    else
        Simp_Move_Attractor::GetPosition(xPosition);
}

//-----------------------------------------------------------------------------
// Simp_NPC_Move_LadderIdle
//-----------------------------------------------------------------------------
Simp_NPC_Move_LadderIdle::Simp_NPC_Move_LadderIdle(Simp_Movement_System *pxParentSystem)
    : Simp_NPC_Move_Ladder(pxParentSystem, 0x41607400), m_bClimbingUp(false)    // "Simp_NPC_Move_LadderIdle"
{
    m_bLoopAnim = true;
    m_bAnimatedTween = false;
    m_uAnimID = 73;
    m_bAlwaysCheckNextMoves = true;
    m_bCorrectToAttractorLine = true;
    m_bOrientationOppositeAttractor = true;
    m_uOffsetMarkerID = 0xbdd14422;    // "ladder"
}

// Follows a slide stop (on the way down) or a climb up that a player stopped.
bool Simp_NPC_Move_LadderIdle::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move::ShouldStart(pxStartMsg))
        return false;
    if (m_pxParentSystem->IsMoveInProgress()) {
        if (m_pxParentSystem->m_pxCurrentMove->m_uHash == 0xfbdb8c87 &&    // "Simp_NPC_Move_LadderSlideStop"
            m_pxParentSystem->m_pxCurrentMove->HasFinished()) {
            m_bClimbingUp = false;
            return true;
        }
        if (m_pxParentSystem->m_pxCurrentMove->m_uHash == 0xc7774864 &&    // "Simp_NPC_Move_LadderClimbUp"
            !m_pxParentSystem->m_pxCurrentMove->HasFinished()) {
            m_bClimbingUp = true;
            return true;
        }
    }
    return false;
}

bool Simp_NPC_Move_LadderIdle::Start(const Simp_Msg_Move_Start *pxStartMsg)
{
    const Asura_Attractor_Compiled *pxAttractor =
        ((Simp_Move_Attractor *)m_pxParentSystem->m_pxCurrentMove)->GetAttractor();
    if (!pxAttractor)
        return false;
    SetPendingAttractor(pxAttractor->m_uID);
    return Simp_NPC_Move_Ladder::Start(pxStartMsg);
}

// Waits while the first other player is in the way (below the NPC when it climbs down, above it otherwise).
bool Simp_NPC_Move_LadderIdle::HasFinished() const
{
    Simp_ClientEntity_Actor *pxActor = m_pxParentSystem->GetOwner();
    for (Asura_Hashed_List_ConstIt<Simp_ClientEntity_Player> xIt(&Simp_ClientEntity_Player::s_xList); !xIt.Done();
         xIt.Next()) {
        const Simp_ClientEntity_Player *pxPlayer = xIt.GetCurrent();
        if (pxPlayer->m_eCharacterType != pxActor->m_eCharacterType && pxPlayer->m_eCharacterType != 6) {
            Asura_Bounding_Box xPlayerBox = pxPlayer->m_pxDynamicObject->GetBoundingBox();
            Asura_Bounding_Box xBox =
                Simp_ServerEntity_Actor::FindEntity(pxActor->Guid)->GetPhysicsObject()->GetBoundingBox();
            xBox.Grow(0.5f);
            if (m_bClimbingUp) {
                xBox.MaxY -= 0.5f;
                xBox.Displace(Asura_Vector_3(0.0f, -1.5f, 0.0f));
            } else {
                xBox.MinY += 0.5f;
                xBox.Displace(Asura_Vector_3(0.0f, 1.75f, 0.0f));
            }
            if (xPlayerBox.Intersects(xBox))
                return false;
            if (!m_bClimbingUp) {
                xBox.Displace(Asura_Vector_3(0.0f, 1.75f, 0.0f));
                if (xPlayerBox.Intersects(xBox))
                    return false;
            } else if (pxPlayer->GetCurrentPosition()->y <= pxActor->GetCurrentPosition()->y) {
                return false;
            }
            return true;
        }
    }
    return true;
}

//-----------------------------------------------------------------------------
// Simp_NPC_Move_LadderSlideStop
//-----------------------------------------------------------------------------
Simp_NPC_Move_LadderSlideStop::Simp_NPC_Move_LadderSlideStop(Simp_Movement_System *pxParentSystem)
    : Simp_NPC_Move_Ladder(pxParentSystem, 0xfbdb8c87)    // "Simp_NPC_Move_LadderSlideStop"
{
    m_bLoopAnim = false;
    m_bUseAnimDuration = true;
    m_bUseVelocity = false;
    m_uAnimID = 85;
}

bool Simp_NPC_Move_LadderSlideStop::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move::ShouldStart(pxStartMsg))
        return false;
    Simp_Move *pxMove = m_pxParentSystem->m_pxCurrentMove;
    if (pxMove->m_uHash == 0xc6bf102b && !pxMove->HasFinished())    // "Simp_NPC_Move_LadderClimbDown"
        return true;
    return false;
}

// Stops with the ladder marker level with the nearest rung. Rungs are a quarter unit apart.
bool Simp_NPC_Move_LadderSlideStop::Start(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_NPC_Move_Ladder::Start(pxStartMsg))
        return false;
    Simp_ClientEntity_Actor *pxActor = (Simp_ClientEntity_Actor *)m_pxParentSystem->GetOwner();
    if (!pxActor)
        return false;
    const Asura_Attractor_Compiled *pxAttractor =
        ((Simp_Move_Attractor *)m_pxParentSystem->m_pxCurrentMove)->GetAttractor();
    if (!pxAttractor)
        return false;
    m_uAttractorID = pxAttractor->m_uID;

    Asura_Vector_3 xTargetPos = *pxActor->GetCurrentPosition();
    xTargetPos.y = GetNPCRungHeight(m_pxParentSystem);
    Asura_Vector_3 xMarkerPos;
    pxActor->m_xShapeInstance.GetMarkerLocationFromHash(0xbdd14422, &xMarkerPos, 0, false, -1);    // "ladder"
    xTargetPos.y -= xMarkerPos.y;
    Asura_Matrix_3x3 xTargetOri;
    GetOrientOppositeAttractor(xTargetOri);
    SetTargetPosAndOri(xTargetPos, xTargetOri);
    return true;
}

//-----------------------------------------------------------------------------
// Simp_NPC_Move_BunnyAttack
//-----------------------------------------------------------------------------
Simp_NPC_Move_BunnyAttack::Simp_NPC_Move_BunnyAttack(Simp_Movement_System *pxParentSystem)
    : Simp_Move_Melee(pxParentSystem, 0x0e905b84)    // "Simp_NPC_Move_BunnyAttack"
{
    m_bAlwaysCheckNextMoves = true;
    m_bUsingActualHashID = true;
    Simp_ClientActor_Bunny *pxBunny =
        FindAttractorParent(Simp_ClientActor_Bunny::s_xList, m_pxParentSystem->GetOwner()->Guid);
    if (pxBunny && pxBunny->m_eCharacterType == 5)
        m_uAnimID = 0x598c3e3d;    // "choc_bunny_white_attack"
    else
        m_uAnimID = 0x1ec78486;    // "Choc_Bunny_High_attack"
}

bool Simp_NPC_Move_BunnyAttack::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    Simp_ClientActor_Bunny *pxBunny =
        FindAttractorParent(Simp_ClientActor_Bunny::s_xList, m_pxParentSystem->GetOwner()->Guid);
    if (pxBunny && pxBunny->IsPunchRequested() && Simp_Move::ShouldStart(pxStartMsg)) {
        pxBunny->RequestPunch(false);
        return true;
    }
    return false;
}

bool Simp_NPC_Move_BunnyAttack::HasFinished() const
{
    Simp_ClientEntity_Actor *pxActor = m_pxParentSystem->GetOwner();
    if (!pxActor)
        return true;
    Asura_Animation *pxAnimation = pxActor->m_xShapeInstance.m_pxAnimation;
    if (pxAnimation && m_uControllerAnimationHash) {
        Asura_AnimationController_Animation *pxController =
            pxAnimation->GetControllerAnimationFromHash(m_uControllerAnimationHash);
        if (!pxController || pxController->IsFinished())
            return true;
        return false;
    }
    return true;
}

//-----------------------------------------------------------------------------
// Simp_NPC_Move_Play_Anim
//-----------------------------------------------------------------------------
Simp_NPC_Move_Play_Anim::Simp_NPC_Move_Play_Anim(Simp_Movement_System *pxParentSystem)
    : Simp_Move(pxParentSystem, 0xf3cab5f2)    // "Simp_NPC_Move_Play_Anim"
{
    m_bWaitForAnim = true;
    m_bUsingActualHashID = true;
    m_uAnimID = 0;
    m_bUseVelocity = false;
}

bool Simp_NPC_Move_Play_Anim::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    Simp_ClientActor_NPC *pxClient = (Simp_ClientActor_NPC *)m_pxParentSystem->GetOwner();
    if (pxClient && ((pxClient->m_uCodeAnimFlags & 0x80) || (pxClient->m_uCodeAnimFlags & 0x100)) &&
        Simp_Move::ShouldStart(pxStartMsg) && pxClient->m_uAnimToPlay) {
        m_uAnimID = pxClient->m_uAnimToPlay;
        return true;
    }
    return false;
}

bool Simp_NPC_Move_Play_Anim::HasFinished() const
{
    Simp_ClientActor_NPC *pxClient = (Simp_ClientActor_NPC *)m_pxParentSystem->GetOwner();
    if (pxClient) {
        if (pxClient->m_uCodeAnimFlags & 0x80)
            return Simp_Move::HasFinished();
        else if (pxClient->m_uCodeAnimFlags & 0x100)
            return pxClient->m_uAnimToPlay == 0;
        else
            return true;
    }
    return true;
}

void Simp_NPC_Move_Play_Anim::Finish()
{
    Simp_Move::Finish();
    Simp_ClientActor_NPC *pxClient = (Simp_ClientActor_NPC *)m_pxParentSystem->GetOwner();
    if (pxClient) {
        pxClient->m_uAnimToPlay = 0;
        Asura_Animation *pxAnimation = pxClient->m_xShapeInstance.m_pxAnimation;
        Asura_AnimationController_Animation *pxController =
            pxAnimation ? pxAnimation->GetControllerAnimationFromHash(m_uControllerAnimationHash) : 0;
        if (pxController)
            pxController->m_uFlags &= ~0x1000000;
    }
}

//-----------------------------------------------------------------------------
// Simp_NPC_Move_MobAttack
//-----------------------------------------------------------------------------
Simp_NPC_Move_MobAttack::Simp_NPC_Move_MobAttack(Simp_Movement_System *pxParentSystem)
    : Simp_Move(pxParentSystem, 0x7bc33afe)    // "Simp_NPC_Move_MobAttack"
{
}

bool Simp_NPC_Move_MobAttack::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    Simp_ClientActor_NPC *pxNPC = (Simp_ClientActor_NPC *)m_pxParentSystem->GetOwner();
    if (pxNPC && (pxNPC->m_uCodeAnimFlags & 0x20) && Simp_Move::ShouldStart(pxStartMsg)) {
        bool bRanged = pxNPC->m_bMobRangedAttackRequested;
        m_uAnimID = pxNPC->GetAnimIDForWeapon(bRanged ? Simp_ClientActor_NPC::MOB_ANIM_TAUNT_RANGED
                                                      : Simp_ClientActor_NPC::MOB_ANIM_TAUNT_MELEE);
        if (bRanged && (pxNPC->m_uRangedWeapon == 0x2e3aa2 || pxNPC->m_uRangedWeapon == 0x5a0c6269)) {    // "berserk_fist"
            m_bSecondaryAnim = false;
            m_fAnimTweenOutDuration = 0.0f;
        } else {
            m_bSecondaryAnim = true;
            m_fAnimTweenOutDuration = 0.2f;
        }
        return true;
    }
    return false;
}

// Tweens the attack animation out and tells the mob the attack is over.
void Simp_NPC_Move_MobAttack::Abort()
{
    Simp_ClientActor_NPC *pxNPC = (Simp_ClientActor_NPC *)m_pxParentSystem->GetOwner();
    if (pxNPC) {
        Asura_Animation *pxAnimation = pxNPC->m_xShapeInstance.m_pxAnimation;
        Asura_AnimationController_Animation *pxController =
            pxAnimation->GetControllerAnimationFromHash(m_uControllerAnimationHash);
        if (pxController) {
            pxController->ReplaceBlendToPreviousController(new Asura_AnimationBlend_TweenOut(0.1f));
            pxController->ChangeState(Asura_AnimationController_Animation::FINISHED);
        }
        unsigned int uCodeAnimFlags = pxNPC->m_uCodeAnimFlags | 1;
        if (pxNPC->m_bIsInMob)
            uCodeAnimFlags = pxNPC->m_uCodeAnimFlags | 0x10;
        pxNPC->m_uCodeAnimFlags = uCodeAnimFlags;
    }
    Simp_Move::Abort();
}

//-----------------------------------------------------------------------------
// Simp_NPC_Move_MobBuild
//-----------------------------------------------------------------------------
Simp_NPC_Move_MobBuild::Simp_NPC_Move_MobBuild(Simp_Movement_System *pxParentSystem)
    : Simp_Move(pxParentSystem, 0xd2800af8)    // "Simp_NPC_Move_MobBuild"
{
}

bool Simp_NPC_Move_MobBuild::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    Simp_ClientActor_NPC *pxNPC = (Simp_ClientActor_NPC *)m_pxParentSystem->GetOwner();
    if (pxNPC && (pxNPC->m_uCodeAnimFlags & 0x40) && Simp_Move::ShouldStart(pxStartMsg)) {
        m_uAnimID = pxNPC->GetAnimIDForWeapon(Simp_ClientActor_NPC::MOB_ANIM_TAUNT_TOOL);
        return true;
    }
    return false;
}

//-----------------------------------------------------------------------------
// Simp_NPC_Move_HoverDamageHeavy
//-----------------------------------------------------------------------------
Simp_NPC_Move_HoverDamageHeavy::Simp_NPC_Move_HoverDamageHeavy(Simp_Movement_System *pxParentSystem)
    : Simp_Move(pxParentSystem, 0xb90eed86)    // "Simp_NPC_Move_HoverDamageHeavy"
{
    m_bUsingActualHashID = true;
    m_bUseVelocity = false;
}

// Reacts from the front or from behind, by the hit direction.
bool Simp_NPC_Move_HoverDamageHeavy::Start(const Simp_Msg_Move_Start *pxStartMsg)
{
    Simp_ClientEntity_Actor *pxActor = m_pxParentSystem->GetOwner();
    if (!pxActor)
        return false;
    pxActor->SendDazedMessage(true, true);
    if (pxStartMsg) {
        Asura_Matrix_3x3 xOriMat = *pxActor->GetCurrentOrientation();
        Asura_Vector_3 xOriVec(xOriMat.e33, xOriMat.e23, -xOriMat.e13);
        float fDot = xOriVec * pxStartMsg->m_xDirection;
        if (fDot > 0.0f)
            m_uAnimID = 0xeea1a298;    // "selmatty_hover_damage_heavy_left"
        else
            m_uAnimID = 0xe5e911ab;    // "selmatty_hover_damage_heavy_right"
    }
    if (Simp_Move::Start(pxStartMsg)) {
        pxActor->m_bIsFlinching = true;
        return true;
    }
    return false;
}

//-----------------------------------------------------------------------------
// Simp_NPC_Move_HoverDamageRecover
//-----------------------------------------------------------------------------
Simp_NPC_Move_HoverDamageRecover::Simp_NPC_Move_HoverDamageRecover(Simp_Movement_System *pxParentSystem)
    : Simp_Move(pxParentSystem, 0xc220f663)    // "Simp_NPC_Move_HoverDamageRecover"
{
    m_bUsingActualHashID = true;
    m_uAnimID = 0xace2f5af;    // "selmatty_fly_damage"
    m_bUseVelocity = false;
}

void Simp_NPC_Move_HoverDamageRecover::Finish()
{
    Simp_ClientEntity_Actor *pxActor = m_pxParentSystem->GetOwner();
    if (pxActor) {
        pxActor->SendDazedMessage(false, true);
        pxActor->m_bIsFlinching = false;
        Simp_Move::Finish();
    }
}

//-----------------------------------------------------------------------------
// Simp_NPC_Move_FlyDamageMedium
//-----------------------------------------------------------------------------
Simp_NPC_Move_FlyDamageMedium::Simp_NPC_Move_FlyDamageMedium(Simp_Movement_System *pxParentSystem)
    : Simp_Move(pxParentSystem, 0xd48248cd)    // "Simp_NPC_Move_FlyDamageMedium"
{
    m_bUsingActualHashID = true;
    m_bUseVelocity = false;
}

bool Simp_NPC_Move_FlyDamageMedium::Start(const Simp_Msg_Move_Start *pxStartMsg)
{
    Simp_ClientEntity_Actor *pxActor = m_pxParentSystem->GetOwner();
    if (!pxActor)
        return false;
    pxActor->SendDazedMessage(true, true);
    if (pxStartMsg)
        m_uAnimID = 0xeeecdc59;    // "selmatty_fly_damage_medium_hit"
    if (Simp_Move::Start(pxStartMsg)) {
        pxActor->m_bIsFlinching = true;
        return true;
    }
    return false;
}

void Simp_NPC_Move_FlyDamageMedium::Finish()
{
    Simp_ClientEntity_Actor *pxActor = m_pxParentSystem->GetOwner();
    if (pxActor) {
        pxActor->SendDazedMessage(false, true);
        pxActor->m_bIsFlinching = false;
        Simp_Move::Finish();
    }
}

//-----------------------------------------------------------------------------
// Simp_NPC_Move_HoverDamageMedium
//-----------------------------------------------------------------------------
Simp_NPC_Move_HoverDamageMedium::Simp_NPC_Move_HoverDamageMedium(Simp_Movement_System *pxParentSystem)
    : Simp_Move(pxParentSystem, 0x71582a96)    // "Simp_NPC_Move_HoverDamageMedium"
{
    m_bUsingActualHashID = true;
    m_bUseVelocity = false;
}

bool Simp_NPC_Move_HoverDamageMedium::Start(const Simp_Msg_Move_Start *pxStartMsg)
{
    Simp_ClientEntity_Actor *pxActor = m_pxParentSystem->GetOwner();
    if (!pxActor)
        return false;
    pxActor->SendDazedMessage(true, true);
    if (pxStartMsg)
        m_uAnimID = 0x35ef65e2;    // "selmatty_hover_damage_medium_hit"
    if (Simp_Move::Start(pxStartMsg)) {
        pxActor->m_bIsFlinching = true;
        return true;
    }
    return false;
}

void Simp_NPC_Move_HoverDamageMedium::Finish()
{
    Simp_ClientEntity_Actor *pxActor = m_pxParentSystem->GetOwner();
    if (pxActor) {
        pxActor->SendDazedMessage(false, true);
        pxActor->m_bIsFlinching = false;
        Simp_Move::Finish();
    }
}

//-----------------------------------------------------------------------------
// Simp_NPC_Move_DashAttackCharge
//-----------------------------------------------------------------------------
Simp_NPC_Move_DashAttackCharge::Simp_NPC_Move_DashAttackCharge(Simp_Movement_System *pxParentSystem)
    : Simp_Move(pxParentSystem, 0x0864c118)    // "Simp_NPC_Move_DashAttackCharge"
{
    m_uAnimID = 147;
    m_bUseVelocity = true;
    m_bLoopAnim = true;
}

bool Simp_NPC_Move_DashAttackCharge::Start(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (pxStartMsg) {
        if (!Simp_Move::Start(pxStartMsg))
            return false;
        m_uTargetGuid = ((const Simp_Msg_Move_Target_Start *)pxStartMsg)->m_uTargetGuid;
        return true;
    }
    return false;
}

// Solves |xTargetPosition + xTargetVelocity * t - xPosition| = fSpeed * t for the earliest t >= 0.
bool Simp_NPC_Move_DashAttackCharge::CalculateInterceptDirection(const Asura_Vector_3 &xPosition,
                                                                 Asura_Vector_3 &xDirection, const float &fSpeed,
                                                                 const Asura_Vector_3 &xTargetPosition,
                                                                 const Asura_Vector_3 &xTargetVelocity) const
{
    if (fSpeed < 1e-6f)
        return false;
    if (xTargetVelocity.ApproximatelyEquals(Asura_Vector_3(0.0f, 0.0f, 0.0f), 1e-6f))
        return false;

    float fInvSpeedSquared = 1.0f / (fSpeed * fSpeed);
    Asura_Vector_3 xOffset = xTargetPosition - xPosition;
    float fA = 1.0f - fInvSpeedSquared * (xTargetVelocity.x * xTargetVelocity.x +
                                          xTargetVelocity.y * xTargetVelocity.y +
                                          xTargetVelocity.z * xTargetVelocity.z);
    float fB = -2.0f * fInvSpeedSquared * (xTargetVelocity.x * xOffset.x + xTargetVelocity.y * xOffset.y +
                                           xTargetVelocity.z * xOffset.z);
    float fC = -fInvSpeedSquared * (xOffset.x * xOffset.x + xOffset.y * xOffset.y + xOffset.z * xOffset.z);
    float fTime;
    if (Asura_Maths::Abs(fA) < 1e-6f) {
        if (Asura_Maths::Abs(fB) < 1e-6f)
            return false;
        fTime = -fC / fB;
        if (fTime < 0.0f)
            return false;
    } else {
        float fDiscriminant = fB * fB - 4.0f * fA * fC;
        if (fDiscriminant < 0.0f)
            return false;
        float fRoot = Asura_Maths::Sqrt(fDiscriminant);
        float fTime0 = (1.0f / (2.0f * fA)) * (-fB + fRoot);
        float fTime1 = (1.0f / (2.0f * fA)) * (-fB - fRoot);
        if (fTime0 < 0.0f && fTime1 < 0.0f)
            return false;
        if (fTime0 < 0.0f)
            fTime = fTime1;
        else if (fTime1 < 0.0f)
            fTime = fTime0;
        else
            fTime = fTime0 < fTime1 ? fTime0 : fTime1;
    }
    float fScale = 1.0f / (fSpeed * fTime);
    xDirection.x = fScale * (xTargetPosition.x + xTargetVelocity.x * fTime - xPosition.x);
    xDirection.y = fScale * (xTargetPosition.y + xTargetVelocity.y * fTime - xPosition.y);
    xDirection.z = fScale * (xTargetPosition.z + xTargetVelocity.z * fTime - xPosition.z);
    return true;
}

// Turns to intercept the target, or straight at it if it can't be intercepted.
Simp_Move *Simp_NPC_Move_DashAttackCharge::Update()
{
    Simp_ClientEntity_Actor *pxActor = m_pxParentSystem->GetOwner();
    Simp_ClientEntity_Actor *pxTarget = FindMoveEntity<Simp_ClientEntity_Actor>(m_uTargetGuid);
    if (pxActor && pxTarget) {
        Asura_Vector_3 xActorPos = *pxActor->GetCurrentPosition();
        Asura_Vector_3 xInterceptDir;
        float fSpeed = 9.491f;
        pxActor->GetAverageAnimSpeed(150, fSpeed, false);
        Asura_Vector_3 xTargetPos = *pxTarget->GetCurrentPosition();
        Asura_Vector_3 xTargetVelocity;
        pxTarget->GetCurrentVelocity(xTargetVelocity);
        xActorPos.y = 0.0f;
        xTargetPos.y = 0.0f;
        xTargetVelocity.y = 0.0f;
        Asura_Vector_3 xOffsetDir;
        if (CalculateInterceptDirection(xActorPos, xInterceptDir, fSpeed, xTargetPos, xTargetVelocity)) {
            xOffsetDir = xInterceptDir;
        } else {
            Asura_Vector_3 xOffset = *pxTarget->GetCurrentPosition() - *pxActor->GetCurrentPosition();
            xOffsetDir.x = xOffset.x;
            xOffsetDir.z = xOffset.z;
            xOffsetDir.y = 0.0f;
            xOffsetDir.Normalise();
        }
        Asura_Matrix_3x3 xTargetOri;
        Asura_Maths::OrientationFromDirection(xTargetOri, xOffsetDir);
        SetTargetPosAndOri(*pxActor->GetCurrentPosition(), xTargetOri);
    }
    return Simp_Move::Update();
}

//-----------------------------------------------------------------------------
// Simp_NPC_Move_DashAttackRun / Hit / Miss
//-----------------------------------------------------------------------------
Simp_NPC_Move_DashAttackRun::Simp_NPC_Move_DashAttackRun(Simp_Movement_System *pxParentSystem)
    : Simp_Move(pxParentSystem, 0xcccb56a7)    // "Simp_NPC_Move_DashAttackRun"
{
    m_uAnimID = 150;
    m_bUseVelocity = true;
    m_bLoopAnim = true;
}

Simp_NPC_Move_DashAttackHit::Simp_NPC_Move_DashAttackHit(Simp_Movement_System *pxParentSystem)
    : Simp_Move(pxParentSystem, 0xcccb2faf)    // "Simp_NPC_Move_DashAttackHit"
{
    m_bLoopAnim = false;
    m_uAnimID = 148;
    m_bUseVelocity = true;
}

Simp_NPC_Move_DashAttackMiss::Simp_NPC_Move_DashAttackMiss(Simp_Movement_System *pxParentSystem)
    : Simp_Move(pxParentSystem, 0xcc9d0c60)    // "Simp_NPC_Move_DashAttackMiss"
{
    m_bLoopAnim = false;
    m_uAnimID = 149;
    m_bUseVelocity = true;
}
