// Player jump, land and fall moves. Jump: impulse for the metric jump height, plus horizontal speed that covers the
// metric distance in the jump's duration. In-air jump: same, from wherever the player is. Land/fall store the jump's
// height and distance for the HUD.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Simp_Player_Jump_Moves.h"
#include "Simp_ClientEntity_Player.h"
#include "Simp_Movement_System.h"
#include "Asura_Chunk_Attractors.h"
#include "Asura_Physics_Object.h"
#include "Asura_Matrix_3x3.h"
#include "Asura_StreamValueViews.h"
#include "Asura_Euler_3_FromMatrix.h"
#include "Asura_Maths.h"
#include "Asura_PlatformSqrt.h"
#include "Asura_Timers.h"
#include "Asura_Sound_Event_System.h"
#include "Simp_ServerEntity_InteractionTrigger.h"
#include "Simp_Rumble_System.h"
#include "MSL_math.h"

static inline float Min(float fA, float fB)
{
    return fA < fB ? fA : fB;
}

// True if the move system is running the move with this hash.
static inline bool IsCurrentMove(const Simp_Move *pxCurrentMove, unsigned int uHash)
{
    return pxCurrentMove && pxCurrentMove->m_uHash == uHash;
}

Simp_Move_StartJump::Simp_Move_StartJump(Simp_Movement_System *pxParentSystem)
    : Simp_Move(pxParentSystem, 0x1b5b7f1a)
{
    m_fMaxHorizontalVelocity = 0.0f;
    m_fExpectedJumpTime = 0.0f;
    m_fJumpTimer = 0.0f;
    m_uAnimID = 16;
    m_bAlwaysCheckNextMoves = false;
    m_bUseOwnerOri = true;
    m_bPreventTarget = false;
    m_bPreventWeapon = false;
    m_bPreventFire = false;
}

// Jump when asked and allowed, unless already falling fast. Always jumps straight after jumping off an attractor.
bool Simp_Move_StartJump::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move::ShouldStart(pxStartMsg))
        return false;
    Simp_ClientEntity_Player *pxPlayer = static_cast<Simp_ClientEntity_Player *>(m_pxParentSystem->GetOwner());
    if (!IsCurrentMove(m_pxParentSystem->m_pxCurrentMove, 0xb11b70ef))    // "Simp_Move_Attractor_ExitJump"
    {
        if (!pxPlayer->m_bJumpRequested)
            return false;
        if (!pxPlayer->IsJumpPermitted())
            return false;
        if (pxPlayer->m_pxDynamicObject)
        {
            Asura_Vector_3 pxVel;
            pxPlayer->m_pxDynamicObject->GetActorJumpVelocity(pxVel);
            if (pxVel.y < -2.0f)
                return false;
        }
    }
    return true;
}

bool Simp_Move_StartJump::Start(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move::Start(pxStartMsg))
        return false;
    Asura_Physics_Object *pxPhysicsObject;
    Simp_ClientEntity_Player *pxPlayer = static_cast<Simp_ClientEntity_Player *>(m_pxParentSystem->GetOwner());
    pxPhysicsObject = pxPlayer->m_pxDynamicObject;
    if (!pxPhysicsObject)
        return false;
    const Simp_Player_Metrics *xMetrics = pxPlayer->GetMetrics();
    Asura_Vector_3 xVelocity;
    pxPlayer->GetCurrentVelocity(xVelocity);
    xVelocity.y = 0.0f;
    float fDistance = xMetrics->m_fStandingRunningJumpTransitionPoint;
    if (xVelocity.MagnitudeSquared() > fDistance * fDistance)
        fDistance = xMetrics->m_fJumpDistance;
    else
        fDistance = xMetrics->m_fStandingJumpAdjustment;
    pxPhysicsObject->ZeroMomentum();
    float fJumpVelocity = AsuraPlatformSqrt(2.0f * 30.0f * 1.05f * xMetrics->m_fJumpHeight);
    m_fExpectedJumpTime = (1.0f / 30.0f) * (2.0f * fJumpVelocity);
    m_fMaxHorizontalVelocity = fDistance / m_fExpectedJumpTime;
    pxPhysicsObject->ApplyImpulse(Asura_Vector_3(0.0f, -fJumpVelocity, 0.0f), true);
    pxPlayer->m_uJumpCount = 1;
    m_fJumpTimer = 0.0f;
    if (m_pxSoundEvent)
        Asura_Sound_Event_System::PlayEvent(m_pxSoundEvent, 0, pxPhysicsObject->GetPosition(), 1.0f);
    pxPlayer->m_fLastJumpHeight = 0.0f;
    pxPlayer->m_fLastJumpDistance = 0.0f;
    pxPlayer->m_xStartJumpPosition = *pxPhysicsObject->GetPosition();
    Simp_ServerEntity_InteractionTrigger::ClientTrigger(SIMP_INTERACTION_PLAYER_JUMP);
    return true;
}

