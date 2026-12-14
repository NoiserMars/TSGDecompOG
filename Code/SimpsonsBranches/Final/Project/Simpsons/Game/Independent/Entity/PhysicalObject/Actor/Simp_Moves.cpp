// TSG actor moves. The shared move base (next moves, target positions), then the melee, flinch, knockdown,
// death-volume, attractor, flung, use and revive moves.
extern "C" void free(void *);
#include "Asura_Platform_MemoryManagement.h"   // the global allocators
#include "Simp_Moves.h"
#include "MSL_stdarg.h"
#include "Asura_Timers.h"
#include "Asura_Animation.h"
#include "Asura_Chunk_Hierarchy.h"
#include "Simp_Game_Core.h"
#include "Simp_GameCamera.h"
#include "Asura_Sound_Event_System.h"   // the flinch sounds
#include "Simp_Rumble_System.h"         // Simp_Move_LightFlinch::Start
#include "Simp_ClientEntity_Interactive.h"   // Simp_Move_Use's usable
#include "Asura_Physics_System.h"       // Simp_Move_Flung::Start
#include "Asura_Maths.h"               // ClampToRange
#include "Asura_Quat_FromMatrix.h"
#include "Asura_Quat_Rotation.h"
#include "Asura_Quat_Slerp.h"
#include "Asura_Animation_Posable.h"
#include "Asura_Maths_Scalar.h"
#include "Simp_ClientActor_NPC.h"
#include "Asura_Random.h"
#include "Asura_AnimTable.h"
#include "Simp_ServerEntity_Player.h"
#include "Simp_Damage_System.h"
#include "Simp_Settings.h"
#include "Simp_ServerActor_NPC.h"
#include "Asura_Teleport_Messages.h"
#include "Asura_Quat_Rotation.h"
#include "Asura_MemoryManagement_System.h"
#include "Asura_Guid.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// The shape instance's animation.
inline Asura_Animation *Asura_Shape_Instance::GetAnimation() { return m_pxAnimation; }

// Rotates towards xInput2 from this one by fDist.
inline void Asura_Quat::Slerp(const Asura_Quat &xInput2, float fDist)
{
    Asura_Quat xTempQuat = *this;
    Slerp(xTempQuat, xInput2, fDist);
}

// Rotation part of a matrix.
inline Asura_Quat::Asura_Quat(const Asura_Matrix_3x3 &xMatrix)
{
    FromMatrix(xMatrix);
}
// Camera pitch biases: -22 and -88 degrees.
static float dbg_fSimp_DVCameraPitchBias = Asura_Maths::DegToRad(-22.0f);
static float dbg_fSimp_DVFallCameraPitchBias = Asura_Maths::DegToRad(-88.0f);
// Puts back the owner's gravity and ignored polygons if the move hasn't finished yet.
inline void Simp_Move::FinishMoveState()
{
    if (!m_bFinished) {
        Simp_ClientEntity_Actor *owner = m_pxParentSystem->GetOwner();
        if (owner) {
            Asura_Physics_Object *physics = owner->m_pxDynamicObject;
            if (m_bIgnoreGravity) physics->SetFeelsGravity(true);
            if (m_bChangedPolysToIgnore) {
                physics->SetFlagsOfPolysToIgnore(m_usInitialPolysToIgnore);
                m_bChangedPolysToIgnore = false;
            }
        }
    }
}
// Sets a player's control speed and control orientation together.
static inline void SetPlayerControl(Simp_ClientEntity_Player *pxPlayer, float fSpeed, float fOrientY)
{
    pxPlayer->m_fControlSpeed = fSpeed;
    pxPlayer->m_fControlOrientY = fOrientY;
}
static inline void SendMoveStart(Asura_Message *message, Simp_Move *move)
{
    message->To = move->m_pxParentSystem->GetOwnerGuid();
    message->From = move->m_pxParentSystem->GetOwnerGuid();
    message->m_bGuaranteed = true;
    Asura_Network::Send(message, true, true);
}
// Finds a compiled attractor by ID in the attractor system's hashed list.
static inline Asura_Attractor_Compiled *FindMoveAttractor(unsigned id)
{
    Asura_Attractor_System *system = Asura_Attractor_System::s_pxInstance;
    if (id == 999) return 0;
    const Asura_Hashed_List<Asura_Attractor_Compiled> &list =
        system->m_xHandler.m_xAttractorList;
    Asura_Attractor_Compiled *attractor;
    Asura_Hashed_Node<Asura_Attractor_Compiled> *node = list.m_ppxHeadOfList[id & (list.m_uHashSize - 1)];
    for (; node; node = node->m_pxNext) {
        attractor = node->m_pxObject;
        if (id == attractor->m_uID && !node->m_bDeleted) return attractor;
    }
    return 0;
}
inline void Simp_Move_Melee::EndMoveMelee()
{
    if (m_bEndMeleeMessageNeeded) {
        Asura_Message *message = Asura_Network::CreateMessage(32865, 0, 0, 0);
        if (message) {
            m_bEndMeleeMessageNeeded = false;
            unsigned guid = m_pxParentSystem->GetOwnerGuid();
            message->To = guid;
            message->From = guid;
            message->m_bGuaranteed = true;
            Asura_Network::Send(message, true, true);
        }
    }
}

// Owner's physics object, or its server actor's if the client has none.
static inline Asura_Physics_Object *GetMoveOwnerPhysics(Simp_ClientEntity_Actor *owner)
{
    Asura_Physics_Object *physics = owner->GetPhysicsObject();
    if (!physics) physics = Simp_ServerEntity_Actor::FindEntity(owner->Guid)->GetPhysicsObject();
    return physics;
}

// Same rotation to within fEpsilon of the dot product. q and -q count as equal.
inline bool Asura_Quat::ApproximatelyEquals(const Asura_Quat &q, float epsilon) const
{
    return Asura_Maths::Abs(q.w * w + q.x * x + q.y * y + q.z * z) >= 1.0f - epsilon;
}

// The engine's shared maths constants, declared here for this file.
namespace Asura_Maths {
    extern Asura_Vector_3 ZeroVector3;
    void OrientationFromDirection(Asura_Matrix_3x3 &, const Asura_Vector_3 &);
}

// True if the two positions are (almost) the same.
static inline bool IsMoveAtPosition(const Asura_Vector_3 &position, const Asura_Vector_3 &target)
{
    return PSVECSquareDistance((const Vec *)&position, (const Vec *)&target) < 1e-06f;
}

// A move starts at the origin with no rotation, a 0.2s tween in and the default timers, and registers with its
// movement system.
Simp_Move::Simp_Move(Simp_Movement_System *pxParent, const unsigned int uHash)
    : m_pxParentSystem(pxParent), m_xInitialPosition(Asura_Maths::ZeroVector3),
      m_xInitialOrient(Asura_Maths::IdentityMatrix3x3), m_uHash(uHash), m_xTargetPosition(Asura_Maths::ZeroVector3),
      m_xTargetOrient(Asura_Maths::IdentityMatrix3x3)
{
    m_ppxNextMoves = 0;
    m_uNextMoveCount = 0;
    m_pxPrevMove = 0;
    m_uAnimID = 0xFFFFFFFF;
    m_uAnimFlags = 0;
    m_uAnimPriority = 16;
    m_fAnimTweenInDuration = 0.2f;
    m_fAnimTweenOutDuration = 0.0f;
    m_fAnimStartTime = 0.0f;
    m_fAnimEndTime = 1.0f;
    m_fAnimWeight = 1.0f;
    m_fAnimDuration = -1.0f;
    m_uControllerGroupHash = 0;
    m_uControllerAnimationHash = 0;
    m_fMovementSpeed = 4.0f;
    m_fMovementTimer = 2.0f;
    m_fAbortTimer = 10.0f;
    m_uAllMoveFlags = 0;
    m_usInitialPolysToIgnore = 0;
    m_pxParentSystem->AddMove(this);
    m_bUseVelocity = true;
    m_bResetPosing = true;
    m_bWaitForAnim = true;
    m_bPreventTarget = true;
    m_bPreventWeapon = true;
    m_bPreventFire = true;
    Simp_ClientEntity_Actor *owner = pxParent->GetOwner();
    m_uControllerGroupHash = owner ? owner->GetMovementAnimationGroup() : 0;
}

Simp_Move::~Simp_Move()
{
    delete[] m_ppxNextMoves;
    m_ppxNextMoves = 0;
    m_uNextMoveCount = 0;
}
bool Simp_Move::ShouldStart(const Simp_Msg_Move_Start *) { return true; }
bool Simp_Move::RemoveMovementOffsetFlagAnimation_Traverse(unsigned,
    Asura_AnimationController_Animation **slot, void *)
{
    Asura_AnimationController_Animation *animation = !slot ? 0 : *slot;
    if (animation) animation->m_uFlags &= ~0x01000000u;
    return true;
}

