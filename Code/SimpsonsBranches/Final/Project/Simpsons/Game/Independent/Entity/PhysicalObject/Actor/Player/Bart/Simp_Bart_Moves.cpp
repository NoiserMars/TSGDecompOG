// Bartman moves. Cape glide: slower fall, steering and turning, a movement query checks the way ahead is clear; can
// catch updrafts. Bart Wings flight: carries him forward, stick tilts him; boost = short speed-up with a trail
// effect; flak hits slow him down.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"

// Engine-file static; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Simp_Bart_Moves.h"
#include "Simp_ClientEntity_Bart.h"
#include "Simp_Movement_System.h"
#include "Simp_PlayerUpgrades.h"
#include "Simp_Physics.h"
#include "Asura_Physics_Object.h"
#include "Asura_Physics_MovementQuery.h"
#include "Asura_Collision_Object.h"
#include "Asura_OBB.h"
#include "Asura_Matrix_3x3.h"
#include "Asura_StreamValueViews.h"
#include "Asura_Maths.h"
#include "Asura_Timers.h"
#include "Asura_Sound_Event_System.h"
#include "Asura_PFX_Effect.h"
#include "Asura_Animation.h"
#include "Asura_Hash.h"
#include "MSL_math.h"

inline Asura_AMatrix3x3::Asura_AMatrix3x3(const Asura_Matrix_3x3 &xMatrix)
{
    FromMat3(xMatrix);
}

// Cape glide turning speeds at upgrade levels 1 and 2.
static float dbg_fTurningSpeed1 = Asura_Maths::DegToRad(458.0f);
static float dbg_fTurningSpeed2 = Asura_Maths::DegToRad(860.0f);
// Trail effect for the wings boost.
static const unsigned int uBOOST_PFX_TEMPLATE = Asura_GetHashID("bwings_speed_boost_01_E");

Asura_Sound_Event *Simp_Bart_Move_Glide::s_pxBartmanGlideSoundLoop;
Asura_Sound_Event *Simp_Bart_Move_Wings::s_pxBartmanGlideSoundLoop;
Asura_Sound_Event *Simp_Bart_Move_Wings::s_pxBartWingsBoostSound;
float Simp_Bart_Move_Wings::s_fStaticSpeedBoost;

// Camera pitch bias while gliding.
static float dbg_fBartCapeCameraPitchBias = Asura_Maths::DegToRad(-22.0f);

Simp_Bart_Move_Glide::Simp_Bart_Move_Glide(Simp_Movement_System *pxParentSystem)
    : Simp_Move(pxParentSystem, 0xbe6f402f), m_iBartmanGlideSoundLoopHandle(-1), m_fForwardSpeed(0.0f),    // "Simp_Bart_Move_Glide"
      m_fPreviousVerticalSpeed(0.0f), m_fOrientY(0.0f)
{
    m_uAnimID = 192;
    m_bLoopAnim = false;
    m_bMirrorAnim = false;
    m_bAlwaysCheckNextMoves = true;
    m_bUseOwnerOri = false;
    m_fAnimTweenInDuration = 0.05f;
    s_pxBartmanGlideSoundLoop = (Asura_Sound_Event *)Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x88591f96, false);    // "code_bartman_glide_loop"
}

// Needs Bartman unlocked and Bart falling. Outside a jump or a small fall, Bart is told he may glide. The glide
// starts when he asks for it.
bool Simp_Bart_Move_Glide::ShouldStart(const Simp_Msg_Move_Start *pxMsg)
{
    if (!Simp_PlayerUpgrades::m_xFlags.m_bBartmanPermitted)
        return false;
    if (!Simp_Move::ShouldStart(pxMsg))
        return false;
    Simp_ClientEntity_Bart *pxBart = static_cast<Simp_ClientEntity_Bart *>(m_pxParentSystem->GetOwner());
    if (!pxBart)
        return false;
    if (!pxBart->m_pxDynamicObject)
        return false;
    Asura_Vector_3 xLinVelocity;
    pxBart->m_pxDynamicObject->GetActorJumpVelocity(xLinVelocity);
    if (xLinVelocity.y < 0.1f)
        return false;
    if (pxBart->m_pxMovementSystem && pxBart->m_pxMovementSystem->m_pxCurrentMove)
    {
        unsigned int uHash = pxBart->m_pxMovementSystem->m_pxCurrentMove->m_uHash;
        if (uHash != 0x1b5b7f1a && uHash != 0x0626bc21 && uHash != 0x8ad4a49a)    // "Simp_Move_SmallFall"
            pxBart->SetCanGlide(true);
    }
    return pxBart->m_bGlideRequested;
}