// Requested air direction at the jump's horizontal speed (none while jumping up an attractor). Remembers the
// highest point.
void Simp_Move_StartJump::GetVelocity(Asura_Vector_3 &xVelocity) const
{
    Simp_ClientEntity_Player *pxPlayer = static_cast<Simp_ClientEntity_Player *>(m_pxParentSystem->GetOwner());
    if (pxPlayer)
    {
        if (pxPlayer->m_bJumpingUpAttractor)
        {
            xVelocity.Zero();
        }
        else
        {
            Asura_Vector_2 xRequestedAirVelocity = pxPlayer->m_xRequestedAirVel;
            xVelocity.x = xRequestedAirVelocity.x * m_fMaxHorizontalVelocity;
            xVelocity.y = 0.0f;
            xVelocity.z = xRequestedAirVelocity.y * m_fMaxHorizontalVelocity;
        }
        const Asura_Vector_3 *xPosition = pxPlayer->m_pxDynamicObject->GetPosition();
        float fHeight = pxPlayer->m_xStartJumpPosition.y - xPosition->y;
        if (fHeight > pxPlayer->m_fLastJumpHeight)
            pxPlayer->m_fLastJumpHeight = fHeight;
    }
}

// Once the player has left the floor, the next moves are checked every frame.
Simp_Move *Simp_Move_StartJump::Update()
{
    m_fJumpTimer += Asura_Timers::GetGameTimeSlice();
    if (!m_bAlwaysCheckNextMoves)
    {
        Simp_ClientEntity_Actor *pxOwner = m_pxParentSystem->GetOwner();
        if (pxOwner && pxOwner->m_pxDynamicObject && !IsConsideredOnFloorForJump(pxOwner->m_pxDynamicObject))
            m_bAlwaysCheckNextMoves = true;
    }
    return Simp_Move::Update();
}

// Done when an in-air jump is asked for early enough, or once the player falls below where the jump started.
bool Simp_Move_StartJump::HasFinished() const
{
    Simp_ClientEntity_Player *pxPlayer = static_cast<Simp_ClientEntity_Player *>(m_pxParentSystem->GetOwner());
    if (pxPlayer)
    {
        if (pxPlayer->m_bInAirJumpRequested && m_fJumpTimer <= 0.9f * m_fExpectedJumpTime)
            return true;
        const Asura_Vector_3 *pxPosition = pxPlayer->GetCurrentPosition();
        if (pxPosition->y > pxPlayer->m_xStartJumpPosition.y)
            return true;
    }
    return false;
}

bool Simp_Move_StartJump::IsKickAvailable() const
{
    return m_fJumpTimer >= 0.15f;
}

Simp_Move_Land::Simp_Move_Land(Simp_Movement_System *pxParentSystem) : Simp_Move(pxParentSystem, 0x0626bc21)
{
    m_bAlwaysCheckNextMoves = true;
    m_bUseOwnerOri = true;
    m_uAnimID = 18;
    m_bPreventTarget = false;
    m_bPreventWeapon = false;
    m_bPreventFire = false;
}

// Landing animation for the player's speed: still, moving or running.
static inline unsigned int GetLandAnimID(const Simp_ClientEntity_Player *pxPlayer)
{
    if (!pxPlayer)
        return 18;
    if (pxPlayer->m_fControlSpeed > 0.9f)
        return 20;
    if (pxPlayer->m_fControlSpeed > 0.0f)
        return 19;
    return 18;
}