// Start records where the owner is, sets the target to the owner's position unless one was given, clears the
// movement-offset flag on every playing animation, and starts the move's animation.
bool Simp_Move::Start(const Simp_Msg_Move_Start *)
{
    Simp_ClientEntity_Actor *owner = m_pxParentSystem->GetOwner();
    if (!owner)
        return false;
    if (m_bResetPosing) {
        Asura_Animation *pxAnimation = owner->m_xShapeInstance.m_pxAnimation;
        if (pxAnimation && pxAnimation->m_bPosable)
            static_cast<Asura_Animation_Posable *>(pxAnimation)->ResetAllOrientations();
    }
    m_xInitialPosition = *owner->GetCurrentPosition();
    m_xInitialOrient.FromMatrix(*owner->GetCurrentOrientation());
    if (!m_bTargetPosAndOriSet)
        SetTargetPosAndOri(*owner->GetCurrentPosition(), *owner->GetCurrentOrientation());
    m_pxPrevMove = m_pxParentSystem->m_pxCurrentMove;
    m_bFinished = false;
    m_fLifetimeTimer = 0.0f;
    m_fMovementTimer = 1.0f;
    m_fAbortTimer = 5.0f;
    owner->m_xShapeInstance.GetAnimation()->TraverseControllerAnimations(RemoveMovementOffsetFlagAnimation_Traverse, 0);
    StartAnim();
    Asura_Physics_Object *physics = owner->m_pxDynamicObject;
    if (m_bIgnoreGravity)
        physics->SetFeelsGravity(false);
    return true;
}
void Simp_Move::StartAnim()
{
    if (m_bUsingActualHashID) {
        if (!m_uAnimID) return;
    } else if (m_uAnimID == (unsigned)-1) return;
    Simp_ClientEntity_Actor *owner = m_pxParentSystem->GetOwner();
    if (owner) {
        unsigned uModifiedFlags = m_uAnimFlags | 0xdu;
        if (m_bLoopAnim) uModifiedFlags |= 0x10000u;
        if (m_bMirrorAnim) uModifiedFlags |= 0x40000u;
        if (m_bUpdateControlDataFromVelocity) uModifiedFlags |= 0x20000u;
        if (m_bUseVelocity) uModifiedFlags |= 0x400000u;
        else uModifiedFlags |= 0x1000000u;
        Asura_AnimationController_Animation *pxAnim = owner->PlayAnim(m_uAnimID,
            uModifiedFlags, m_fAnimTweenInDuration, m_bUsingActualHashID, m_uAnimPriority,
            !m_bLoopAnim, !m_bSecondaryAnim, m_fAnimTweenOutDuration,
            m_bAnimatedTween, m_fAnimStartTime, m_fAnimEndTime, m_fAnimDuration,
            m_bAllowMultipleInstances);
        if (pxAnim) m_uControllerAnimationHash = pxAnim->m_uControllerHash;
        else m_uControllerAnimationHash = 0;
        owner->ClearFidgetHash();
    }
}
void Simp_Move::ChangeAnim(unsigned uAnimID)
{
    Simp_ClientEntity_Actor *owner = m_pxParentSystem->GetOwner();
    if (owner) {
        unsigned flags = 9;
        if (m_bLoopAnim) flags |= 0x10000u;
        if (m_bMirrorAnim) flags |= 0x40000u;
        if (m_bUpdateControlDataFromVelocity) flags |= 0x20000u;
        unsigned hash = 0;
        Asura_AnimationController_Animation *pxAnim = owner->PlayAnim(uAnimID, flags,
            0.2f, false, 16, false, true, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
        m_uAnimID = uAnimID;
        if (pxAnim) hash = pxAnim->m_uControllerHash;
        m_uControllerAnimationHash = hash;
    }
}
void Simp_Move::SendStartMsg()
{
    Asura_Message *pxMessage = Asura_Network::CreateMessage(32832, sizeof(Simp_Msg_Move_Start), 0, 0);
    if (pxMessage) {
        Simp_Msg_Move_Start *data = static_cast<Simp_Msg_Move_Start *>(pxMessage->m_pData);
        if (data) {
            data->m_uID = m_uHash;
            data->m_bFromPlayerSystem = true;
            data->m_bForceAbort = false;
            SendMoveStart(pxMessage, this);
        }
    }
}
void Simp_Move::Abort()
{
    Simp_ClientEntity_Actor *owner = m_pxParentSystem->GetOwner();
    if (owner) {
        if (!m_bFinished) {
            // NOTE: a redundant test, but the original keeps it.
            if (owner) {
                Asura_Physics_Object *physics = owner->m_pxDynamicObject;
                if (m_bIgnoreGravity) physics->SetFeelsGravity(true);
                if (m_bChangedPolysToIgnore) {
                    physics->SetFlagsOfPolysToIgnore(m_usInitialPolysToIgnore);
                    m_bChangedPolysToIgnore = false;
                }
            }
        }
        if (FindMoveEntity<Asura_Entity_Player>(m_pxParentSystem->GetOwnerGuid())) {
            Asura_Message *pxMessage = Asura_Network::CreateMessage(32833, sizeof(Simp_Msg_Move), 0, 0);
            if (pxMessage) {
                Simp_Msg_Move *data = static_cast<Simp_Msg_Move *>(pxMessage->m_pData);
                if (data) data->m_bFromPlayerSystem = true;
                pxMessage->To = owner->Guid;
                pxMessage->From = owner->Guid;
                pxMessage->m_bGuaranteed = true;
                Asura_Network::Send(pxMessage, true, true);
            }
        }
        m_bTargetPosAndOriSet = false;
        m_bReachedTargetPos = false;
        m_bReachedTargetOri = false;
    }
}
void Simp_Move::Finish()
{
    FinishMoveState();
    m_bFinished = true;
    m_bTargetPosAndOriSet = false;
    m_bReachedTargetPos = false;
    m_bReachedTargetOri = false;
    if (m_bAllowReentry) {
        Simp_ClientEntity_Player *player = FindMoveEntity<Simp_ClientEntity_Player>(m_pxParentSystem->GetOwnerGuid());
        if (player) SetPlayerControl(player, 0.0f, player->m_fOrientY);
    }
}
void Simp_Move::SetNextMoves(unsigned int uNumMoves, ...)
{
    if (uNumMoves) {
        m_ppxNextMoves = (Simp_Move **)malloc(uNumMoves * sizeof(Simp_Move *));
        if (m_ppxNextMoves) {
            va_list args;
            va_start(args, uNumMoves);
            for (unsigned int u = 0; u < uNumMoves; ++u)
                m_ppxNextMoves[u] = va_arg(args, Simp_Move *);
            va_end(args);
            m_uNextMoveCount = uNumMoves;
        }
    }
}
Simp_Move *Simp_Move::GetNextMove()
{
    for (unsigned i = 0; i < m_uNextMoveCount; ++i) {
        Simp_Move *move = m_ppxNextMoves[i];
        if (move && move->ShouldStart(0)) return move;
    }
    return 0;
}
// Keeps the move's animation playing. Once the move has finished, hands over to the first next move that may start.
// A move that stops getting closer to its target (or runs out of time) is aborted.
Simp_Move *Simp_Move::Update()
{
    Simp_ClientEntity_Actor *owner = m_pxParentSystem->GetOwner();
    if (!owner) return 0;
    float fTimeStep = Asura_Timers::GetGameTimeSlice();
    m_fLifetimeTimer += fTimeStep;
    if (owner->GetFidgetHashID()) {
        Asura_Animation *pxAnimation = owner->m_xShapeInstance.GetAnimation();
        if (pxAnimation) {
            Asura_AnimationController_Animation *pxControllerAnimation =
                pxAnimation->GetControllerAnimationFromHash(owner->GetFidgetHashID());
            if (!pxControllerAnimation || pxControllerAnimation->IsFinished())
                StartAnim();
        }
    }
    if (m_bAlwaysCheckNextMoves || HasFinished()) {
        bool bJustFinished = HasFinished() && !m_bFinished;
        if (bJustFinished)
            Finish();
        Simp_Move *pxNextMove = GetNextMove();
        if (pxNextMove) {
            if ((m_bHoldAnimAtEnd && HasFinished()) || m_bLoopAnim)
                Abort();
            else if (m_bAlwaysCheckNextMoves && !m_bFinished)
                Finish();
            if (pxNextMove->Start(0))
                return pxNextMove;
            pxNextMove->Abort();
            return 0;
        }
        if (m_bHoldAnimAtEnd || (m_bLoopAnim && !HasFinished()) || (m_bAlwaysCheckNextMoves && !HasFinished()))
            return this;
        return 0;
    }
    if (!m_bReachedTargetPos)
        m_bReachedTargetPos = IsAtTargetPosition(false);
    if (!m_bReachedTargetOri)
        m_bReachedTargetOri = IsAtTargetOrientation(true);
    if (!m_bReachedTargetPos) {
        Asura_Vector_3 xVel;
        owner->GetCurrentVelocity(xVel);
        m_fAbortTimer -= fTimeStep;
        if (xVel.ApproximatelyEquals(Asura_Maths::ZeroVector3, 0.01f))
            m_fMovementTimer -= fTimeStep;
        else
            m_fMovementTimer = 1.0f;
        if (m_fMovementTimer < 0.0f || m_fAbortTimer < 0.0f) {
            Abort();
            return 0;
        }
    }
    return this;
}

// True if the owner has reached the move's target position. The bool parameter is unused.
#pragma auto_inline off
// Done once the owner is at the target, faces it, plays no fidget and (if the move waits for it) its animation has
// finished.
bool Simp_Move::HasFinished() const
{
    Simp_ClientEntity_Actor *owner = m_pxParentSystem->GetOwner();
    if (!owner) return true;
    if (IsAtTargetPosition(false) && IsAtTargetOrientation(true)) {
        Asura_Animation *pxAnimation = owner->m_xShapeInstance.GetAnimation();
        if (!owner->GetFidgetHashID()) {
            if (pxAnimation && m_bWaitForAnim && m_uControllerAnimationHash) {
                Asura_AnimationController_Animation *pxControllerAnimation =
                    pxAnimation->GetControllerAnimationFromHash(m_uControllerAnimationHash);
                return !pxControllerAnimation ? true : pxControllerAnimation->IsFinished();
            }
            return true;
        }
    }
    return false;
}
#pragma auto_inline reset
bool Simp_Move::IsAtTargetPosition(bool) const
{
    Simp_ClientEntity_Actor *owner = m_pxParentSystem->GetOwner();
    if (!owner || m_bReachedTargetPos || m_bFinished) return true;
    const Asura_Vector_3 *position = owner->GetCurrentPosition();
    const Asura_Vector_3 *target = &m_xTargetPosition;
    float fTolerance = 0.01f;
    fTolerance *= fTolerance;
    if (Asura_Timers::s_fSmoothedFrameRate < 20.0f)
        fTolerance /= 0.05f * Asura_Timers::s_fSmoothedFrameRate;
    return PSVECSquareDistance((const Vec *)position, (const Vec *)target) < fTolerance;
}

// With bRoughApproximation the orientations only need to be within about 2.5 degrees.
bool Simp_Move::IsAtTargetOrientation(bool bRoughApproximation) const
{
    Simp_ClientEntity_Actor *owner = m_pxParentSystem->GetOwner();
    if (!owner || m_bReachedTargetOri || m_bFinished) return true;
    Asura_Quat xCurrentQuat;
    xCurrentQuat.FromMatrix(*owner->GetCurrentOrientation());
    return bRoughApproximation ? xCurrentQuat.ApproximatelyEquals(m_xTargetOrient, 0.001f) : xCurrentQuat == m_xTargetOrient;
}
// At the target, velocity is the animation's, turned by the owner's or the target orientation. Otherwise it heads for
// the target at the movement speed, slowing over the last unit.
void Simp_Move::GetVelocity(Asura_Vector_3 &xVelocity) const
{
    Simp_ClientEntity_Actor *owner = m_pxParentSystem->GetOwner();
    if (!owner) return;
    xVelocity.x = xVelocity.y = xVelocity.z = 0.0f;
    if (!m_bUseVelocity) return;
    if (IsAtTargetPosition(false)) {
        Asura_Animation *pxAnimation = owner->m_xShapeInstance.GetAnimation();
        if (pxAnimation) {
            Asura_AnimationController_Animation *pxControllerAnimation =
                pxAnimation->GetControllerAnimationFromHash(m_uControllerAnimationHash);
            if (pxControllerAnimation && (!m_bHoldAnimAtEnd || !pxControllerAnimation->IsFinished())) {
                if (pxAnimation->GetVelocity(xVelocity)) {
                    if (m_bUseOwnerOri)
                        xVelocity = xVelocity * *owner->GetCurrentOrientation();
                    else
                        m_xTargetOrient.RotateVector(xVelocity, xVelocity);
                }
            }
        }
    } else {
        xVelocity = m_xTargetPosition - *owner->GetCurrentPosition();
        float fSpeed = m_fMovementSpeed;
        float fDistance = xVelocity.Normalise();
        if (fDistance < 1.0f)
            fSpeed *= (0.01f + fDistance) * (0.01f + fDistance);
        xVelocity *= fSpeed;
    }
}
#pragma dont_inline on
// Once the owner faces the target, orientation is the target's (plus the animation's turn). Otherwise it turns from
// the initial orientation using the animation, the velocity or the distance covered.
void Simp_Move::GetOrient(Asura_Matrix_3x3 &xOrient) const
{
    Simp_ClientEntity_Actor *pxOwner = m_pxParentSystem->GetOwner();
    if (!pxOwner) {
        m_xInitialOrient.ToMatrix(xOrient);
        return;
    }
    Asura_Quat xCurrent;
    xCurrent.FromMatrix(*pxOwner->GetCurrentOrientation());
    if (IsAtTargetOrientation(true)) {
        if (m_bUseAnimDuration) {
            m_xTargetOrient.ToMatrix(xOrient);
            return;
        }
        Asura_Animation *pxOwnerAnim = pxOwner->GetShapeInstance()->GetAnimation();
        Asura_Quat xOffset;
        if (!m_bUseVelocity && pxOwnerAnim && pxOwnerAnim->GetMovementOffset(0, &xOffset)) {
            xOffset = xOffset * m_xTargetOrient;
            xOffset.ToMatrix(xOrient);
            return;
        }
        m_xTargetOrient.ToMatrix(xOrient);
        return;
    }
    if (m_bUseAnimDuration) {
        Asura_AnimationController_Animation *pxAnimCtrl =
            pxOwner->GetShapeInstance()->GetAnimation()->GetControllerAnimationFromHash(m_uControllerAnimationHash);
        if (pxAnimCtrl) {
            Asura_Quat xOrientation;
            xOrientation = m_xInitialOrient;
            float fFraction =
                Asura_Maths::ClampToRange<float>(m_fMovementSpeed * pxAnimCtrl->GetParametricTimer(), 0.0f, 1.0f);
            xOrientation.Slerp(m_xTargetOrient, fFraction);
            xOrientation.ToMatrix(xOrient);
        }
        return;
    }
    if (m_bUseVelocity) {
        xCurrent.Slerp(xCurrent, m_xTargetOrient, 6.0f * Asura_Timers::GetGameTimeSlice());
        xCurrent.ToMatrix(xOrient);
        return;
    }
    Asura_Vector_3 xInitialToTarget = m_xTargetPosition - m_xInitialPosition;
    float fDistance = xInitialToTarget.Normalise();
    if (fDistance > 0.0f) {
        float fFraction = Asura_Maths::Min(m_fLifetimeTimer * m_fMovementSpeed / fDistance, 1.0f);
        Asura_Quat xOrientation(m_xInitialOrient);
        xOrientation.Slerp(xCurrent, m_xTargetOrient, fFraction);
        xOrientation.ToMatrix(xOrient);
    } else {
        m_xTargetOrient.ToMatrix(xOrient);
    }
}
#pragma dont_inline reset
// Moves along the animation (by its time, or its movement offset at the target), or straight to the target at the
// movement speed.
void Simp_Move::GetPosition(Asura_Vector_3 &xPosition) const
{
    Simp_ClientEntity_Actor *owner = m_pxParentSystem->GetOwner();
    xPosition = m_xInitialPosition;
    if (!owner) return;
    Asura_Animation *pxAnimation = owner->m_xShapeInstance.m_pxAnimation;
    Asura_AnimationController_Animation *pxControllerAnimation;
    Asura_Vector_3 xOffset;
    if (m_bUseAnimDuration &&
        (pxControllerAnimation = pxAnimation->GetControllerAnimationFromHash(m_uControllerAnimationHash)) != 0) {
        float fInitialToTargetDist = Asura_Maths::ClampToRange(m_fMovementSpeed * pxControllerAnimation->GetParametricTimer(),
                                                    0.0f, 1.0f);
        xPosition = m_xInitialPosition + (m_xTargetPosition - m_xInitialPosition) * fInitialToTargetDist;
    } else if (pxAnimation && IsAtTargetPosition(false) && m_uControllerAnimationHash &&
               pxAnimation->GetMovementOffset(&xOffset, 0)) {
        m_xTargetOrient.RotateVector(xOffset, xOffset);
        xPosition = m_xTargetPosition + xOffset;
    } else if (!m_bUseVelocity) {
        Asura_Vector_3 xInitialToTarget = m_xTargetPosition - m_xInitialPosition;
        float fDistance = xInitialToTarget.Normalise();
        xPosition = m_xInitialPosition + xInitialToTarget * Asura_Maths::Min(m_fLifetimeTimer * m_fMovementSpeed, fDistance);
    }
}
void Simp_Move::SetTargetPosAndOri(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xOrient)
{
    m_xTargetPosition = xPosition;
    m_xTargetOrient.FromMatrix(xOrient);
    m_bTargetPosAndOriSet = true;
    m_bReachedTargetPos = false;
    m_bReachedTargetOri = false;
    m_bReachedTargetPos = IsAtTargetPosition(false);
    m_bReachedTargetOri = IsAtTargetOrientation(false);
}
void Simp_Move::SetOwnerPolysToIgnore(unsigned short usFlags)
{
    Simp_ClientEntity_Actor *owner = m_pxParentSystem->GetOwner();
    if (owner) {
        Asura_Physics_Object *physics = owner->m_pxDynamicObject;
        if (physics) {
            if (!m_bChangedPolysToIgnore)
                m_usInitialPolysToIgnore = physics->GetFlagsOfPolysToIgnore();
            physics->SetFlagsOfPolysToIgnore(usFlags);
            m_bChangedPolysToIgnore = true;
        }
    }
}
bool Simp_Move::IsConsideredOnFloorForJump(const Asura_Physics_Object *physics)
{
    bool onFloor = false;
    if (physics->IsInContactWithFloor() || physics->IsSupported()) onFloor = true;
    return onFloor;
}

Simp_Move_LightFlinch::Simp_Move_LightFlinch(Simp_Movement_System *parent)
    : Simp_Move(parent, -960972738), m_pxSoundEvent(0)
{
    m_fAnimTweenOutDuration = 0.2f;
    m_bSecondaryAnim = true;
    m_bPreventTarget = false;
    m_bUseOwnerOri = true;
    m_bPreventWeapon = false;
    m_bAllowMultipleInstances = true;
}

// Hit from the front (direction within 60 degrees of the facing) plays animation 37, else 36.
bool Simp_Move_LightFlinch::Start(const Simp_Msg_Move_Start *pxStartMsg)
{
    Simp_ClientEntity_Actor *pxActor = m_pxParentSystem->GetOwner();
    if (!pxActor) return false;
    if (m_pxSoundEvent) Asura_Sound_Event_System::PlayEvent(m_pxSoundEvent, 0, pxActor->GetCurrentPosition(), 1.0f);
    if (pxStartMsg) {
        Asura_Matrix_3x3 xOriMat = *pxActor->GetCurrentOrientation();
        Asura_Vector_3 xOriVec(xOriMat.Element[0][2], xOriMat.Element[1][2], xOriMat.Element[2][2]);
        if (PSVECDotProduct((const Vec *)&xOriVec, (const Vec *)&pxStartMsg->m_xDirection) > 0.5f) m_uAnimID = 37;
        else m_uAnimID = 36;
    }
    Simp_Rumble_System::PlayRumble(SIMP_RUMBLE_EFFECT_HUD_LIGHT, pxActor->Guid);
    if (Simp_Move::Start(pxStartMsg)) {
        pxActor->m_bIsFlinching = true;
        return true;
    }
    return false;
}
void Simp_Move_LightFlinch::Abort()
{
    Simp_ClientEntity_Actor *owner = m_pxParentSystem->GetOwner();
    if (owner) {
        owner->m_uFlags &= ~0x40000000u;
        Simp_Move::Abort();
    }
}
void Simp_Move_LightFlinch::Finish()
{
    Simp_ClientEntity_Actor *owner = m_pxParentSystem->GetOwner();
    if (owner) {
        owner->m_uFlags &= ~0x40000000u;
        Simp_Move::Finish();
    }
}
bool Simp_Move_LightFlinch::ShouldStart(const Simp_Msg_Move_Start *)
{
    Simp_ClientEntity_Actor *owner = m_pxParentSystem->GetOwner();
    if (!owner) return false;
    if ((owner->m_uFlags >> 30) & 1) {
        if (m_pxParentSystem->m_pxCurrentMove->m_uHash != (unsigned)-960972738) return false;
        if (m_fLifetimeTimer < 0.5f) return false;
    }
    return true;
}
Simp_Move_MediumFlinch::Simp_Move_MediumFlinch(Simp_Movement_System *parent)
    : Simp_Move(parent, 1274881837), m_pxSoundEvent(0)
{
    m_bPreventTarget = false;
    m_bPreventWeapon = false;
    m_bAllowReentry = true;
    m_bAllowMultipleInstances = true;
}
// Medium hit from behind plays the forward flinch (38) and turns the actor towards the hit. From the front, the
// backward one (39) turns it away.
bool Simp_Move_MediumFlinch::Start(const Simp_Msg_Move_Start *pxStartMsg)
{
    Simp_ClientEntity_Actor *pxActor = m_pxParentSystem->GetOwner();
    if (!pxActor) return false;
    if (m_pxSoundEvent) Asura_Sound_Event_System::PlayEvent(m_pxSoundEvent, 0, pxActor->GetCurrentPosition(), 1.0f);
    if (pxStartMsg) {
        Asura_Matrix_3x3 xOriMat = *pxActor->GetCurrentOrientation();
        Asura_Vector_3 xOriVec(xOriMat.Element[0][2], xOriMat.Element[1][2], xOriMat.Element[2][2]);
        Asura_Vector_3 xDirectionToFace = pxStartMsg->m_xDirection;
        xDirectionToFace.y = 0.0f;
        if (PSVECDotProduct((const Vec *)&xOriVec, (const Vec *)&xDirectionToFace) >= 0.0f) {
            m_uAnimID = 39;
        } else {
            m_uAnimID = 38;
            xDirectionToFace = -xDirectionToFace;
        }
        float fLength = xDirectionToFace.Normalise();
        Asura_Matrix_3x3 xOri;
        if (fLength < 0.9f)
            xOri = *pxActor->GetCurrentOrientation();
        else
            Asura_Maths::OrientationFromDirection(xOri, xDirectionToFace);
        SetTargetPosAndOri(*pxActor->GetCurrentPosition(), xOri);
    }
    Simp_Rumble_System::PlayRumble(SIMP_RUMBLE_EFFECT_HUD_MEDIUM, pxActor->Guid);
    if (Simp_Move::Start(pxStartMsg)) {
        pxActor->m_bIsFlinching = true;
        return true;
    }
    return false;
}
void Simp_Move_MediumFlinch::Abort()
{
    Simp_ClientEntity_Actor *owner = m_pxParentSystem->GetOwner();
    if (owner) {
        owner->m_uFlags &= ~0x40000000u;
        Simp_Move::Abort();
    }
}
void Simp_Move_MediumFlinch::Finish()
{
    Simp_ClientEntity_Actor *pxActor = m_pxParentSystem->GetOwner();
    if (pxActor) {
        pxActor->m_uFlags &= ~0x40000000u;
    m_xTargetPosition = *pxActor->GetCurrentPosition();
        Simp_Move::Finish();
    }
}
bool Simp_Move_MediumFlinch::ShouldStart(const Simp_Msg_Move_Start *)
{
    Simp_ClientEntity_Actor *owner = m_pxParentSystem->GetOwner();
    if (!owner) return false;
    if ((owner->m_uFlags >> 30) & 1) {
        unsigned hash = m_pxParentSystem->m_pxCurrentMove->m_uHash;
        if (hash != 1274881837) {
            if (hash != (unsigned)-960972738) return false;
        } else if (m_fLifetimeTimer < 0.5f) return false;
    }
    return true;
}
Simp_Move_DeathVolume::Simp_Move_DeathVolume(Simp_Movement_System *parent)
    : Simp_Move(parent, 1410293798)
{
    m_uAnimID = 51;
    m_bLoopAnim = false;
    m_bHasDropped = false;
}
bool Simp_Move_DeathVolume::ShouldStart(const Simp_Msg_Move_Start *) { return true; }
bool Simp_Move_DeathVolume::Start(const Simp_Msg_Move_Start *message)
{
    Simp_ClientEntity_Actor *pxActor = m_pxParentSystem->GetOwner();
    if (!pxActor) return false;
    if (message) {
        const Simp_Msg_Move_DeathVolume_Start *pxStartDVMsg = static_cast<const Simp_Msg_Move_DeathVolume_Start *>(message);
        m_eType = pxStartDVMsg->m_eType;
        switch (m_eType) {
        case 0: m_uAnimID = 52; m_bLoopAnim = false; break;
        case 1: m_uAnimID = 26; m_bLoopAnim = false; break;
        case 2: m_uAnimID = 51; m_bLoopAnim = false; break;
        case 3: m_uAnimID = 63; m_bLoopAnim = false; break;
        }
        m_xRespawn = pxStartDVMsg->m_xRespawn;
        m_fRespawnOri = pxStartDVMsg->m_fRespawnOri;
        if (!Simp_Move::Start(message)) return false;
        pxActor->SendDazedMessage(true, true);
        Simp_ClientEntity_Player *player = FindMoveEntity<Simp_ClientEntity_Player>(m_pxParentSystem->GetOwnerGuid());
        m_bHasDropped = false;
        if (player) player->m_fCameraPitchBias = m_eType == 1 ? dbg_fSimp_DVFallCameraPitchBias : dbg_fSimp_DVCameraPitchBias;
        Simp_Rumble_System::PlayRumble(SIMP_RUMBLE_EFFECT_HUD_MEDIUM_SHORT, pxActor->Guid);
        return true;
    }
    return false;
}
bool Simp_Move_DeathVolume::HasFinished() const
{
    if (m_bHasDropped) return true;
    if (m_eType == 1) return m_fLifetimeTimer >= 2.0f;
    return Simp_Move::HasFinished();
}
// A player's screen fades out shortly before the death animation ends (after 1.8s of a fall). A fall stops counting
// once the actor has dropped, and a landed fall loops the lying animation.
Simp_Move *Simp_Move_DeathVolume::Update()
{
    Simp_ClientEntity_Player *pxPlayer;
    unsigned int uCamera;
    Asura_Animation *pxAnimation;
    bool bFadeOut;
    Simp_ClientEntity_Actor *owner;
    pxPlayer = FindMoveEntity<Simp_ClientEntity_Player>(m_pxParentSystem->GetOwnerGuid());
    if (pxPlayer) {
        uCamera = pxPlayer->m_pxGameCamera->m_iCameraIndex;
        if (!Simp_Game_Core::FadingOut(uCamera) && Simp_Game_Core::FadeFinished(uCamera) &&
            !Simp_Game_Core::s_bRequestDeathFail) {
            bFadeOut = false;
            if (m_eType == 1) {
                if (m_fLifetimeTimer >= 1.8f)
                    bFadeOut = true;
            } else {
                pxAnimation = pxPlayer->m_xShapeInstance.m_pxAnimation;
                if (pxAnimation) {
                    Asura_AnimationController_Animation *pxControllerAnimation =
                        pxAnimation->GetControllerAnimationFromHash(m_uControllerAnimationHash);
                    if (pxControllerAnimation && pxControllerAnimation->GetTimeUntilFinished() < 0.2f)
                        bFadeOut = true;
                }
            }
            if (bFadeOut)
                Simp_Game_Core::FadeOut(uCamera, Simp_ServerEntity_Player::GetFadeOutTime());
        }
    }
    if (m_eType == 0) {
        owner = m_pxParentSystem->GetOwner();
        if (owner && m_xInitialPosition.y > 0.1f + owner->GetCurrentPosition()->y)
            m_bHasDropped = true;
    }
    if (m_eType == 1 && Simp_Move::HasFinished()) {
        m_uAnimID = 25;
        m_bLoopAnim = true;
        StartAnim();
    }
    return Simp_Move::Update();
}
void Simp_Move_DeathVolume::Abort()
{
    Simp_Move::Abort();
    Simp_ClientEntity_Actor *owner = m_pxParentSystem->GetOwner();
    if (owner && (Simp_ClientEntity_Actor::IsPlayerCharacter(owner->m_eCharacterType) || !owner->m_bCanDie)) {
        owner->SendDazedMessage(false, true);
        if (owner->Guid - 2000 <= 3) {
            Simp_ClientEntity_Player *player = static_cast<Simp_ClientEntity_Player *>(owner);
            player->DetachCamera(false);
            player->m_fCameraPitchBias = 0.0f;
            Simp_Game_Core::FadeIn(player->GetGameCamera()->GetCameraIndex(), 0.0f);
        }
    }
}
// Ends the death. A non-player that can die is killed; anyone else goes back to the respawn point. The screen fades
// back in and a player who can't die is dazed. If nobody is left to play on, the death fails.
void Simp_Move_DeathVolume::Finish()
{
    Simp_Move::Finish();
    Simp_ClientEntity_Actor *pxActor = m_pxParentSystem->GetOwner();
    if (!pxActor) return;
    Simp_ClientEntity_Player *pxPlayer = FindMoveEntity<Simp_ClientEntity_Player>(m_pxParentSystem->GetOwnerGuid());
    Asura_Animation *pxAnimation = pxActor->m_xShapeInstance.m_pxAnimation;
    if (pxAnimation && pxAnimation->GetControllerAnimationFromHash(m_uControllerAnimationHash)) {
        pxAnimation->DestroyController(m_uControllerAnimationHash);
        pxActor->PlayAnim(0, 8, 0.0f, false, 16, false, true, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
    }
    if (Simp_ClientEntity_Actor::IsPlayerCharacter(pxActor->m_eCharacterType) || !pxActor->m_bCanDie) {
        pxActor->SendDazedMessage(false, true);
        Asura_Message *pxMessage = Asura_Network::CreateMessage(ASURA_MSGID_TELEPORT, sizeof(Asura_Message_Teleport), 0, 0);
        if (pxMessage) {
            Asura_Message_Teleport *pxData = (Asura_Message_Teleport *)pxMessage->m_pData;
            if (pxData) {
                pxData->m_xOrientation.FromEuler(Asura_Euler_3(0.0f, m_fRespawnOri, 0.0f));
                pxData->m_xPosition = m_xRespawn;
            }
            pxMessage->From = ASURA_GUID_SERVER;
            pxMessage->To = pxActor->Guid;
            Asura_Network::Send(pxMessage, true, true);
        }
        if (pxPlayer) {
            pxPlayer->DetachCamera(false);
            pxPlayer->m_fCameraPitchBias = 0.0f;
        }
    } else {
        pxActor->PlayHaloPFX();
        Simp_Damage_System::DealDamage(999, pxActor->Guid, Asura_Maths::ZeroVector3, 1.0f, SIMP_DT_NORMAL, 0, 0,
                                       Asura_Maths::ZeroVector3, 80);
    }
    if (pxPlayer && (pxPlayer->m_fHealth >= 0.01f || Simp_Settings::s_uNumberOfLocalPlayers == 2))
        Simp_Game_Core::FadeIn(pxPlayer->m_pxGameCamera->GetCameraIndex(), Simp_ServerEntity_Player::GetFadeInTime());
    if (!pxActor->m_bCanDie && pxActor->m_fHealth < 0.01f) {
        pxActor->SendDazedMessage(true, true);
        Asura_Message *pxMessage = Asura_Network::CreateMessage(32832, sizeof(Simp_Msg_Move_Start), 0, 0);
        if (pxMessage) {
            Simp_Msg_Move_Start *data = static_cast<Simp_Msg_Move_Start *>(pxMessage->m_pData);
            if (data) {
                data->m_uID = Simp_Move_KnockdownDazed::GetClassHash();
                data->m_bFromPlayerSystem = false;
                data->m_bForceAbort = false;
                SendMoveStart(pxMessage, this);
            }
        }
        if (pxPlayer) {
            if (Simp_Settings::s_uNumberOfLocalPlayers == 2) {
                unsigned int uOtherGuid = 2000;
                if (m_pxParentSystem->GetOwnerGuid() == 2000) uOtherGuid = 2001;
                if (FindMoveEntity<Simp_ClientEntity_Player>(uOtherGuid)->m_fHealth < 0.01f)
                    Simp_Game_Core::RequestDeathFail();
            } else {
                for (Asura_Hashed_List_It<Simp_ServerActor_NPC> xIt(&Simp_ServerActor_NPC::s_xBuddies); !xIt.Done();
                     xIt.Next()) {
                    Simp_ServerActor_NPC *pxBuddy = xIt.GetCurrent();
                    if (pxBuddy->m_fHealth < 0.01f && pxBuddy->m_eCharacterType != pxPlayer->m_eCharacterType)
                        Simp_Game_Core::RequestDeathFail();
                }
                pxPlayer->m_bPlayerSwitchRequested = true;
            }
        }
    }
}

void Simp_Move_DeathVolume::SendStartMsg()
{
    Asura_Message *pxMessage = Asura_Network::CreateMessage(32832, sizeof(Simp_Msg_Move_DeathVolume_Start), 0, 0);
    if (pxMessage) {
        Simp_Msg_Move_DeathVolume_Start *data = static_cast<Simp_Msg_Move_DeathVolume_Start *>(pxMessage->m_pData);
        if (data) {
            data->m_uID = m_uHash;
            data->m_bFromPlayerSystem = true;
            data->m_bForceAbort = false;
            data->m_eType = m_eType;
            data->m_xRespawn = m_xRespawn;
            data->m_fRespawnOri = m_fRespawnOri;
            SendMoveStart(pxMessage, this);
        }
    }
}
Simp_Move_HeavyFlinch::Simp_Move_HeavyFlinch(Simp_Movement_System *parent)
    : Simp_Move(parent, -550163665), m_pxSoundEvent(0)
{
    m_uAnimID = 41;
    m_bLoopAnim = false;
    m_uAnimFlags |= 0x01000000u;
}
// Heavy hit turns the actor away from the hit and knocks it back (41, or randomly 42 if the actor's table has one).
// The actor is dazed while it lasts.
bool Simp_Move_HeavyFlinch::Start(const Simp_Msg_Move_Start *pxStartMsg)
{
    Simp_ClientEntity_Actor *pxActor = m_pxParentSystem->GetOwner();
    if (!pxActor) return false;
    if (m_pxSoundEvent) Asura_Sound_Event_System::PlayEvent(m_pxSoundEvent, 0, pxActor->GetCurrentPosition(), 1.0f);
    if (pxStartMsg) {
        Asura_Vector_3 xDirection(-pxStartMsg->m_xDirection.x, 0.0f, -pxStartMsg->m_xDirection.z);
        float fMag = xDirection.Normalise();
        Asura_Matrix_3x3 xOri;
        if (fMag < 0.9f)
            xOri = *pxActor->GetCurrentOrientation();
        else
            Asura_Maths::OrientationFromDirection(xOri, xDirection);
        SetTargetPosAndOri(*pxActor->GetCurrentPosition(), xOri);
    }
    m_xCurrentPosition = *pxActor->GetCurrentPosition();
    m_xPreviousPosition = *pxActor->GetCurrentPosition();
    m_uAnimID = 41;
    if (Asura_Random::GetInt(0, 1) && pxActor->m_pxAnimTable) {
        unsigned int uAnimID = pxActor->m_pxAnimTable->GetAnimID(pxActor->GetCurrentAnimTablePage(), 42, 0);
        if (uAnimID && uAnimID != 3507) m_uAnimID = 42;
    }
    m_bLoopAnim = false;
    Simp_Rumble_System::PlayRumble(SIMP_RUMBLE_EFFECT_HUD_HEAVY_HIT, pxActor->Guid);
    if (Simp_Move::Start(pxStartMsg)) {
        pxActor->m_bIsFlinching = true;
        pxActor->SendDazedMessage(true, true);
        return true;
    }
    return false;
}
// Plays animation 43.
Simp_Move *Simp_Move_HeavyFlinch::Update()
{
    if (!m_bLoopAnim) {
        bool bFinished = Simp_Move::HasFinished();
        Simp_ClientEntity_Actor *owner = m_pxParentSystem->GetOwner();
        if (owner) {
            m_xPreviousPosition = m_xCurrentPosition;
            GetPosition(m_xCurrentPosition);
            Asura_Physics_Object *physics = GetMoveOwnerPhysics(owner);
            if (physics) {
                if (bFinished) physics->SetFeelsGravity(true);
                else physics->SetFeelsGravity(false);
            }
        }
        if (bFinished) {
            m_uAnimID = 43;
            m_bLoopAnim = true;
            StartAnim();
        }
    }
    return Simp_Move::Update();
}
// Velocity is divided by the game time step, if there is one.
void Simp_Move_HeavyFlinch::GetVelocity(Asura_Vector_3 &velocity) const
{
    if (m_bLoopAnim) {
        Simp_Move::GetVelocity(velocity);
    } else {
        Asura_Vector_3 position;
        GetPosition(position);
        float fTime = Asura_Timers::s_fGameTime;
        if (fTime) {
            velocity = position - m_xPreviousPosition;
            velocity /= fTime;
        }
    }
}
bool Simp_Move_HeavyFlinch::HasFinished() const
{
    Simp_ClientEntity_Actor *owner = m_pxParentSystem->GetOwner();
    if (owner) {
        Asura_Physics_Object *physics = GetMoveOwnerPhysics(owner);
        if (physics) {
            bool bOnFloor = physics->IsInContactWithFloor() || physics->IsSupported();
            if (bOnFloor || physics->GetType() == ASURA_PHYSICS_OBJECT_EXTERNALCONTROL)
                return m_bLoopAnim || Simp_Move::HasFinished();
        }
    }
    return false;
}
void Simp_Move_HeavyFlinch::Abort()
{
    Simp_Move::Abort();
    Simp_ClientEntity_Actor *pxActor = m_pxParentSystem->GetOwner();
    if (pxActor) {
        pxActor->m_bIsFlinching = false;
        Asura_Physics_Object *physics = GetMoveOwnerPhysics(pxActor);
        if (physics) physics->SetFeelsGravity(true);
    }
}
void Simp_Move_HeavyFlinch::Finish()
{
    Simp_Move::Finish();
    Simp_ClientEntity_Actor *pxActor = m_pxParentSystem->GetOwner();
    if (pxActor) {
        pxActor->m_bIsFlinching = false;
        Asura_Physics_Object *physics = GetMoveOwnerPhysics(pxActor);
        if (physics) physics->SetFeelsGravity(true);
    }
}
bool Simp_Move_HeavyFlinch::ShouldStart(const Simp_Msg_Move_Start *)
{
    if (!m_pxParentSystem->GetOwner()) return false;
    Simp_Move *current = m_pxParentSystem->m_pxCurrentMove;
    bool allowed = true;
    if (current) {
        unsigned hash = current->m_uHash;
        if (hash == (unsigned)-550163665 || hash == (unsigned)-980973063 || hash == (unsigned)-352770386)
            return false;
    }
    return allowed;
}
Simp_Move_KnockdownLand::Simp_Move_KnockdownLand(Simp_Movement_System *parent)
    : Simp_Move(parent, -980973063)
{
    m_uAnimID = 45;
    m_bWaitForAnim = true;
}
bool Simp_Move_KnockdownLand::Start(const Simp_Msg_Move_Start *message)
{
    if (!m_pxParentSystem->GetOwner()) return false;
    return Simp_Move::Start(message);
}
void Simp_Move_KnockdownLand::Finish()
{
    Simp_Move::Finish();
    if (!m_pxParentSystem->GetOwner())
        return;
}
Simp_Move_KnockdownDazed::Simp_Move_KnockdownDazed(Simp_Movement_System *parent)
    : Simp_Move(parent, -352770386)
{
    m_uAnimID = 46;
    m_bLoopAnim = true;
    m_bNoHealthDaze = false;
    m_bMessageDaze = false;
}

// Flag 146 marks a nearly dead owner, flag 147 a message-started daze of a healthy one.
bool Simp_Move_KnockdownDazed::Start(const Simp_Msg_Move_Start *pxStartMsg)
{
    Simp_ClientEntity_Actor *pxActor = m_pxParentSystem->GetOwner();
    if (!pxActor) return false;
    m_bNoHealthDaze = pxActor->m_fHealth < 0.01f;
    m_bMessageDaze = !m_bNoHealthDaze && pxStartMsg;
    if (pxActor->m_bCanDie && IsMoveHealthDead(pxActor->m_fHealth)) pxActor->PlayHaloPFX();
    Asura_Physics_Object *physics = GetMoveOwnerPhysics(pxActor);
    if (physics) physics->SetCollisionGroupsToCollideWith(physics->GetCollisionGroupsToCollideWith() & ~4u);
    return Simp_Move::Start(pxStartMsg);
}
// Recovery from a daze: a player above a quarter of its initial health; an NPC after its knockdown time (in a mob)
// or 10s; anyone else after the tactical system's normal daze time.
bool Simp_Move_KnockdownDazed::HasFinished() const
{
    Simp_ClientEntity_Actor *pxActor = m_pxParentSystem->GetOwner();
    if (!pxActor) return true;
    if (IsMoveHealthDead(pxActor->m_fHealth) && !pxActor->m_bFadeAfterDeath) return false;
    if (m_bMessageDaze) return false;
    if (Simp_ClientEntity_Actor::IsPlayerCharacter(pxActor->m_eCharacterType) && m_bNoHealthDaze) {
        if (pxActor->m_fHealth > 0.25f * Simp_ServerEntity_Actor::FindEntity(pxActor->Guid)->m_fInitialHealth) return true;
    } else if (!IsMoveHealthDead(pxActor->m_fHealth) && m_bNoHealthDaze) {
        Simp_ClientActor_NPC *npc = FindMoveEntity<Simp_ClientActor_NPC>(pxActor->Guid);
        float time = npc->m_bIsInMob ? npc->m_fSecondsSpentInKnockdown : 10.0f;
        if (m_fLifetimeTimer >= time) return true;
    } else {
        if (m_fLifetimeTimer >= Axon_Project_Tactical_System::s_fKnockdownDazedTimerNormal) return true;
    }
    return false;
}

// Dazed player with no health: fails the level once the other player (or every other buddy) is down too, and asks for
// a player switch after 2s. Dying owner fades out with the daze anim still playing. A daze started from a message
// becomes a health daze when the owner dies or times out normally.
Simp_Move *Simp_Move_KnockdownDazed::Update()
{
    Simp_ClientEntity_Player *pxPlayer = FindMoveEntity<Simp_ClientEntity_Player>(m_pxParentSystem->GetOwnerGuid());
    if (pxPlayer && pxPlayer->m_fHealth < 0.01f) {
        if (Simp_Settings::s_uNumberOfLocalPlayers == 2) {
            unsigned int uOtherPlayer = 2000;
            if (m_pxParentSystem->GetOwnerGuid() == 2000) uOtherPlayer = 2001;
            if (FindMoveEntity<Simp_ClientEntity_Player>(uOtherPlayer)->m_fHealth < 0.01f)
                Simp_Game_Core::RequestDeathFail();
        } else {
            for (Asura_Hashed_List_It<Simp_ServerActor_NPC> xIt(&Simp_ServerActor_NPC::s_xBuddies); !xIt.Done();
                 xIt.Next()) {
                Simp_ServerActor_NPC *pxBuddy = xIt.GetCurrent();
                if (pxBuddy->m_fHealth < 0.01f && pxBuddy->m_eCharacterType != pxPlayer->m_eCharacterType)
                    Simp_Game_Core::RequestDeathFail();
            }
        }
        if (m_fLifetimeTimer >= 2.0f) pxPlayer->m_bPlayerSwitchRequested = true;
    }
    Simp_ClientEntity_Actor *owner = m_pxParentSystem->GetOwner();
    if (owner) {
        if (owner->m_bCanDie && IsMoveHealthDead(owner->m_fHealth) && owner->m_bFadeAfterDeath) {
            Asura_AnimationController_Animation *pxControllerAnimation =
                owner->m_xShapeInstance.GetAnimation()->GetControllerAnimationFromHash(m_uControllerAnimationHash);
            if (pxControllerAnimation && !pxControllerAnimation->IsFinished()) {
                float fAlpha = 1.0f - Asura_Maths::Min(1.0f, pxControllerAnimation->m_fParametricTimer / 0.7f);
                fAlpha *= fAlpha;
                if (fAlpha < owner->m_xShapeInstance.GetAlpha()) owner->SetAlpha(fAlpha);
            }
        }
    }
    if (m_bMessageDaze) {
        if (owner && owner->m_fHealth < 0.01f) {
            m_bMessageDaze = false;
            m_bNoHealthDaze = true;
        } else if (m_fLifetimeTimer >= Axon_Project_Tactical_System::s_fKnockdownDazedTimerNormal) {
            m_bMessageDaze = false;
        }
    }
    return Simp_Move::Update();
}

// Restores the owner's collision groups like Abort does. A dazed owner that can die and has no health left
// deactivates itself.
void Simp_Move_KnockdownDazed::Finish()
{
    Simp_Move::Finish();
    Simp_ClientEntity_Actor *owner = m_pxParentSystem->GetOwner();
    if (owner) {
        Asura_Physics_Object *physics = GetMoveOwnerPhysics(owner);
        if (physics) physics->SetCollisionGroupsToCollideWith(physics->GetCollisionGroupsToCollideWith() | 4u);
        if (owner->m_bCanDie && IsMoveHealthDead(owner->m_fHealth)) {
            Asura_Message *pxMessage = Asura_Network::CreateMessage(ASURA_MSG_DEACTIVATE, 0, 0, 0);
            if (pxMessage) {
                pxMessage->From = owner->Guid;
                pxMessage->To = owner->Guid;
                Asura_Network::Send(pxMessage, true, true);
            }
        }
        owner->SetAlpha(1.0f);
    }
}
void Simp_Move_KnockdownDazed::Abort()
{
    Simp_Move::Abort();
    Simp_ClientEntity_Actor *owner = m_pxParentSystem->GetOwner();
    if (owner) {
        Asura_Physics_Object *physics = GetMoveOwnerPhysics(owner);
        if (physics) physics->SetCollisionGroupsToCollideWith(physics->GetCollisionGroupsToCollideWith() | 4u);
        owner->SetAlpha(1.0f);
    }
}
Simp_Move_KnockdownGetUp::Simp_Move_KnockdownGetUp(Simp_Movement_System *parent)
    : Simp_Move(parent, -349885917) { m_uAnimID = 47; }
bool Simp_Move_KnockdownGetUp::ShouldStart(const Simp_Msg_Move_Start *)
{
    Simp_ClientEntity_Actor *pxActor = m_pxParentSystem->GetOwner();
    if (!pxActor) return false;
    return !IsMoveHealthDead(pxActor->m_fHealth);
}
bool Simp_Move_KnockdownGetUp::Start(const Simp_Msg_Move_Start *data)
{
    Simp_ClientEntity_Actor *pxActor = m_pxParentSystem->GetOwner();
    if (!pxActor) return false;
    if (Simp_Move::Start(data)) {
        float health = pxActor->m_fHealth;
        if (health <= 0.01f && !IsMoveHealthDead(health)) {
            Asura_Message *pxMessage = Asura_Network::CreateMessage(32798, 0, 0, 0);
            if (pxMessage) {
                pxMessage->To = pxActor->Guid;
                pxMessage->From = pxActor->Guid;
                Asura_Network::Send(pxMessage, true, true);
            }
        }
        return true;
    }
    return false;
}
// Getting up ends the daze where the actor stands. An NPC is told to stand still.
void Simp_Move_KnockdownGetUp::Finish()
{
    Simp_ClientEntity_Actor *pxActor = (Simp_ClientEntity_Actor *)m_pxParentSystem->GetOwner();
    if (!pxActor) return;
    pxActor->SendDazedMessage(false, true);
    m_xTargetPosition = *pxActor->GetCurrentPosition();
    m_xTargetOrient = Asura_Quat(*pxActor->GetCurrentOrientation());
    Simp_ClientActor_NPC *pxNPC = FindMoveEntity<Simp_ClientActor_NPC>(pxActor->Guid);
    if (pxNPC) pxNPC->SendStandStillMessage();
    Simp_Move::Finish();
}
Simp_Move_Attractor::Simp_Move_Attractor(Simp_Movement_System *parent, unsigned hash)
    : Simp_Move(parent, hash), m_uAttractorHandlerHash(0), m_uAttractorID(-1),
      m_uPendingAttractorID(-1), m_uOffsetMarkerID(0), m_uAttractorMoveFlags(0)
{ m_uAnimID = 0; }
bool Simp_Move_Attractor::Start(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move::Start(pxStartMsg)) return false;
    Simp_ClientEntity_Actor *owner = m_pxParentSystem->GetOwner();
    bool bLockCamera = (m_uAttractorMoveFlags >> 29) & 1;
    if (FindMoveEntity<Simp_ClientEntity_Player>(owner->Guid))
        static_cast<Simp_ClientEntity_Player *>(owner)->m_bLockCameraBehind = bLockCamera;
    if (pxStartMsg) {
        const Simp_Msg_Move_Attractor_Start *pxStartAttractorMsg = static_cast<const Simp_Msg_Move_Attractor_Start *>(pxStartMsg);
        m_uAttractorHandlerHash = pxStartAttractorMsg->m_uAttractorHandlerHash;
        m_uAttractorID = pxStartAttractorMsg->m_uAttractorID;
    } else {
        m_uAttractorID = m_uPendingAttractorID;
    }
    m_uPendingAttractorID = -1;
    return true;
}

// Shared finish, then the same camera release Abort does.
void Simp_Move_Attractor::Finish()
{
    Simp_Move::Finish();
    Simp_ClientEntity_Actor *owner = m_pxParentSystem->GetOwner();
    if (FindMoveEntity<Simp_ClientEntity_Player>(owner->Guid))
        static_cast<Simp_ClientEntity_Player *>(owner)->m_bLockCameraBehind = false;
}

// Aborting an attractor move releases a player's locked camera (the flag Start sets from the move's bit 29).
void Simp_Move_Attractor::Abort()
{
    Simp_Move::Abort();
    Simp_ClientEntity_Actor *owner = m_pxParentSystem->GetOwner();
    if (FindMoveEntity<Simp_ClientEntity_Player>(owner->Guid))
        static_cast<Simp_ClientEntity_Player *>(owner)->m_bLockCameraBehind = false;
}
void Simp_Move_Attractor::GetVelocity(Asura_Vector_3 &xVelocity) const
{
    Simp_Move::GetVelocity(xVelocity);
    ApplyAttractorVelocityCorrection(xVelocity);
}
// With the move's bit 31 set, velocity is corrected by the attractor's closest point to the owner (or to its offset
// marker).
void Simp_Move_Attractor::ApplyAttractorVelocityCorrection(Asura_Vector_3 &xVelocity) const
{
    if (m_uAttractorMoveFlags >> 31) {
        Asura_Attractor_Compiled *pxAttractor = GetAttractor();
        Simp_ClientEntity_Actor *owner = m_pxParentSystem->GetOwner();
        if (pxAttractor && owner) {
            Asura_Vector_3 position;
            if (m_uOffsetMarkerID == 0) position = *owner->GetCurrentPosition();
            else owner->m_xShapeInstance.GetMarkerLocationFromHash(m_uOffsetMarkerID, &position, 0, true, -1);
            Asura_Vector_3 closest;
            pxAttractor->GetRelativePosition(position, 0.0f, 0, 0, 0, &closest, false);
            xVelocity -= closest;
        }
    }
}


// With bit 31 the owner's offset marker is aligned with the attractor.
void Simp_Move_Attractor::GetPosition(Asura_Vector_3 &xPosition) const
{
    Simp_Move::GetPosition(xPosition);
    if (m_uAttractorMoveFlags >> 31) {
        Asura_Matrix_3x3 xOrient;
        GetOrient(xOrient);
        AlignMarkerWithAttractor(m_uOffsetMarkerID, xOrient, xPosition, xPosition);
    }
}
void Simp_Move_Attractor::GetOrient(Asura_Matrix_3x3 &xOrient) const
{
    if ((m_uAttractorMoveFlags >> 30) & 1) {
        GetOrientOppositeAttractor(xOrient);
        return;
    }
    Simp_Move::GetOrient(xOrient);
}
bool Simp_Move_Attractor::HasFinished() const
{
    Asura_Attractor_Compiled *attractor = FindMoveAttractor(m_uAttractorID);
    if (!attractor) return true;
    if (attractor->m_uFlags & 1) return Simp_Move::HasFinished();
    return true;
}
void Simp_Move_Attractor::SendStartMsg()
{
    Asura_Message *pxMessage = Asura_Network::CreateMessage(32832, sizeof(Simp_Msg_Move_Attractor_Start), 0, 0);
    if (pxMessage) {
        Simp_Msg_Move_Attractor_Start *data = static_cast<Simp_Msg_Move_Attractor_Start *>(pxMessage->m_pData);
        if (data) {
            data->m_uID = m_uHash;
            data->m_bFromPlayerSystem = true;
            data->m_bForceAbort = false;
            data->m_uAttractorID = m_uAttractorID;
            data->m_uAttractorHandlerHash = m_uAttractorHandlerHash;
            SendMoveStart(pxMessage, this);
        }
    }
}
void Simp_Move_Attractor::SetPendingAttractor(unsigned id) { m_uPendingAttractorID = id; }
Asura_Attractor_Compiled *Simp_Move_Attractor::GetPendingAttractor() const
{ return FindMoveAttractor(m_uPendingAttractorID); }
Asura_Attractor_Compiled *Simp_Move_Attractor::GetAttractor() const
{ return FindMoveAttractor(m_uAttractorID); }

// Faces against the attractor's normal.
void Simp_Move_Attractor::GetOrientOppositeAttractor(Asura_Matrix_3x3 &xOrient) const
{
    Asura_Vector_3 xAttractorNormal;
    GetAttractor()->GetNormal(xAttractorNormal);
    xAttractorNormal = -xAttractorNormal;
    Asura_Maths::OrientationFromDirection(xOrient, xAttractorNormal);
}


// Position that puts the owner's marker (turned by the orientation) on the attractor's closest point to it.
void Simp_Move_Attractor::AlignMarkerWithAttractor(unsigned int marker, const Asura_Matrix_3x3 &orient,
                                                   Asura_Vector_3 start, Asura_Vector_3 &position) const
{
    Simp_ClientEntity_Actor *owner = m_pxParentSystem->GetOwner();
    Asura_Attractor_Compiled *attractor = GetAttractor();
    if (!owner || !attractor) return;
    Asura_Vector_3 offset = Asura_Maths::ZeroVector3;
    if (marker) {
        owner->m_xShapeInstance.GetMarkerLocationFromHash(marker, &offset, 0, false, -1);
        offset = offset * orient;
    }
    Asura_Vector_3 closest;
    attractor->GetRelativePosition(start + offset, 0.0f, 0, &closest, 0, 0, true);
    position = closest - offset;
}
Simp_Move_Use::Simp_Move_Use(Simp_Movement_System *parent)
    : Simp_Move(parent, -1855231201), m_uUsable(999), m_fTimeToOrigin(0.0f),
      m_bReachedOrigin(false)
{
    m_uAnimID = 0;
    m_xPosAtStart.x = m_xPosAtStart.y = m_xPosAtStart.z = 0.0f;
    m_bUsingActualHashID = true;
    m_bUseVelocity = false;
    m_bSetYOrientOnFinish = true;
    m_bAllowReentry = true;
}
bool Simp_Move_Use::ShouldStart(const Simp_Msg_Move_Start *) { return true; }

// Remembers where and how the owner stood. Gives itself a fifth of a second per unit of distance to reach the
// usable's origin (none if already there or told not to move).
bool Simp_Move_Use::Start(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (pxStartMsg) {
        m_uAnimID = 0;
        if (!Simp_Move::Start(pxStartMsg)) return false;
        const Simp_Msg_Move_Usable_Start *pxStartUseMsg = static_cast<const Simp_Msg_Move_Usable_Start *>(pxStartMsg);
        m_uUsable = pxStartUseMsg->m_uUsableGuid;
        m_bDontMove = pxStartUseMsg->m_bDontMove;
        m_bReachedOrigin = false;
        Simp_ClientEntity_Interactive *interactive = FindMoveEntity<Simp_ClientEntity_Interactive>(m_uUsable);
        if (interactive) {
            Simp_ClientEntity_Actor *owner = m_pxParentSystem->GetOwner();
            if (owner) {
                m_xPosAtStart = *owner->GetCurrentPosition();
                m_fOriAtStart = owner->GetCurrentOrientation()->Heading();
                if (m_bDontMove || IsMoveAtPosition(m_xPosAtStart, interactive->m_xOriginPos))
                    m_fTimeToOrigin = 0.0f;
                else {
                    Asura_Vector_3 delta = interactive->m_xOriginPos - m_xPosAtStart;
                    m_fTimeToOrigin = PSVECMag((const Vec *)&delta) / 5.0f;
                }
                return true;
            }
        }
    }
    return false;
}

// Until the actor reaches the usable's origin, it moves there linearly over m_fTimeToOrigin.
void Simp_Move_Use::GetVelocity(Asura_Vector_3 &xVelocity) const
{
    Simp_Move::GetVelocity(xVelocity);
    if (!m_bReachedOrigin && m_fTimeToOrigin != 0.0f && !m_bDontMove) {
        Simp_ClientEntity_Interactive *interactive = FindMoveEntity<Simp_ClientEntity_Interactive>(m_uUsable);
        if (interactive) {
            Asura_Vector_3 xOrigin = interactive->m_xOriginPos;
            xVelocity = (xOrigin - m_xPosAtStart) / m_fTimeToOrigin;
        }
    }
}
void Simp_Move_Use::GetPosition(Asura_Vector_3 &xPosition) const
{
    Simp_Move::GetPosition(xPosition);
    if (!m_bReachedOrigin && m_fTimeToOrigin != 0.0f && !m_bDontMove) {
        Simp_ClientEntity_Interactive *interactive = FindMoveEntity<Simp_ClientEntity_Interactive>(m_uUsable);
        if (interactive) {
            Asura_Vector_3 xOrigin = interactive->m_xOriginPos;
            xPosition = m_xPosAtStart + (xOrigin - m_xPosAtStart) * (m_fLifetimeTimer / m_fTimeToOrigin);
        }
    }
}

// Until the actor reaches the usable's origin, its heading turns from the start heading to the origin's the short
// way round, in proportion to the time left.
void Simp_Move_Use::GetOrient(Asura_Matrix_3x3 &xOrient) const
{
    Simp_Move::GetOrient(xOrient);
    if (!m_bDontMove) {
        Simp_ClientEntity_Interactive *interactive = FindMoveEntity<Simp_ClientEntity_Interactive>(m_uUsable);
        if (interactive) {
            if (m_bReachedOrigin || m_fTimeToOrigin == 0.0f) {
                xOrient = interactive->m_xOriginOri;
            } else {
                float heading = interactive->m_xOriginOri.Heading();
                Asura_Euler_3 xOriEuler;
                xOriEuler.x = xOriEuler.y = xOriEuler.z = 0.0f;
                float delta = Asura_Maths::RadiansToZeroCentredRange(m_fOriAtStart - heading);
                float fScale = 1.0f - m_fLifetimeTimer / m_fTimeToOrigin;
                xOriEuler.y = heading + fScale * delta;
                xOriEuler.ToMatrix(xOrient);
            }
        }
    }
}
bool Simp_Move_Use::HasFinished() const
{
    if (m_bReachedOrigin) return Simp_Move::HasFinished();
    return false;
}


// Once the time to the origin has passed, the actor plays the usable's interact animation from its origin (unless
// told not to move) and tells the usable it's being used. A player can't jump.
Simp_Move *Simp_Move_Use::Update()
{
    Simp_Move *pxRetVal = Simp_Move::Update();
    if (!m_bReachedOrigin && m_fLifetimeTimer >= m_fTimeToOrigin) {
        m_bReachedOrigin = true;
        Simp_ClientEntity_Interactive *interactive = FindMoveEntity<Simp_ClientEntity_Interactive>(m_uUsable);
        if (interactive) {
            m_bUsingActualHashID = true;
            m_uAnimID = interactive->GetInteractAnimHash(m_pxParentSystem->GetOwner());
            if (!m_bDontMove) {
                const Asura_Matrix_3x3 &xOriginOri = interactive->m_xOriginOri;
                SetTargetPosAndOri(interactive->m_xOriginPos, xOriginOri);
                m_xInitialPosition = interactive->m_xOriginPos;
            }
            if (m_uAnimID) StartAnim();
            else m_uControllerAnimationHash = 0;
            Asura_Message *pxMessage = Asura_Network::CreateMessage(5, 0, 0, 0);
            if (pxMessage) {
                pxMessage->To = m_uUsable;
                pxMessage->From = m_pxParentSystem->GetOwnerGuid();
                pxMessage->m_bGuaranteed = true;
                Asura_Network::Send(pxMessage, true, true);
            }
        }
        Simp_ClientEntity_Player *pxPlayer = FindMoveEntity<Simp_ClientEntity_Player>(m_pxParentSystem->GetOwnerGuid());
        if (pxPlayer) {
            pxPlayer->PreventJump();
            pxPlayer->m_bJumpRequested = false;
        }
    }
    return pxRetVal;
}
void Simp_Move_Use::SendStartMsg()
{
    Asura_Message *pxMessage = Asura_Network::CreateMessage(32832, sizeof(Simp_Msg_Move_Usable_Start), 0, 0);
    if (pxMessage) {
        Simp_Msg_Move_Usable_Start *data = static_cast<Simp_Msg_Move_Usable_Start *>(pxMessage->m_pData);
        if (data) {
            data->m_uID = m_uHash;
            data->m_uUsableGuid = m_uUsable;
            data->m_bFromPlayerSystem = true;
            data->m_bForceAbort = false;
            SendMoveStart(pxMessage, this);
        }
    }
}
void Simp_Move_Use::Finish()
{
    Simp_Move::Finish();
    Asura_Message *pxMessage = Asura_Network::CreateMessage(ASURA_MSG_NOTIFYFINISHED, 0, 0, 0);
    if (pxMessage) {
        pxMessage->To = m_uUsable;
        pxMessage->From = m_pxParentSystem->GetOwnerGuid();
        pxMessage->m_bGuaranteed = true;
        Asura_Network::Send(pxMessage, true, true);
    }
}
void Simp_Move_Use::Abort()
{
    Simp_Move::Abort();
    if (m_bReachedOrigin) {
        Asura_Message *message = Asura_Network::CreateMessage(ASURA_MSG_NOTIFYFINISHED, 0, 0, 0);
        if (message) {
            message->To = m_uUsable;
            message->From = m_pxParentSystem->GetOwnerGuid();
            message->m_bGuaranteed = true;
            Asura_Network::Send(message, true, true);
        }
    } else {
        Asura_Message *message = Asura_Network::CreateMessage(ASURA_MSG_ACTIVATE, 0, 0, 0);
        if (message) {
            message->To = m_uUsable;
            message->From = m_pxParentSystem->GetOwnerGuid();
            message->m_bGuaranteed = true;
            Asura_Network::Send(message, true, true);
        }
    }
}
Simp_Move_ReviveBuddy::Simp_Move_ReviveBuddy(Simp_Movement_System *parent)
    : Simp_Move(parent, -228404183), m_uBuddyGuid(ASURA_GUID_UNREGISTERED)
{
    m_uAnimID = 60;
    m_bAllowReentry = true;
}
bool Simp_Move_ReviveBuddy::ShouldStart(const Simp_Msg_Move_Start *) { return true; }
// Reviver stands 0.75 units from its buddy, on the level line between them, facing the buddy.
bool Simp_Move_ReviveBuddy::Start(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (pxStartMsg) {
        if (!Simp_Move::Start(pxStartMsg)) return false;
        const Simp_Msg_Move_Usable_Start *data = static_cast<const Simp_Msg_Move_Usable_Start *>(pxStartMsg);
        m_uBuddyGuid = data->m_uUsableGuid;
        Simp_ClientEntity_Actor *pxBuddy = FindMoveEntity<Simp_ClientEntity_Actor>(m_uBuddyGuid);
        if (pxBuddy) {
            Simp_ClientEntity_Actor *owner = m_pxParentSystem->GetOwner();
            if (owner) {
                Asura_Vector_3 xDirection = *pxBuddy->GetCurrentPosition() - *owner->GetCurrentPosition();
                xDirection.y = 0.0f;
                if (xDirection.ApproximatelyEquals(Asura_Maths::ZeroVector3, 1e-06f)) {
                    xDirection.x = 0.0f;
                    xDirection.z = 1.0f;
                } else {
                    xDirection.Normalise();
                }
                Asura_Matrix_3x3 xTargetOri;
                Asura_Maths::OrientationFromDirection(xTargetOri, xDirection);
                SetTargetPosAndOri(*pxBuddy->GetCurrentPosition() - xDirection * 0.75f, xTargetOri);
                return true;
            }
        }
    }
    return false;
}
void Simp_Move_ReviveBuddy::SendStartMsg()
{
    Asura_Message *pxMessage = Asura_Network::CreateMessage(32832, sizeof(Simp_Msg_Move_Usable_Start), 0, 0);
    if (pxMessage) {
        Simp_Msg_Move_Usable_Start *data = static_cast<Simp_Msg_Move_Usable_Start *>(pxMessage->m_pData);
        if (data) {
            data->m_uID = m_uHash;
            data->m_uUsableGuid = m_uBuddyGuid;
            data->m_bFromPlayerSystem = true;
            data->m_bForceAbort = false;
            SendMoveStart(pxMessage, this);
        }
    }
}
Simp_Move *Simp_Move_ReviveBuddy::Update()
{
    Simp_ClientEntity_Actor *owner = m_pxParentSystem->GetOwner();
    if (owner) m_xTargetPosition.y = owner->GetCurrentPosition()->y;
    return Simp_Move::Update();
}
void Simp_Move_ReviveBuddy::Finish()
{
    Simp_Move::Finish();
    Simp_ClientEntity_Actor *pxActor = FindMoveEntity<Simp_ClientEntity_Actor>(m_uBuddyGuid);
    if (pxActor && Simp_ClientEntity_Actor::IsPlayerCharacter(pxActor->m_eCharacterType)) {
        Asura_Message *message = Asura_Network::CreateMessage(32798, 0, 0, 0);
        if (message) {
            message->To = m_uBuddyGuid;
            message->From = m_pxParentSystem->GetOwnerGuid();
            Asura_Network::Send(message, true, true);
        }
    } else {
        Asura_Message *message = Asura_Network::CreateMessage(32832, sizeof(Simp_Msg_Move_Start), 0, 0);
        if (message) {
            Simp_Msg_Move_Start *data = static_cast<Simp_Msg_Move_Start *>(message->m_pData);
            if (data) {
                data->m_uID = -349885917;
                data->m_bFromPlayerSystem = false;
                data->m_bForceAbort = true;
                message->To = m_uBuddyGuid;
                message->From = m_pxParentSystem->GetOwnerGuid();
                message->m_bGuaranteed = true;
                Asura_Network::Send(message, true, true);
            }
        }
    }
}


// Revive is over when the move's controller animation is.
bool Simp_Move_ReviveBuddy::HasFinished() const
{
    Simp_ClientEntity_Actor *owner = m_pxParentSystem->GetOwner();
    if (!owner) return true;
    Asura_Animation *animation = owner->m_xShapeInstance.m_pxAnimation;
    if (!animation) return true;
    Asura_AnimationController_Animation *controller = animation->GetControllerAnimationFromHash(m_uControllerAnimationHash);
    if (!controller) return true;
    return controller->IsFinished();
}




Simp_Move_Melee::Simp_Move_Melee(Simp_Movement_System *parent, unsigned hash)
    : Simp_Move(parent, hash), m_bEndMeleeMessageNeeded(false) {}
void Simp_Move_Melee::FillInBeginMeleeMessageData(Simp_Message_Actor_BeginMeleeAttack *data)
{
    if (data) {
        Simp_ClientEntity_Actor *owner = m_pxParentSystem->GetOwner();
        data->m_fDamage = Simp_Message_Actor_BeginMeleeAttack::fMELEE_DAMAGE_USE_WEAPON_DATA;
        data->m_fRange = Axon_Project_Tactical_System::s_fMeleeRange;
        data->m_fMinRange = 0.0f;
        data->m_fHeight = Axon_Project_Tactical_System::s_fMeleeHeight;
        data->m_fHalfAngleWidth = Axon_Project_Tactical_System::s_fMeleeAttackAngle;
        data->m_uDamageFlags = 0;
        bool bInMob = owner && owner->m_bIsInMob;
        SIMP_DAMAGETYPE eType = SIMP_DT_NORMAL;
        if (bInMob) eType = SIMP_DT_MOB;
        data->m_eDamageType = eType;
        data->m_fPowerCost = 0.0f;
        data->m_bEndImmediately = true;
        data->m_eRumbleEffect = 0;
    }
}

// Message 32864 carries the begin-melee-attack payload. m_bEndMeleeMessageNeeded stays set until the end message
// goes out.
Simp_Move *Simp_Move_Melee::Update()
{
    if (!m_bEndMeleeMessageNeeded) {
        Simp_ClientEntity_Actor *owner = m_pxParentSystem->GetOwner();
        if (owner && owner->m_xShapeInstance.m_pxAnimation &&
            (owner->m_xShapeInstance.m_pxAnimation->GetFlagsForAllAnimsLastFrame() & 8)) {
            Asura_Message *message = Asura_Network::CreateMessage(32864, sizeof(Simp_Message_Actor_BeginMeleeAttack), 0, 0);
            if (message) {
                Simp_Message_Actor_BeginMeleeAttack *data = static_cast<Simp_Message_Actor_BeginMeleeAttack *>(message->m_pData);
                FillInBeginMeleeMessageData(data);
                if (!data->m_bEndImmediately) m_bEndMeleeMessageNeeded = true;
                unsigned int guid = m_pxParentSystem->GetOwnerGuid();
                message->To = guid;
                message->From = guid;
                Asura_Network::Send(message, true, true);
            }
        }
    }
    return Simp_Move::Update();
}
void Simp_Move_Melee::Finish() { EndMoveMelee(); Simp_Move::Finish(); }
void Simp_Move_Melee::Abort() { EndMoveMelee(); Simp_Move::Abort(); }
Simp_Move_Flung::Simp_Move_Flung(Simp_Movement_System *parent)
    : Simp_Move(parent, -479798784)
{
    m_uAnimID = 16;
    m_bLoopAnim = false;
    m_bAlwaysCheckNextMoves = true;
    m_bPreventTarget = false;
    m_bAllowMultipleInstances = true;
}
bool Simp_Move_Flung::ShouldStart(const Simp_Msg_Move_Start *) { return true; }

// Flight lasts twice the time to the top of the owner's jump (clamped to 0.5..1.2s).
bool Simp_Move_Flung::Start(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (pxStartMsg) {
        const Simp_Msg_Move_Flung_Start *data = static_cast<const Simp_Msg_Move_Flung_Start *>(pxStartMsg);
        m_bTarget = data->m_bTarget;
        m_xTarget = data->m_xTarget;
        m_bUseOwnerOri = !data->m_bCanStartFalling;
        m_bLoopAnim = false;
        m_uAnimID = 16;
        m_fAnimDuration = -1.0f;
        Simp_ClientEntity_Actor *owner = m_pxParentSystem->GetOwner();
        if (owner) {
            Asura_Physics_Object *physics = GetMoveOwnerPhysics(owner);
            if (physics) {
                Asura_Vector_3 xJumpVelocity;
                physics->GetActorJumpVelocity(xJumpVelocity);
                float gravity = Asura_Physics_System::GetGravityScalar() * physics->GetGravityScale();
                if (gravity)
                    m_fAnimDuration = Asura_Maths::ClampToRange(2.0f * (-xJumpVelocity.y / gravity), 0.5f, 1.2f);
            }
        }
        return Simp_Move::Start(pxStartMsg);
    }
    return false;
}

// While flung: a target pulls horizontal velocity towards the speed that lands the actor on it. No target: a player
// steers with the stick at its fall turn rate. After the flight the fall anim loops.
Simp_Move *Simp_Move_Flung::Update()
{
    float fTurnRate = 360.0f;
    Simp_ClientEntity_Player *pxPlayer = 0;
    Asura_Physics_Object *physics = 0;
    Simp_ClientEntity_Actor *owner = m_pxParentSystem->GetOwner();
    if (owner) {
        physics = owner->GetPhysicsObject();
        if (!physics) {
            physics = Simp_ServerEntity_Actor::FindEntity(owner->Guid)->GetPhysicsObject();
        } else {
            pxPlayer = FindMoveEntity<Simp_ClientEntity_Player>(m_pxParentSystem->GetOwnerGuid());
            fTurnRate = pxPlayer->GetMetrics()->m_fFallTurnRate;
        }
    }
    if (physics) {
        Asura_Vector_3 xVelocity;
        physics->GetActorJumpVelocity(xVelocity);
        if (m_bTarget) {
            float fGravity = Asura_Physics_System::GetGravityScalar() * physics->GetGravityScale();
            float fDiscriminant =
                xVelocity.y * xVelocity.y + 2.0f * fGravity * (m_xTarget.y - owner->GetCurrentPosition()->y);
            if (fDiscriminant >= 0.0f) {
                float fTime = (AsuraPlatformSqrt(fDiscriminant) - xVelocity.y) / fGravity;
                if (fTime > Asura_Timers::GetGameTimeSlice()) {
                    xVelocity.x += ((m_xTarget.x - owner->GetCurrentPosition()->x) / fTime - xVelocity.x) *
                                   Asura_Timers::GetGameTimeSlice();
                    xVelocity.z += ((m_xTarget.z - owner->GetCurrentPosition()->z) / fTime - xVelocity.z) *
                                   Asura_Timers::GetGameTimeSlice();
                }
            }
        } else if (pxPlayer) {
            float fSpeed = AsuraPlatformSqrt(xVelocity.x * xVelocity.x + xVelocity.z * xVelocity.z);
            float fOrientY = pxPlayer->m_fOrientY;
            if (fSpeed) fOrientY = Asura_Maths::ArcTangent(xVelocity.x, xVelocity.z);
            float fControlSpeed = pxPlayer->m_fControlSpeed;
            if (xVelocity.y < 0.0f) fControlSpeed /= 1.0f - xVelocity.y;
            if (fControlSpeed) {
                float fStep = 0.0f;
                pxPlayer->ClampRotationSpeed(fOrientY, pxPlayer->m_fRequestedAirOrientY,
                                             fControlSpeed * Asura_Maths::DegToRad(fTurnRate), &fStep);
                fSpeed += fControlSpeed * (0.5f * Asura_Maths::ClampToRange((float)cos(fStep), -1.0f, 0.0f) *
                                           Asura_Timers::GetGameTimeSlice());
            }
            float fAngle = fOrientY;
            xVelocity.x = sin(fAngle);
            xVelocity.z = cos(fAngle);
            xVelocity.x *= fSpeed;
            xVelocity.z *= fSpeed;
        }
        physics->SetActorJumpVelocity(xVelocity);
    }
    if (Simp_Move::HasFinished()) {
        m_uAnimID = 23;
        m_bLoopAnim = true;
        m_fAnimDuration = -1.0f;
        StartAnim();
    }
    return Simp_Move::Update();
}

// A flung actor faces its horizontal jump velocity.
void Simp_Move_Flung::GetOrient(Asura_Matrix_3x3 &xOrient) const
{
    Simp_Move::GetOrient(xOrient);
    Simp_ClientEntity_Actor *owner = m_pxParentSystem->GetOwner();
    if (owner) {
        Asura_Physics_Object *physics = GetMoveOwnerPhysics(owner);
        if (physics) {
            Asura_Vector_3 xJumpVel;
            physics->GetActorJumpVelocity(xJumpVel);
            xJumpVel.y = 0.0f;
            if (xJumpVel.MagnitudeSquared() != 0.0f) Asura_Maths::OrientationFromDirection(xOrient, xJumpVel);
        }
    }
}

// A player whose jump velocity isn't falling ends the flight by steering against it. Otherwise the flight ends on
// landing (after 0.2s).
bool Simp_Move_Flung::HasFinished() const
{
    Simp_ClientEntity_Actor *owner = m_pxParentSystem->GetOwner();
    if (owner) {
        Asura_Physics_Object *physics = owner->m_pxDynamicObject;
        if (physics) {
            Simp_ClientEntity_Player *pxPlayer = static_cast<Simp_ClientEntity_Player *>(owner);
            if (pxPlayer->m_fControlSpeed && m_fLifetimeTimer > 0.2f) {
                Asura_Vector_3 velocity;
                physics->GetActorJumpVelocity(velocity);
                if (velocity.y >= 0.0f) {
                    velocity.y = 0.0f;
                    velocity.Normalise();
                    Asura_Vector_3 control = pxPlayer->m_xWorldspaceControlDir;
                    if (PSVECDotProduct((const Vec *)&velocity, (const Vec *)&control) < 0.0f) return true;
                }
            }
        } else {
            physics = Simp_ServerEntity_Actor::FindEntity(owner->Guid)->GetPhysicsObject();
        }
        if (physics) {
            bool grounded = physics->IsInContactWithFloor() || physics->IsSupported();
            if (grounded && m_fLifetimeTimer > 0.2f) return true;
        }
    }
    return false;
}

void Simp_Move_Flung::SendStartMsg()
{
    Asura_Message *pxMessage = Asura_Network::CreateMessage(32832, sizeof(Simp_Msg_Move_Flung_Start), 0, 0);
    if (pxMessage) {
        Simp_Msg_Move_Flung_Start *data = static_cast<Simp_Msg_Move_Flung_Start *>(pxMessage->m_pData);
        if (data) {
            data->m_uID = m_uHash;
            data->m_bFromPlayerSystem = true;
            data->m_bForceAbort = false;
            data->m_bTarget = m_bTarget;
            data->m_bCanStartFalling = !m_bUseOwnerOri;
            data->m_xTarget = m_xTarget;
            SendMoveStart(pxMessage, this);
        }
    }
}