// Forward speed = horizontal part of the jump velocity; fall rate from the upgrade level. Starts the glide anim, the
// cape and the glide sounds.
bool Simp_Bart_Move_Glide::Start(const Simp_Msg_Move_Start *pxMsg)
{
    Asura_Physics_Object *pxPhysicsObject;
    Simp_ClientEntity_Bart *pxBart = static_cast<Simp_ClientEntity_Bart *>(m_pxParentSystem->GetOwner());
    if (pxBart)
    {
        pxPhysicsObject = pxBart->m_pxDynamicObject;
        bool bLevel1 = Simp_PlayerUpgrades::m_uBartGlideLevel <= 1;
        if (pxPhysicsObject)
        {
            Asura_Vector_3 xLinVelocity;
            Asura_Vector_3 xJumpVelocity;
            pxBart->GetCurrentVelocity(xLinVelocity);
            pxPhysicsObject->GetActorJumpVelocity(xJumpVelocity);
            xLinVelocity -= xJumpVelocity;
            pxPhysicsObject->ApplyImpulse(xLinVelocity, true);
            xLinVelocity.y = 0.0f;
            m_fForwardSpeed = xLinVelocity.Magnitude();
            float fFallRate = bLevel1 ? 0.3f : 0.2f;
            pxPhysicsObject->SetGravityScale(3.0f * fFallRate);
        }
        m_bMirrorAnim = false;
        m_bLoopAnim = false;
        m_bGrabbing = true;
        ChangeAnim(bLevel1 ? 194 : 189);
        m_fOrientY = pxBart->m_fOrientY;
        pxBart->SetAllowUseV2Cape(true);
        pxBart->RequestBartman();
        const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xba9d845f, false);    // "code_bart_cape_on"
        if (pxEvent)
            Asura_Sound_Event_System::PlayEvent(pxEvent, 0, pxBart->GetCurrentPosition(), 1.0f);
        Asura_Sound_Event_System::PlayEvent(s_pxBartmanGlideSoundLoop, &m_iBartmanGlideSoundLoopHandle,
                                            pxBart->GetCurrentPosition(), 1.0f);
        pxBart->m_fCameraPitchBias = dbg_fBartCapeCameraPitchBias;
    }
    return Simp_Move::Start(pxMsg);
}