// Land once the player is on the floor and not rising.
bool Simp_Move_Land::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move::ShouldStart(pxStartMsg))
        return false;
    Asura_Physics_Object *pxPhysicsObject = m_pxParentSystem->GetOwner()->m_pxDynamicObject;
    if (!pxPhysicsObject)
        return false;
    Asura_Vector_3 xJumpVelocity;
    pxPhysicsObject->GetActorJumpVelocity(xJumpVelocity);
    bool bLanded = false;
    if (xJumpVelocity.y >= -0.025f)
        bLanded = IsConsideredOnFloorForJump(pxPhysicsObject);
    if (!bLanded)
        return false;
    return true;
}

// Lands, ending the jump. Remembers the horizontal distance from the start.
bool Simp_Move_Land::Start(const Simp_Msg_Move_Start *pxStartMsg)
{
    m_uAnimID = GetLandAnimID(static_cast<Simp_ClientEntity_Player *>(m_pxParentSystem->GetOwner()));
    if (!Simp_Move::Start(pxStartMsg))
        return false;
    Simp_ClientEntity_Player *pxPlayer = static_cast<Simp_ClientEntity_Player *>(m_pxParentSystem->GetOwner());
    pxPlayer->m_uJumpCount = 0;
    pxPlayer->m_bAirbourneControlOverride = false;
    pxPlayer->m_bJumpingUpAttractor = false;
    Asura_Vector_3 xPosition = *pxPlayer->m_pxDynamicObject->GetPosition();
    xPosition.y = 0.0f;
    Asura_Vector_3 xStartPosition = pxPlayer->m_xStartJumpPosition;
    xStartPosition.y = 0.0f;
    xStartPosition -= xPosition;
    pxPlayer->m_fLastJumpDistance = xStartPosition.Magnitude();
    return true;
}

// Done when the speed calls for another landing animation, when a strafing player isn't landing still, or when the
// animation ends.
bool Simp_Move_Land::HasFinished() const
{
    Simp_ClientEntity_Player *pxPlayer = static_cast<Simp_ClientEntity_Player *>(m_pxParentSystem->GetOwner());
    if (m_uAnimID != GetLandAnimID(pxPlayer))
        return true;
    if (pxPlayer && pxPlayer->IsStrafing() && m_uAnimID != 18)
        return true;
    return Simp_Move::HasFinished();
}

Simp_Move_SmallFall::Simp_Move_SmallFall(Simp_Movement_System *pxParentSystem)
    : Simp_Move(pxParentSystem, 0x8ad4a49a)    // "Simp_Move_SmallFall"
{
    m_fFallingTimer = 0.0f;
    m_xInitialVelocity.Zero();
    m_bPreventTarget = false;
    m_bPreventWeapon = false;
    m_bPreventFire = false;
    m_bAlwaysCheckNextMoves = true;
}

// Small fall starts when the player walks off something low: not rising, off the floor, close above its shadow.
bool Simp_Move_SmallFall::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    Simp_ClientEntity_Player *pxPlayer = static_cast<Simp_ClientEntity_Player *>(m_pxParentSystem->GetOwner());
    if (pxPlayer)
    {
        pxPlayer->GetCurrentVelocity(m_xInitialVelocity);
        if (m_xInitialVelocity.y < 0.0f)
            return false;
        if (pxPlayer->m_pxDynamicObject && !IsConsideredOnFloorForJump(pxPlayer->m_pxDynamicObject))
        {
            float fGroundOffset;
            pxPlayer->GetShadowYPosition(&fGroundOffset, 0.0f);
            return !(fGroundOffset < 0.8f);
        }
    }
    return false;
}

bool Simp_Move_SmallFall::Start(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move::Start(pxStartMsg))
        return false;
    m_fFallingTimer = 0.0f;
    Simp_ClientEntity_Player *pxPlayer = static_cast<Simp_ClientEntity_Player *>(m_pxParentSystem->GetOwner());
    if (pxPlayer)
    {
        pxPlayer->GetCurrentVelocity(m_xInitialVelocity);
        Asura_Physics_Object *pxPhysicsObject = pxPlayer->m_pxDynamicObject;
        if (pxPhysicsObject)
            pxPhysicsObject->SetActorJumpVelocity(Asura_Vector_3(0.0f, 0.0f, 0.0f));
    }
    return true;
}

Simp_Move *Simp_Move_SmallFall::Update()
{
    m_fFallingTimer += Asura_Timers::GetGameTimeSlice();
    return Simp_Move::Update();
}

bool Simp_Move_SmallFall::HasFinished() const
{
    const Simp_Player_Metrics *xMetrics =
        static_cast<Simp_ClientEntity_Player *>(m_pxParentSystem->GetOwner())->GetMetrics();
    return m_fFallingTimer > xMetrics->m_fIgnoreFallTimeThreshold;
}

// Starting velocity, slowed towards the metric multiplier over the metric time.
void Simp_Move_SmallFall::GetVelocity(Asura_Vector_3 &xVelocity) const
{
    const Simp_Player_Metrics *xMetrics =
        static_cast<Simp_ClientEntity_Player *>(m_pxParentSystem->GetOwner())->GetMetrics();
    float fMultiplier = xMetrics->m_fSmallFallHorzVelMultiplier;
    float fFraction = Min(m_fFallingTimer * (1.0f / xMetrics->m_fSmallFallHorzVelReduceTime), 1.0f);
    xVelocity = m_xInitialVelocity * (fMultiplier + (1.0f - fMultiplier) * (1.0f - fFraction));
}

Simp_Move_Falling::Simp_Move_Falling(Simp_Movement_System *pxParentSystem)
    : Simp_Move(pxParentSystem, 0x98226c91)
{
    m_fFallingTimer = 0.0f;
    m_fEulerY = 0.0f;
    m_uAnimID = 23;
    m_xCurrentVelocity.Zero();
    m_bAlwaysCheckNextMoves = true;
    m_bLoopAnim = true;
    m_bPreventTarget = false;
    m_bPreventWeapon = false;
    m_bPreventFire = false;
}

// Fall when off the floor, unless an in-air jump is asked for, once the current move has finished.
bool Simp_Move_Falling::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    Simp_ClientEntity_Player *pxPlayer = static_cast<Simp_ClientEntity_Player *>(m_pxParentSystem->GetOwner());
    if (pxPlayer)
    {
        if (pxPlayer->m_bInAirJumpRequested)
            return false;
        if (pxPlayer->m_pxDynamicObject && !IsConsideredOnFloorForJump(pxPlayer->m_pxDynamicObject))
        {
            if (m_pxParentSystem->m_pxCurrentMove && !m_pxParentSystem->m_pxCurrentMove->HasFinished())
                return false;
            return Simp_Move::ShouldStart(pxStartMsg);
        }
    }
    return false;
}

// Falls keeping the player's heading and horizontal velocity (capped at the fall adjustment), with no horizontal
// jump velocity.
bool Simp_Move_Falling::Start(const Simp_Msg_Move_Start *pxStartMsg)
{
    m_uAnimID = 23;
    if (!Simp_Move::Start(pxStartMsg))
        return false;
    Asura_Physics_Object *pxPhysicsObject;
    Simp_ClientEntity_Player *pxPlayer = static_cast<Simp_ClientEntity_Player *>(m_pxParentSystem->GetOwner());
    if (pxPlayer)
    {
        m_fEulerY = pxPlayer->m_fOrientY;
        pxPlayer->GetCurrentVelocity(m_xCurrentVelocity);
        m_xCurrentVelocity.y = 0.0f;
        const Simp_Player_Metrics *xMetrics = pxPlayer->GetMetrics();
        if (m_xCurrentVelocity.MagnitudeSquared() > xMetrics->m_fFallAdjustment * xMetrics->m_fFallAdjustment)
        {
            m_xCurrentVelocity.Normalise();
            m_xCurrentVelocity *= xMetrics->m_fFallAdjustment;
        }
        pxPhysicsObject = pxPlayer->m_pxDynamicObject;
        if (pxPhysicsObject)
        {
            Asura_Vector_3 xJumpVelocity;
            pxPhysicsObject->GetActorJumpVelocity(xJumpVelocity);
            xJumpVelocity.z = 0.0f;
            xJumpVelocity.x = 0.0f;
            pxPhysicsObject->SetActorJumpVelocity(xJumpVelocity);
        }
    }
    m_fFallingTimer = 0.0f;
    m_bPreventWeapon = false;
    return true;
}