Simp_Move *Simp_Bart_Move_Glide::Update()
{
    Asura_Physics_Object *pxPhysicsObject;
    Simp_ClientEntity_Bart *pxBart = static_cast<Simp_ClientEntity_Bart *>(m_pxParentSystem->GetOwner());
    if (pxBart)
    {
        pxPhysicsObject = pxBart->m_pxDynamicObject;
        if (pxPhysicsObject)
        {
            bool bLevel1 = Simp_PlayerUpgrades::m_uBartGlideLevel <= 1;
            float fFallRate = bLevel1 ? 0.3f : 0.2f;
            float fTurningSpeed = bLevel1 ? dbg_fTurningSpeed1 : dbg_fTurningSpeed2;
            float fForwardTravelSpeed = bLevel1 ? 5.0f : 8.0f;

            Asura_Vector_3 xJumpVelocity;
            pxPhysicsObject->GetActorJumpVelocity(xJumpVelocity);
            Asura_Vector_3 xLinVelocity = xJumpVelocity;

            float fMaximumFallSpeed = fFallRate * pxBart->GetMetrics()->m_fMaximumFallSpeed + pxBart->m_fMaxCapeFallSpeed;
            xLinVelocity.y = Asura_Maths::Min(xLinVelocity.y, fMaximumFallSpeed);

            // Catching an updraft.
            if (m_fPreviousVerticalSpeed >= 0.0f && xLinVelocity.y < 0.0f)
            {
                const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x1d6df24b, false);    // "char_bart_cape_catch_updraft"
                if (pxEvent)
                    Asura_Sound_Event_System::PlayEvent(pxEvent, 0, pxBart->GetCurrentPosition(), 1.0f);
            }

            Asura_Vector_2 xCurrentHorizontal;
            Asura_Vector_3 xStickInput;
            pxBart->GetInputMovement(&xStickInput, 0, 0);
            Asura_Vector_2 xHorizontalStickInput(xStickInput.x, xStickInput.z);
            float fOrientY = m_fOrientY;
            xCurrentHorizontal.x = sinf(fOrientY);
            xCurrentHorizontal.y = cosf(fOrientY);

            float fAcceleration = fForwardTravelSpeed * (xHorizontalStickInput.x * xCurrentHorizontal.x +
                                                         xHorizontalStickInput.y * xCurrentHorizontal.y);
            m_fForwardSpeed = Asura_Maths::ClampToRange(m_fForwardSpeed + fAcceleration * Asura_Timers::GetGameTimeSlice(),
                                                        -fForwardTravelSpeed, fForwardTravelSpeed);

            float fOrientDiff = 0.0f;
            if (pxBart->m_fControlSpeed != 0.0f)
                pxBart->ClampRotationSpeed(m_fOrientY, pxBart->m_fRequestedAirOrientY, fTurningSpeed, &fOrientDiff);

            // Stop when something is in the way.
            if (xLinVelocity.y > 0.0f)
            {
                Asura_Vector_3 xDesiredVelocity;
                GetVelocity(xDesiredVelocity);
                Asura_Matrix_3x3 xOrient;
                GetOrient(xOrient);
                xDesiredVelocity.y = xLinVelocity.y;
                xDesiredVelocity *= Asura_Timers::GetGameTimeSlice();
                Asura_OBB xOBB(pxPhysicsObject->GetCollisionObject()->GetBoundingBox(), Asura_AMatrix3x3(xOrient));
                Asura_Physics_MovementQuery xQuery(
                    Asura_AVector3(*pxBart->GetCurrentPosition()), Asura_AVector3(xDesiredVelocity), xOBB,
                    Asura_Physics_MovementQuery::ASURA_PMQCP_SPHERESTACK, Simp_Physics::GetDefaultFlagsOfPolysToIgnore(),
                    false, true, true, true, true, true, 0xFFFFFFFF, 0xFFFFFFFF);
                xQuery.SetHandleToIgnore(pxPhysicsObject->GetHandle());
                Asura_Physics_MovementQuery_Results xResults(xQuery);
                if (xResults.GetAllowedDisplacement().m_fY <= 0.0f)
                    m_fForwardSpeed = 0.0f;
            }

            xLinVelocity.x = 0.0f;
            xLinVelocity.z = 0.0f;
            m_fPreviousVerticalSpeed = xLinVelocity.y;
            pxPhysicsObject->SetActorJumpVelocity(xLinVelocity);

            m_bMirrorAnim = false;
            if (m_bGrabbing)
                CheckForGrabComplete();
            if (!m_bGrabbing)
            {
                m_bLoopAnim = true;
                if (pxBart->m_fMaxCapeFallSpeed < -0.01f)
                    ChangeAnim(bLevel1 ? 196 : 191);
                else if (fOrientDiff < -0.02f)
                    ChangeAnim(bLevel1 ? 193 : 188);
                else if (fOrientDiff > 0.02f)
                {
                    m_bMirrorAnim = true;
                    ChangeAnim(bLevel1 ? 193 : 188);
                }
                else
                    ChangeAnim(bLevel1 ? 192 : 187);
            }

            if (m_iBartmanGlideSoundLoopHandle != -1)
                Asura_Sound_Event_System::UpdatePosition(m_iBartmanGlideSoundLoopHandle, *pxBart->GetCurrentPosition());
        }
        pxBart->RequestBartman();
    }
    return Simp_Move::Update();
}

// Forward at the glide speed, along the glide heading.
void Simp_Bart_Move_Glide::GetVelocity(Asura_Vector_3 &xVelocity) const
{
    float fOrientY = m_fOrientY;
    xVelocity.x = sinf(fOrientY);
    xVelocity.z = cosf(fOrientY);
    xVelocity.y = 0.0f;
    xVelocity *= m_fForwardSpeed;
}

void Simp_Bart_Move_Glide::GetOrient(Asura_Matrix_3x3 &xOrient) const
{
    Asura_Euler_3 xEuler(0.0f, m_fOrientY, 0.0f);
    xEuler.ToMatrix(xOrient);
}