// Caps the fall speed, turns towards the requested heading and steers with the air controls.
Simp_Move *Simp_Move_Falling::Update()
{
    Asura_Physics_Object *pxPhysicsObject;
    Simp_ClientEntity_Player *pxPlayer = static_cast<Simp_ClientEntity_Player *>(m_pxParentSystem->GetOwner());
    if (pxPlayer)
    {
        const Simp_Player_Metrics *xMetrics = pxPlayer->GetMetrics();
        pxPhysicsObject = pxPlayer->m_pxDynamicObject;
        if (pxPhysicsObject)
        {
            Asura_Vector_3 xVelocity;
            pxPhysicsObject->GetActorJumpVelocity(xVelocity);
            xVelocity.y = Min(xVelocity.y, xMetrics->m_fMaximumFallSpeed);
            pxPhysicsObject->SetActorJumpVelocity(xVelocity);
        }
        if (pxPlayer->m_bJumpingUpAttractor)
        {
            m_xCurrentVelocity.Zero();
        }
        else
        {
            pxPlayer->ClampRotationSpeed(m_fEulerY, pxPlayer->m_fRequestedAirOrientY,
                                         Asura_Maths::DegToRad(xMetrics->m_fFallTurnRate), 0);
            Asura_Vector_2 xRequestedAirVelocity = pxPlayer->m_xRequestedAirVel;
            if (xRequestedAirVelocity.MagnitudeSquared() > 0.001f)
            {
                m_xCurrentVelocity.x = xRequestedAirVelocity.x;
                m_xCurrentVelocity.y = 0.0f;
                m_xCurrentVelocity.z = xRequestedAirVelocity.y;
                m_xCurrentVelocity *= xMetrics->m_fFallAdjustment;
            }
        }
    }
    m_fFallingTimer += Asura_Timers::GetGameTimeSlice();
    return Simp_Move::Update();
}

void Simp_Move_Falling::GetVelocity(Asura_Vector_3 &xVelocity) const
{
    xVelocity = m_xCurrentVelocity;
}

void Simp_Move_Falling::GetOrient(Asura_Matrix_3x3 &xOrient) const
{
    Asura_Euler_3(0.0f, m_fEulerY, 0.0f).ToMatrix(xOrient);
}

// A long enough fall rumbles when it ends in a landing (or in nothing).
void Simp_Move_Falling::RumbleOnImpact()
{
    if (m_fFallingTimer <= 0.5f)
        return;
    Simp_Move *pxNextMove = GetNextMove();
    if (!pxNextMove || pxNextMove->m_uHash == 0x0626bc21)
    {
        if (m_pxParentSystem)
            Simp_Rumble_System::PlayRumble(SIMP_RUMBLE_EFFECT_HUD_HEAVY_HIT, m_pxParentSystem->GetOwnerGuid());
    }
}

void Simp_Move_Falling::Abort()
{
    RumbleOnImpact();
    Simp_Move::Abort();
}

void Simp_Move_Falling::Finish()
{
    RumbleOnImpact();
    Simp_Move::Finish();
}

Simp_Move_InAirJump::Simp_Move_InAirJump(Simp_Movement_System *pxParentSystem)
    : Simp_Move(pxParentSystem, 0xd1f04f3d)
{
    m_fMaxHorizontalVelocity = 0.0f;
    m_uAnimID = 21;
    m_bAlwaysCheckNextMoves = true;
    m_bUseOwnerOri = true;
    m_bPreventTarget = false;
    m_bPreventWeapon = false;
    m_bPreventFire = false;
    m_fJumpTimer = 0.0f;
}