// Glide's over once Bart stops asking to glide.
bool Simp_Bart_Move_Glide::HasFinished() const
{
    Simp_ClientEntity_Bart *pxBart = static_cast<Simp_ClientEntity_Bart *>(m_pxParentSystem->GetOwner());
    if (pxBart == 0)
        return true;
    bool bFinished = !pxBart->m_bGlideRequested;
    return bFinished;
}

// Puts the cape away, stops the glide sound, plays the release animation and restores Bart's gravity.
void Simp_Bart_Move_Glide::Finish()
{
    Simp_ClientEntity_Bart *pxBart = static_cast<Simp_ClientEntity_Bart *>(m_pxParentSystem->GetOwner());
    if (pxBart)
    {
        pxBart->SetAllowUseV2Cape(false);
        pxBart->m_fCameraPitchBias = 0.0f;
        Asura_Sound_Event_System::Stop(m_iBartmanGlideSoundLoopHandle);
        PlayReleaseAnim();
        if (pxBart->m_pxDynamicObject)
            pxBart->m_pxDynamicObject->SetGravityScale(3.0f);
        Simp_Move::Finish();
    }
}

void Simp_Bart_Move_Glide::Abort()
{
    Simp_ClientEntity_Bart *pxBart = static_cast<Simp_ClientEntity_Bart *>(m_pxParentSystem->GetOwner());
    if (pxBart)
    {
        pxBart->SetAllowUseV2Cape(false);
        pxBart->m_fCameraPitchBias = 0.0f;
        Asura_Sound_Event_System::Stop(m_iBartmanGlideSoundLoopHandle);
        PlayReleaseAnim();
        if (pxBart->m_pxDynamicObject)
            pxBart->m_pxDynamicObject->SetGravityScale(3.0f);
        Simp_Move::Abort();
    }
}

void Simp_Bart_Move_Glide::PlayReleaseAnim()
{
    bool bLevel1 = Simp_PlayerUpgrades::m_uBartGlideLevel <= 1;
    m_bMirrorAnim = false;
    m_bLoopAnim = false;
    ChangeAnim(bLevel1 ? 195 : 190);
}

void Simp_Bart_Move_Glide::CheckForGrabComplete()
{
    m_bGrabbing = false;
    const unsigned int &uHash = m_uControllerAnimationHash;
    if (m_uControllerAnimationHash)
    {
        Simp_ClientEntity_Actor *pxOwner = m_pxParentSystem->GetOwner();
        if (pxOwner)
        {
            Asura_Animation *pxAnimation = pxOwner->m_xShapeInstance.m_pxAnimation;
            if (pxAnimation)
            {
                Asura_AnimationController_Animation *pxController =
                    pxAnimation->GetControllerAnimationFromHash(uHash);
                if (pxController)
                {
                    if (pxController->IsFinished())
                        return;
                    m_bGrabbing = true;
                }
            }
        }
    }
}

Simp_Bart_Move_Wings::Simp_Bart_Move_Wings(Simp_Movement_System *pxParentSystem)
    : Simp_Move(pxParentSystem, 0xbf4f6e52), m_iBartmanGlideSoundLoopHandle(-1), m_iBoostSoundHandle(-1),    // "Simp_Bart_Move_Wings"
      m_fForwardSpeed(0.0f), m_fInitialOrientY(0.0f), m_fPitch(0.0f), m_fYaw(0.0f), m_fSpeedBoostTimer(0.0f),
      m_fSpeedBoostInterval(0.0f), m_uBoostPfx(0), m_fBoostPfxTimer(0.0f)
{
    m_uAnimID = 187;
    m_bLoopAnim = true;
    m_bMirrorAnim = false;
    m_bUseOwnerOri = false;
    m_bUpdateControlDataFromVelocity = false;
    m_fAnimTweenInDuration = 0.05f;
    s_pxBartmanGlideSoundLoop = (Asura_Sound_Event *)Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x88591f96, false);    // "code_bartman_glide_loop"
    s_pxBartWingsBoostSound = (Asura_Sound_Event *)Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x0271490b, false);    // "bartwings_boost"
}

bool Simp_Bart_Move_Wings::ShouldStart(const Simp_Msg_Move_Start *pxMsg)
{
    return true;
}

// Bart flies without gravity at the base speed along his heading. The wings appear and the glide sound starts.
bool Simp_Bart_Move_Wings::Start(const Simp_Msg_Move_Start *pxMsg)
{
    Simp_ClientEntity_Bart *pxBart = static_cast<Simp_ClientEntity_Bart *>(m_pxParentSystem->GetOwner());
    if (pxBart)
    {
        if (pxBart->m_pxDynamicObject)
            pxBart->m_pxDynamicObject->SetGravityScale(0.0f);
        m_fForwardSpeed = 15.0f;
        m_bMirrorAnim = false;
        m_fInitialOrientY = pxBart->m_fOrientY;
        m_fPitch = 0.0f;
        m_fYaw = 0.0f;
        pxBart->SetAllowUseV2Cape(true);
        pxBart->RequestBartman();
        pxBart->m_bLockCameraBehind = true;
        Asura_Sound_Event_System::PlayEvent(s_pxBartmanGlideSoundLoop, &m_iBartmanGlideSoundLoopHandle,
                                            pxBart->GetCurrentPosition(), 1.0f);
    }
    return Simp_Move::Start(pxMsg);
}

Simp_Move *Simp_Bart_Move_Wings::Update()
{
    Asura_PFX_Entity_Effect *pxEffect;
    Simp_ClientEntity_Bart *pxBart = static_cast<Simp_ClientEntity_Bart *>(m_pxParentSystem->GetOwner());
    if (pxBart)
    {
        if (pxBart->m_pxDynamicObject)
        {
            pxBart->m_pxDynamicObject->SetActorJumpVelocity(Asura_Maths::ZeroVector3);

            // A flak hit stops any boost.
            if (pxBart->m_fFlakHitTimer > 0.0f)
            {
                m_fForwardSpeed = 15.0f;
                if (m_uBoostPfx)
                    Asura_PFX_System::s_xHandler.StopEntityEffect(m_uBoostPfx, false);
                if (m_iBoostSoundHandle != -1)
                    Asura_Sound_Event_System::Stop(m_iBoostSoundHandle);
                if (pxBart->m_fFlakHitTimer > 1.0f)
                {
                    m_bUpdateControlDataFromVelocity = false;
                    ChangeAnim(202);
                }
                else if (pxBart->m_fFlakHitTimer < 0.5f)
                {
                    m_bUpdateControlDataFromVelocity = true;
                    ChangeAnim(202);
                }
                else
                    ChangeAnim(203);
            }
            else
                m_bLoopAnim = true;

            s_fStaticSpeedBoost = m_fSpeedBoostInterval;

            if (m_fSpeedBoostTimer > 0.0f)
            {
                if (m_iBoostSoundHandle != -1)
                    Asura_Sound_Event_System::UpdatePosition(m_iBoostSoundHandle, *pxBart->GetCurrentPosition());
                m_fSpeedBoostTimer -= Asura_Timers::GetGameTimeSlice();
                if (m_fSpeedBoostTimer < 0.0f)
                    m_fSpeedBoostTimer = 0.0f;
            }

            if (m_fSpeedBoostInterval > 0.0f)
            {
                m_fSpeedBoostInterval -= Asura_Timers::GetGameTimeSlice();
                if (m_fSpeedBoostInterval < 0.0f)
                    m_fSpeedBoostInterval = 0.0f;
            }

            if (m_fBoostPfxTimer > 0.0f)
            {
                m_fBoostPfxTimer -= Asura_Timers::GetGameTimeSlice();
                if (m_fBoostPfxTimer <= 0.0f)
                {
                    m_fBoostPfxTimer = 0.0f;
                    if (m_uBoostPfx)
                    {
                        pxEffect = (Asura_PFX_Entity_Effect *)Asura_PFX_System::s_xHandler.GetEffect(m_uBoostPfx);
                        if (pxEffect)
                        {
                            pxEffect->Stop(false);
                            m_uBoostPfx = 0;
                        }
                    }
                }
                else if (m_uBoostPfx)
                {
                    Asura_PFX_Entity_Effect *pxEffect = (Asura_PFX_Entity_Effect *)Asura_PFX_System::s_xHandler.GetEffect(m_uBoostPfx);
                    if (pxEffect)
                    {
                        Asura_Vector_3 xBoostPfxPosition = *pxBart->GetCurrentPosition();
                        xBoostPfxPosition.x -= 250.0f;
                        Asura_Matrix_3x3 xBoostPfxOrient(-1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, -1.0f);
                        xBoostPfxOrient = xBoostPfxOrient * *pxBart->GetCurrentOrientation();
                        pxEffect->SetPosition(xBoostPfxPosition, xBoostPfxOrient, false);
                    }
                }
            }

            if (m_fSpeedBoostTimer == 0.0f && m_fForwardSpeed > 15.0f)
            {
                m_fForwardSpeed -= 1.0f;
                if (m_fForwardSpeed <= 15.0f)
                {
                    m_fForwardSpeed = 15.0f;
                    if (m_iBoostSoundHandle != -1)
                        Asura_Sound_Event_System::Stop(m_iBoostSoundHandle);
                }
            }
            else if (m_fSpeedBoostInterval == 0.0f && m_fSpeedBoostTimer == 0.0f && pxBart->m_fFlakHitTimer == 0.0f &&
                     pxBart->m_bBartWingsSpeedBoost)
            {
                Asura_Sound_Event_System::PlayEvent(s_pxBartWingsBoostSound, &m_iBoostSoundHandle,
                                                    pxBart->GetCurrentPosition(), 1.0f);
                m_fSpeedBoostTimer = 1.0f;
                m_fSpeedBoostInterval = 5.0f;
                m_fForwardSpeed = 40.0f;
                ChangeAnim(200);

                Asura_Vector_3 xBoostPfxPosition = *pxBart->GetCurrentPosition();
                xBoostPfxPosition.x -= 250.0f;
                Asura_Matrix_3x3 xBoostPfxOrient(-1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, -1.0f);
                xBoostPfxOrient = xBoostPfxOrient * *pxBart->GetCurrentOrientation();
                m_uBoostPfx = Asura_PFX_Entity_Effect::Create(xBoostPfxPosition, xBoostPfxOrient, uBOOST_PFX_TEMPLATE, 0, 15);
                if (m_uBoostPfx)
                {
                    Asura_PFX_Entity_Effect *pxEffect = (Asura_PFX_Entity_Effect *)Asura_PFX_System::s_xHandler.GetEffect(m_uBoostPfx);
                    if (pxEffect)
                    {
                        pxEffect->SetPosition(xBoostPfxPosition, xBoostPfxOrient, false);
                        pxEffect->Start();
                        m_fBoostPfxTimer = 2.5f;
                    }
                }
            }

            Asura_Vector_2 xTiltInput;
            xTiltInput = pxBart->m_xBartWingsTiltDirection;
            m_fYaw = m_fSpeedBoostTimer > 0.0f ? 0.75f * xTiltInput.x : xTiltInput.x;
            m_fPitch = m_fSpeedBoostTimer > 0.0f ? 0.75f * -xTiltInput.y : -xTiltInput.y;

            if (m_fSpeedBoostTimer <= 0.0f && pxBart->m_fFlakHitTimer <= 0.0f)
            {
                if (m_fYaw < -0.1f)
                    ChangeAnim(198);
                else if (m_fYaw > 0.1f)
                    ChangeAnim(199);
                else
                {
                    m_bMirrorAnim = false;
                    ChangeAnim(197);
                }
            }

            if (m_iBartmanGlideSoundLoopHandle != -1)
                Asura_Sound_Event_System::UpdatePosition(m_iBartmanGlideSoundLoopHandle, *pxBart->GetCurrentPosition());
        }
        pxBart->RequestBartman();
    }
    return Simp_Move::Update();
}

// Forward along the flight orientation at the flight speed.
void Simp_Bart_Move_Wings::GetVelocity(Asura_Vector_3 &xVelocity) const
{
    Asura_Euler_3 xEuler(m_fPitch, m_fYaw + m_fInitialOrientY, 0.0f);
    Asura_Matrix_3x3 xOri;
    xEuler.ToMatrix(xOri);
    xVelocity.x = xOri.e13;
    xVelocity.y = xOri.e23;
    xVelocity.z = xOri.e33;
    xVelocity *= m_fForwardSpeed;
}

void Simp_Bart_Move_Wings::GetOrient(Asura_Matrix_3x3 &xOrient) const
{
    Asura_Euler_3 xEuler(0.0f, m_fInitialOrientY, 0.0f);
    xEuler.ToMatrix(xOrient);
}

bool Simp_Bart_Move_Wings::HasFinished() const
{
    return false;
}