// Jump again when asked, once the current move has finished, while still above where the first jump started.
bool Simp_Move_InAirJump::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move::ShouldStart(pxStartMsg))
        return false;
    Simp_ClientEntity_Player *pxPlayer = static_cast<Simp_ClientEntity_Player *>(m_pxParentSystem->GetOwner());
    if (!pxPlayer->m_bInAirJumpRequested)
        return false;
    if (m_pxParentSystem->IsMoveInProgress() && !m_pxParentSystem->m_pxCurrentMove->HasFinished())
        return false;
    if (pxPlayer->m_xStartJumpPosition.y < pxPlayer->GetCurrentPosition()->y)
        return false;
    return true;
}

// Impulse reaches the double-jump height. Horizontal speed covers the double-jump distance in the time it takes to
// rise and fall back to the first jump's start height.
bool Simp_Move_InAirJump::Start(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move::Start(pxStartMsg))
        return false;
    Asura_Physics_Object *pxPhysicsObject;
    Simp_ClientEntity_Player *pxPlayer = static_cast<Simp_ClientEntity_Player *>(m_pxParentSystem->GetOwner());
    pxPhysicsObject = pxPlayer->m_pxDynamicObject;
    if (!pxPhysicsObject)
        return false;
    const Simp_Player_Metrics *xMetrics = pxPlayer->GetMetrics();
    pxPhysicsObject->ZeroMomentum();
    float fJumpVelocity = AsuraPlatformSqrt(2.0f * 30.0f * 1.05f * xMetrics->m_fDoubleJumpHeight);
    float fRiseTime = (1.0f / 30.0f) * (2.0f * fJumpVelocity);
    float fDrop = pxPlayer->m_xStartJumpPosition.y - pxPhysicsObject->GetPosition()->y;
    float fLandVelocity = AsuraPlatformSqrt(2.0f * 30.0f * fDrop + fJumpVelocity * fJumpVelocity);
    m_fMaxHorizontalVelocity =
        xMetrics->m_fDoubleJumpDistance / (fRiseTime + (1.0f / 30.0f) * (fLandVelocity - fJumpVelocity));
    pxPhysicsObject->ApplyImpulse(Asura_Vector_3(0.0f, -fJumpVelocity, 0.0f), true);
    pxPlayer->m_uJumpCount = 2;
    if (m_pxSoundEvent)
        Asura_Sound_Event_System::PlayEvent(m_pxSoundEvent, 0, pxPhysicsObject->GetPosition(), 1.0f);
    m_fJumpTimer = 0.0f;
    pxPlayer->m_fLastInAirJumpHeight = 0.0f;
    pxPlayer->m_fLastInAirJumpDistance = 0.0f;
    pxPlayer->m_xStartInAirJumpPosition = *pxPhysicsObject->GetPosition();
    Simp_ServerEntity_InteractionTrigger::ClientTrigger(SIMP_INTERACTION_PLAYER_DOUBLEJUMP);
    return true;
}

void Simp_Move_InAirJump::GetVelocity(Asura_Vector_3 &xVelocity) const
{
    Simp_ClientEntity_Player *pxPlayer = static_cast<Simp_ClientEntity_Player *>(m_pxParentSystem->GetOwner());
    if (pxPlayer)
    {
        if (pxPlayer->m_bJumpingUpAttractor)
        {
            xVelocity.Zero();
        }
        else
        {
            Asura_Vector_2 xRequestedAirVelocity = pxPlayer->m_xRequestedAirVel;
            xVelocity.x = xRequestedAirVelocity.x * m_fMaxHorizontalVelocity;
            xVelocity.y = 0.0f;
            xVelocity.z = xRequestedAirVelocity.y * m_fMaxHorizontalVelocity;
        }
        Asura_Vector_3 xPosition = *pxPlayer->m_pxDynamicObject->GetPosition();
        float fHeight = pxPlayer->m_xStartInAirJumpPosition.y - xPosition.y;
        if (fHeight > pxPlayer->m_fLastInAirJumpHeight)
            pxPlayer->m_fLastInAirJumpHeight = fHeight;
    }
}

Simp_Move *Simp_Move_InAirJump::Update()
{
    m_fJumpTimer += Asura_Timers::GetGameTimeSlice();
    return Simp_Move::Update();
}

// Remembers the horizontal distance of the in-air jump.
void Simp_Move_InAirJump::Finish()
{
    Simp_ClientEntity_Player *pxPlayer = static_cast<Simp_ClientEntity_Player *>(m_pxParentSystem->GetOwner());
    if (pxPlayer)
    {
        Asura_Vector_3 xPosition = *pxPlayer->m_pxDynamicObject->GetPosition();
        xPosition.y = 0.0f;
        Asura_Vector_3 xStartInAirPosition = pxPlayer->m_xStartInAirJumpPosition;
        xStartInAirPosition.y = 0.0f;
        xStartInAirPosition -= xPosition;
        pxPlayer->m_fLastInAirJumpDistance = xStartInAirPosition.Magnitude();
    }
    Simp_Move::Finish();
}

bool Simp_Move_InAirJump::HasFinished() const
{
    Simp_ClientEntity_Player *pxPlayer = static_cast<Simp_ClientEntity_Player *>(m_pxParentSystem->GetOwner());
    if (pxPlayer)
    {
        const Asura_Vector_3 *pxPosition = pxPlayer->GetCurrentPosition();
        if (pxPosition->y > pxPlayer->m_xStartJumpPosition.y)
            return true;
    }
    return false;
}

bool Simp_Move_InAirJump::IsKickAvailable() const
{
    return m_fJumpTimer >= 0.1f;
}

Simp_Move_Attractor_ExitJump::Simp_Move_Attractor_ExitJump(Simp_Movement_System *pxParentSystem)
    : Simp_Move(pxParentSystem, 0xb11b70ef)    // "Simp_Move_Attractor_ExitJump"
{
    m_bIgnoreGravity = true;
    m_bResetPosing = true;
}

// Jumping off an attractor. Pushing up jumps up over the attractor's top (if the attractor move allows it and the
// player is close enough). Otherwise the player jumps away, facing the way they already face.
bool Simp_Move_Attractor_ExitJump::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move::ShouldStart(pxStartMsg))
        return false;
    Simp_ClientEntity_Player *pxPlayer = static_cast<Simp_ClientEntity_Player *>(m_pxParentSystem->GetOwner());
    if (!pxPlayer)
        return false;
    if (!pxPlayer->m_bJumpRequested)
        return false;
    Asura_Vector_2 xInput;
    xInput = pxPlayer->m_xMovementStickDirection;
    bool bJumpingUp = xInput.y >= 0.9f;
    Asura_Euler_3 xHeading;
    xHeading.FromMatrix(*pxPlayer->GetCurrentOrientation());
    float fHeading = xHeading.y;
    Asura_Vector_2 xDirection;
    xDirection.x = sinf(fHeading);
    xDirection.y = cosf(fHeading);
    if (!bJumpingUp)
    {
        xDirection.x = -xDirection.x;
        xDirection.y = -xDirection.y;
    }
    else
    {
        Simp_Move_Attractor *pxCurrentMove = static_cast<Simp_Move_Attractor *>(m_pxParentSystem->m_pxCurrentMove);
        if (pxCurrentMove)
        {
            if (!pxCurrentMove->CanJumpExitUp())
            {
                bJumpingUp = false;
            }
            else
            {
                const Asura_Attractor_Compiled *pxAttractor = pxCurrentMove->GetAttractor();
                if (pxAttractor)
                {
                    const Asura_Vector_3 *xPos = pxPlayer->GetCurrentPosition();
                    bJumpingUp = xPos->y - Min(pxAttractor->m_axNodes[0].m_xPosition.y,
                                              pxAttractor->m_axNodes[1].m_xPosition.y) > 1.9f;
                }
            }
        }
    }
    pxPlayer->SetAirbourneControlOverride(xDirection, bJumpingUp);
    pxPlayer->m_fControlOrientY = xHeading.y;
    return true;
}
