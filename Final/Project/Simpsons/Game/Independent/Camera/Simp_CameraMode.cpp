// Game camera modes. Each frame a mode computes camera pos + orientation from its target.
// Camera volume modes (fixed angle, static, rail, spiral, chat, hand-of-Buddha) take their settings from the volume
// that made them. Default mode: spring chase cam on the player with collision. Bart Wings mode follows Bart's
// glide. Debug fly cam is steered by hand.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Simp_CameraMode.h"
#include "Simp_GameCamera.h"
#include "Simp_CameraVolumeData.h"
#include "Simp_ClientEntity_Player.h"
#include "Simp_ClientEntity_PhysicalObject.h"
#include "Simp_Settings.h"
#include "Asura_Camera.h"
#include "Asura_Maths.h"
#include "Asura_Maths_Scalar.h"
#include "Asura_Vector_3.h"
#include "Asura_Euler_3_FromMatrix.h"
#include "Asura_Timers.h"
#include "Asura_CommandConsole.h"
#include "Asura_Entity_Renderable.h"
#include "Asura_Bounding_Box.h"
#include "Asura_OBB.h"
#include "Asura_CombinedList.h"
#include "Asura_Physics_Object.h"
#include "Asura_Physics_MovementQuery.h"
#include "Simp_Player_ControlData.h"
#include "Simp_Movement_System.h"
#include "Simp_Moves.h"
#include "Simp_Bart_Moves.h"
#include "Simp_Physics.h"
#include "Simp_ClientEntity_Homer.h"
#include "Asura_Random.h"
#include "Asura_LOS.h"
#include "Asura_Physics_Broadphase.h"
#include "Asura_Physics_RigidBody.h"
#include "Asura_Collision_Object.h"
#include "MSL_math.h"
#include "Asura_Maths_Sqrt.h"
#include "Asura_PlatformSqrt.h"

// Console-tunable distances and smoothing of the default camera.
static float dbg_fDesiredDistance = 7.0f;
static float dbg_fDesiredMinDistance = 4.75f;
static float dbg_fDesiredMaxDistance = 15.0f;
static float dbg_fSmoothingSpeed = 0.75f;
static float dbg_fSmoothingVect = 2.0f;
static float dbg_fSmoothingVectY = 5.0f;
static float dbg_fTiltMuliplier = 0.25f;
static bool dbg_bHomerballTilt;
static bool dbg_bUseLegacyCamera;
static bool s_bAddedTiltControls;
// The default camera's pitch limits.
static const float dbg_fCameraXConstraintLower = 0.5235988f;
static const float dbg_fCameraTiltLimit = 1.2566371f;
static const float dbg_fFollowCamPitchLimit = 0.7f;

inline Simp_CameraMode::~Simp_CameraMode()
{
}

inline void Simp_CameraMode::SetData(const Simp_CameraVolumeData &)
{
}

// Default target camera, i.e. the game camera's target.
inline unsigned int Simp_CameraMode::GetTarget() const
{
    return m_xParent->GetDefaultTarget();
}

inline bool Simp_CameraMode::IsEnabledOverrideLookAtOffset() const
{
    return false;
}

inline float Simp_CameraMode::GetLookAtOffset() const
{
    return 0.0f;
}

// Player that owns the game camera.
inline Simp_ClientEntity_Player *Simp_CameraMode::GetPlayer() const
{
    return m_xParent->m_xPlayer;
}


// Finds the target the mode follows (a player, a physical object or any renderable, else the default target) and
// takes its position and orientation, lowered by the look-at offset when that's enabled.
void Simp_CameraMode::UpdateTargetPosOrient()
{
    const unsigned int uTarget = GetTarget();
    bool bOverrideLookAt = IsEnabledOverrideLookAtOffset();
    float fOffsetY = GetLookAtOffset();
    if (uTarget != 999) {
        const Simp_ClientEntity_Player *pxPlayer = Simp_ClientEntity_Player::FindEntity(uTarget);
        if (pxPlayer) {
            if (bOverrideLookAt) {
                m_xTargetPosition = pxPlayer->GetPlayerPosition();
                m_xTargetPosition.y -= fOffsetY;
            } else {
                pxPlayer->GetLookAtPosition(m_xTargetPosition);
            }
            m_xTargetOrientation = pxPlayer->GetPlayerOrientation();
            return;
        }
        Simp_ClientEntity_PhysicalObject *pxObject = Simp_ClientEntity_PhysicalObject::FindEntity(uTarget);
        if (pxObject) {
            m_xTargetPosition = *pxObject->GetCurrentPosition();
            if (bOverrideLookAt)
                m_xTargetPosition.y -= fOffsetY;
            m_xTargetOrientation = *pxObject->GetCurrentOrientation();
            m_xTargetOffset.Zero();
            return;
        }
        Asura_Entity_Renderable *pxRenderable = Asura_Entity_Renderable::FindEntity(uTarget);
        if (pxRenderable) {
            m_xTargetPosition = *pxRenderable->GetCurrentPosition();
            m_xTargetOrientation = *pxRenderable->GetCurrentOrientation();
            m_xTargetPosition.y -= fOffsetY;
            m_xTargetOffset.Zero();
            return;
        }
    }
    if (bOverrideLookAt) {
        m_xTargetPosition = GetPlayer()->GetPlayerPosition();
        m_xTargetPosition.y -= fOffsetY;
    } else {
        GetPlayer()->GetLookAtPosition(m_xTargetPosition);
    }
    m_xTargetOrientation = GetPlayer()->GetPlayerOrientation();
}

// Easing speed for the target offset. Grows with frame time, within limits.
static inline float GetOffsetSpeed(float fTimeSlice)
{
    float fSpeed = 1.0f + fTimeSlice * 2.0f;
    float fMinimum = 0.5f;
    float fMaximum = 1.5f;
    return Asura_Maths::ClampToRange(fSpeed, fMinimum, fMaximum);
}

// Eases the mode's target offset along the target's velocity.
void SmoothTargetOffset(Simp_CameraMode &xMode, const Asura_Vector_3 &xVelocity)
{
    xMode.m_xTargetOffset *= 0.3f;
    float fTimeSlice = Asura_Timers::GetGameTimeSlice();
    xMode.m_fOffsetSpeed = GetOffsetSpeed(fTimeSlice);
    xMode.m_xTargetOffset += xVelocity * xMode.m_fOffsetSpeed;
}



// Creates the camera mode a camera volume's data asks for, takes the volume's settings and remembers the volume.
Simp_CameraMode *Simp_CameraMode::Create(const Simp_GameCamera &xParent, const Simp_CameraVolumeData &xData,
                                         const unsigned int uCameraVolumeGuid)
{
    Simp_CameraMode *pxMode = 0;
    CameraType eType = (CameraType)xData.m_xShared.m_iType;
    switch (eType) {
    case TYPE_FIXED_ANGLE:
        pxMode = new Simp_CameraMode_FixedAngle(xParent);
        break;
    case TYPE_STATIC_CAM:
        pxMode = new Simp_CameraMode_StaticCam(xParent);
        break;
    case TYPE_RAIL_CAM:
        pxMode = new Simp_CameraMode_RailCam(xParent);
        break;
    case TYPE_SPIRAL_CAM:
        pxMode = new Simp_CameraMode_SpiralCam(xParent);
        break;
    case TYPE_CHAT_CAM:
        pxMode = new Simp_CameraMode_ChatCam(xParent);
        break;
    case TYPE_DEFAULT_CAM:
        pxMode = new Simp_CameraMode_Default(xParent, true);
        break;
    case TYPE_HOB_CAM:
        pxMode = new Simp_CameraMode_HandOfBuddhaCam(xParent);
        break;
    case TYPE_BARTWINGS_CAM:
        pxMode = new Simp_CameraMode_BartWings(xParent, true);
        break;
    default:
        break;
    }
    if (pxMode) {
        pxMode->SetData(xData);
        pxMode->m_uCameraVolumeGuid = uCameraVolumeGuid;
    }
    return pxMode;
}



inline Simp_Movement_System *Simp_ClientEntity_Actor::GetMovementSystem() const
{
    return m_pxMovementSystem;
}

inline Simp_Move *Simp_Movement_System::GetCurrentMove()
{
    return m_pxCurrentMove;
}

inline unsigned int Simp_Move::GetHash() const
{
    return m_uHash;
}

// Moves a small box from a position towards another; the position becomes where the box got to.
static inline void MoveBoxTowards(Asura_Vector_3 &xPosition, const Asura_Vector_3 &xDesired, unsigned short uFlagsToIgnore)
{
    Asura_OBB xBox(0.25f);
    Asura_AVector3 xStart(xPosition);
    Asura_AVector3 xEnd(xDesired);
    Asura_Physics_MovementQuery xQuery(xStart, xEnd - xStart, xBox,
                                       Asura_Physics_MovementQuery::ASURA_PMQCP_SPHERE, uFlagsToIgnore, true, true, true,
                                       false, true, false, 0xFFFFFFFF, 0xFFFFFFFF);
    Asura_Physics_MovementQuery_Results xResults(xQuery);
    xPosition = xResults.GetEndPosition();
}

// Points an orientation along a direction (identity for a zero direction).
static inline void OrientTowards(Asura_Matrix_3x3 &xOrientation, Asura_Vector_3 xDirection)
{
    float fDistance = xDirection.Normalise();
    if (0.0f == fDistance)
        xOrientation = Asura_Maths::IdentityMatrix3x3;
    else
        Asura_Maths::OrientationFromDirection(xOrientation, xDirection);
}

// Points a camera mode at its target plus the target offset.
static inline void LookAtTarget(Simp_CameraMode &xMode)
{
    Asura_Vector_3 xLookAt = xMode.m_xTargetPosition + xMode.m_xTargetOffset;
    OrientTowards(xMode.m_xCameraOrientation, xLookAt - xMode.m_xCameraPosition);
}

// Puts the camera at the volume's rotation, elevation and distance from the target, pointed at the target.
void Simp_CameraMode_FixedAngle::Update()
{
    Asura_Euler_3 xEuler(m_xFixedAngle.m_fElevation, m_xFixedAngle.m_fRotation, 0.0f);
    Asura_Matrix_3x3 xOri;
    xEuler.ToMatrix(xOri);
    m_xCameraPosition = m_xTargetPosition + Asura_Vector_3(0.0f, 0.0f, m_xFixedAngle.m_fDistance) * xOri;
    LookAtTarget(*this);
}

// Turns the fixed-angle camera with the target's heading.
void Simp_CameraMode_HandOfBuddhaCam::Update()
{
    m_xCameraOrientation = m_xTargetOrientation;
    Asura_Euler_3 xEuler;
    xEuler.FromMatrix(m_xCameraOrientation);
    m_xFixedAngle.m_fRotation = xEuler.y;
    Simp_CameraMode_FixedAngle::Update();
}

// Conversation camera. Placed at the volume's angles relative to the target's orientation.
void Simp_CameraMode_ChatCam::Update()
{
    Asura_Euler_3 xEuler(m_xFixedAngle.m_fElevation, m_xFixedAngle.m_fRotation, 0.0f);
    Asura_Matrix_3x3 xOri;
    xEuler.ToMatrix(xOri);
    xOri = m_xTargetOrientation * xOri;
    m_xCameraPosition = m_xTargetPosition + Asura_Vector_3(0.0f, 0.0f, m_xFixedAngle.m_fDistance) * xOri;
    LookAtTarget(*this);
}


// Default camera's desired distance from the player. Fixed in two game types, otherwise the console setting.
float GetDesiredDistance()
{
    if (Simp_Settings::s_eGameType == 8)
        return 15.0f;
    if (Simp_Settings::s_eGameType == 7)
        return 5.0f;
    return dbg_fDesiredDistance;
}

// Sets up the default camera behind the player (or along the game camera's current orientation). Registers its
// console settings the first time.
Simp_CameraMode_Default::Simp_CameraMode_Default(const Simp_GameCamera &xParent, bool bUsePlayerOrientation)
    : Simp_CameraMode_Shared(xParent), m_fLookOrientX(0.0f), m_fLookOrientY(0.0f), m_xUnusedA4(Asura_Maths::ZeroVector3),
      m_fTimeSinceControlled(0.75f), m_fLeftClearTimer(-0.1f), m_fRightClearTimer(-0.1f), m_fBlockedTimer(0.0f),
      m_fTurnSpeed(0.0f), m_xLastHitNormal(Asura_Maths::ZeroVector3), m_fDistance(GetDesiredDistance()),
      m_fPitchSpeed(0.0f), m_fYawSpeed(0.0f), m_bHaveSafePosition(false), m_fSpeedTurnAmount(0.0f),
      m_fCurrentOffsetNear(GetDesiredDistance()), m_fCurrentOffsetFar(GetDesiredDistance()), m_uCurrentVelocitySample(0),
      m_xTrackingPlayerPos(0.0f, 1000.0f, 0.0f), m_fOnGroundTimer(0.35f), m_bLanding(false)
{
    for (unsigned int uSample = 0; uSample < 4; ++uSample)
        m_xVelocitySamples[uSample].Zero();
    m_xShared.m_fLookAtOffset = 1.7f;
    m_xShared.m_iType = TYPE_DEFAULT_CAM;
    m_xShared.m_uFlags = 0;
    const Simp_ClientEntity_Player *xPlayer = GetPlayer();
    if (bUsePlayerOrientation) {
        m_fLookOrientX = 0.0f;
        m_fLookOrientY = xPlayer->GetYOrientation();
    } else {
        Asura_Euler_3 xEuler;
        Asura_Matrix_3x3 xOri = m_xParent->m_xFinalOrientation;
        xEuler.FromMatrix(xOri);
        m_fLookOrientX = xEuler.x;
        m_fLookOrientY = xEuler.y;
    }
    if (!s_bAddedTiltControls) {
        Asura_CommandConsole::AddVar(L"Homerball.TiltWorld", &dbg_bHomerballTilt, Asura_CommandConsole::REMOVE_AT_RESET, 0);
        Asura_CommandConsole::AddVar(L"Homerball.TiltWorldScale", &dbg_fTiltMuliplier, 1.17549435e-38f, 3.40282347e+38f,
                                     Asura_CommandConsole::REMOVE_AT_RESET, 0);
        Asura_CommandConsole::AddVar(L"Camera.UseOldCamera", &dbg_bUseLegacyCamera, Asura_CommandConsole::REMOVE_AT_RESET, 0);
        Asura_CommandConsole::AddVar(L"Camera.DesiredDistance", &dbg_fDesiredDistance, 0.0f, 100.0f,
                                     Asura_CommandConsole::REMOVE_AT_RESET, 0);
        Asura_CommandConsole::AddVar(L"Camera.DesiredDistanceMin", &dbg_fDesiredMinDistance, 0.0f, 100.0f,
                                     Asura_CommandConsole::REMOVE_AT_RESET, 0);
        Asura_CommandConsole::AddVar(L"Camera.DesiredDistanceMax", &dbg_fDesiredMaxDistance, 0.0f, 100.0f,
                                     Asura_CommandConsole::REMOVE_AT_RESET, 0);
        Asura_CommandConsole::AddVar(L"Camera.SmoothingForSpeed", &dbg_fSmoothingSpeed, 0.1f, 5.0f,
                                     Asura_CommandConsole::REMOVE_AT_RESET, 0);
        Asura_CommandConsole::AddVar(L"Camera.SmoothingForVector", &dbg_fSmoothingVect, 0.1f, 5.0f,
                                     Asura_CommandConsole::REMOVE_AT_RESET, 0);
        Asura_CommandConsole::AddVar(L"Camera.SmoothingForVectorY", &dbg_fSmoothingVectY, 0.1f, 5.0f,
                                     Asura_CommandConsole::REMOVE_AT_RESET, 0);
        s_bAddedTiltControls = true;
    }
}

// Default camera's target turns with the player.
void Simp_CameraMode_Default::UpdateTargetPosOrient()
{
    m_xTargetOrientation = m_xParent->m_xPlayer->GetPlayerOrientation();
}


//-----------------------------------------------------------------------------
// Purpose: Follow camera. Look stick turns it (or it turns towards a locked target); swings behind the player on
// request; follows the player's smoothed velocity. Tracking height raised for some moves. LOS probes decide how
// far back it can sit and keep the player in view around corners.
//-----------------------------------------------------------------------------
void Simp_CameraMode_Default::Update()
{
    if (dbg_bUseLegacyCamera) {
        LegacyUpdate();
        return;
    }
    const Simp_ClientEntity_Player *xPlayer = GetPlayer();
    if (xPlayer->GetCharacterType() == SIMP_CHARACTER_TYPE_MAGGIE)
        return;
    const Asura_Vector_3 &xPlayerPosition = xPlayer->GetFeetPos();
    Asura_Vector_3 xOldCameraPosition = m_xCameraPosition;
    float fTimeSlice = Asura_Timers::GetGameTimeSlice();
    float fOldLookOrientX = m_fLookOrientX;
    float fOldLookOrientY = m_fLookOrientY;
    if (m_fInterpolationWeight < 0.5f) {
        m_xCameraPosition = Asura_Vector_3(m_xParent->m_xFinalPosition);
        Asura_Vector_3 xToTarget = m_xTargetPosition - m_xCameraPosition;
        Asura_Maths::OrientationFromDirection(m_xCameraOrientation, xToTarget);
        Asura_Euler_3 xEuler;
        xEuler.FromMatrix(m_xCameraOrientation);
        m_fLookOrientX = xEuler.x;
        m_fLookOrientY = xEuler.y;
        m_fDistance = xToTarget.Magnitude();
    }
    Simp_ClientEntity_PhysicalObject *pxTarget = Simp_ClientEntity_PhysicalObject::FindEntity(xPlayer->GetLockedGuid());
    float fPreviousLookOrientX;
    float fPreviousLookOrientY = m_fLookOrientY;
    fPreviousLookOrientX = m_fLookOrientX;
    float fLookHorizontal = xPlayer->GetControlLookHorizontal();
    float fLookVertical = xPlayer->GetControlLookVertical();
    Asura_Euler_3 xTargetEuler(m_fLookOrientX, m_fLookOrientY, 0.0f);
    if (!m_bRecentring && !m_xParent->m_bDetached) {
        if (pxTarget) {
            Asura_Vector_3 xToTarget(*pxTarget->GetCurrentPosition());
            xToTarget -= xPlayerPosition;
            Asura_Matrix_3x3 xOri;
            Asura_Maths::OrientationFromDirection(xOri, xToTarget);
            xTargetEuler.FromMatrix(xOri);
            xTargetEuler.x = Asura_Maths::ClampToRange(xTargetEuler.x, -0.5235988f, 0.5235988f);
            float fYDiff = Asura_Maths::RadiansToZeroCentredRange(xTargetEuler.y - m_fLookOrientY);
            float fYDeadZone = Asura_Maths::Max(0.0f, 2.0f * Asura_Camera::s_pxCurrentCamera->HalfFieldOfViewX * 0.5f - 0.5f);
            if (Asura_Maths::Abs(fYDiff) > fYDeadZone) {
                fYDiff -= fYDeadZone * Asura_Maths::Sign(fYDiff);
                if (m_fTimeSinceControlled > 0.25f && Asura_Maths::Abs(fYDiff) > 1.57079632679f) {
                    fOldLookOrientX = xTargetEuler.x;
                    fOldLookOrientY = xTargetEuler.y;
                    m_fLookOrientX = fOldLookOrientX;
                    m_bRecentring = true;
                    m_fLookOrientY = fOldLookOrientY;
                }
            } else {
                fYDiff = 0.0f;
            }
            fLookHorizontal = Asura_Maths::ClampToRange(fYDiff, -1.0f, 1.0f);
            if (m_fTimeSinceControlled > 0.25f && Asura_Maths::Abs(fYDiff) > 1.57079632679f)
                m_fLookOrientY = xTargetEuler.y;
            float fXDiff = Asura_Maths::RadiansToZeroCentredRange(xTargetEuler.x - m_fLookOrientX);
            float fXDeadZone = Asura_Maths::Max(0.0f, 2.0f * Asura_Camera::s_pxCurrentCamera->HalfFieldOfViewY * 0.5f - 0.4f);
            if (Asura_Maths::Abs(fXDiff) > fXDeadZone)
                fXDiff -= fXDeadZone * Asura_Maths::Sign(fXDiff);
            else
                fXDiff = 0.0f;
            fLookVertical = Asura_Maths::ClampToRange(fXDiff, -1.0f, 1.0f);
        }
        float fYawChange = fTimeSlice * (3.14159265359f * fLookHorizontal);
        if (fLookHorizontal < 0.0f && m_fRightClearTimer > 0.0f)
            fYawChange *= 0.2f;
        else if (fLookHorizontal > 0.0f && m_fLeftClearTimer > 0.0f)
            fYawChange *= 0.2f;
        else if (Asura_Maths::Sign(m_fYawSpeed) == Asura_Maths::Sign(fLookHorizontal))
            fYawChange *= 0.2f;
        m_fLookOrientY += Asura_Maths::RadiansToZeroCentredRange(fYawChange);
        m_fLookOrientX += Asura_Maths::ClampToRange(fTimeSlice * (1.57079632679f * fLookVertical), -dbg_fCameraTiltLimit,
                                                    dbg_fCameraTiltLimit);
        if (xPlayer->GetHardLockCameraBehind() || xPlayer->GetLockCameraBehind()) {
            m_fBlockedTimer = 0.0f;
            float fYDiff = Asura_Maths::RadiansToZeroCentredRange(xPlayer->m_fOrientY - m_fLookOrientY);
            if ((fYDiff > 0.0f && m_fLeftClearTimer <= 0.0f) || (fYDiff < 0.0f && m_fRightClearTimer <= 0.0f)) {
                if (0.0f == fLookHorizontal || Asura_Maths::Sign(fLookHorizontal) == Asura_Maths::Sign(fYDiff))
                    m_fLookOrientY += fTimeSlice * (2.0f * fYDiff);
            }
            float fXDiff = Asura_Maths::RadiansToZeroCentredRange(-m_fLookOrientX);
            if (0.0f == fLookVertical || Asura_Maths::Sign(fLookVertical) == Asura_Maths::Sign(fXDiff))
                m_fLookOrientX += fTimeSlice * (2.0f * fXDiff);
        }
        if (m_fDistance < 0.9f * dbg_fDesiredMinDistance ||
            (m_fLeftClearTimer > 0.5f && m_fRightClearTimer > 0.5f && 0.0f == fLookVertical && 0.0f == fLookHorizontal) ||
            m_fTimeSinceControlled > 1.0f)
            m_bRecentring = true;
    }

    Asura_Vector_3 xVelocity;
    xPlayer->GetCurrentVelocity(xVelocity);
    float fSpeed = xVelocity.Normalise();
    if (0.0f == fSpeed && m_fSpeedTurnAmount > 0.1f) {
        xVelocity = m_xVelocitySamples[0];
        xVelocity.y = 0.0f;
    }
    if (!m_bRecentring && !m_bHaveSafePosition && 0.0f == m_fTurnSpeed && Asura_Maths::Abs(fLookHorizontal) < 0.1f &&
        Asura_Maths::Abs(fLookVertical) < 0.1f) {
        float fSpeedBlend = Asura_Maths::Min(1.0f, fTimeSlice * dbg_fSmoothingSpeed);
        m_fSpeedTurnAmount = m_fSpeedTurnAmount * (1.0f - fSpeedBlend) + fSpeed * fSpeedBlend;
        float fVectBlend = Asura_Maths::Min(1.0f, fTimeSlice * dbg_fSmoothingVect);
        m_xVelocitySamples[0].x = m_xVelocitySamples[0].x * (1.0f - fVectBlend) + xVelocity.x * fVectBlend;
        m_xVelocitySamples[0].z = m_xVelocitySamples[0].z * (1.0f - fVectBlend) + xVelocity.z * fVectBlend;
        float fVectYBlend = Asura_Maths::Min(1.0f, fTimeSlice * dbg_fSmoothingVectY);
        m_xVelocitySamples[0].y = m_xVelocitySamples[0].y * (1.0f - fVectYBlend) + xVelocity.y * fVectYBlend;
        xVelocity = m_xVelocitySamples[0];
        fSpeed = m_fSpeedTurnAmount;
    } else {
        m_xVelocitySamples[0] = xVelocity;
        m_fSpeedTurnAmount = fSpeed;
    }
    if (!m_bRecentring) {
        float fHeading = m_fLookOrientY;
        if ((0.0f != xVelocity.x || 0.0f != xVelocity.z) && Asura_Maths::Abs(xVelocity.y) < 0.9f)
            fHeading = Asura_Maths::ArcTangent(xVelocity.x, xVelocity.z);
        if (fSpeed > 0.1f && !m_xParent->m_bDetached) {
            float fYDiff = Asura_Maths::RadiansToZeroCentredRange(fHeading - m_fLookOrientY);
            float fRate = Asura_Maths::Min(1.0f, fTimeSlice * (0.3f * fSpeed));
            float fTurn = (1.57079632679f * Asura_Maths::Sign(fYDiff)) * (0.5f - 0.5f * (float)cos(2.0f * fYDiff));
            if (0.0f != m_fTurnSpeed && Asura_Maths::Sign(fTurn) != Asura_Maths::Sign(m_fTurnSpeed))
                fTurn = 0.0f;
            m_fLookOrientY += fTurn * fRate;
        }
        if (fSpeed > 0.1f && !m_xParent->m_bDetached) {
            float fXDiff = Asura_Maths::RadiansToZeroCentredRange(-m_fLookOrientX);
            m_fLookOrientX += fXDiff * Asura_Maths::Min(1.0f, fSpeed * fTimeSlice * (fXDiff > 0.0f ? 0.15f : 0.2f));
        }
        if (m_fBlockedTimer > 0.5f && m_fLeftClearTimer > m_fRightClearTimer)
            m_fTurnSpeed = Asura_Maths::Max(m_fTurnSpeed - 10.0f * fTimeSlice * (1.0f + fSpeed) / 6.0f, -1.5f);
        else if (m_fBlockedTimer > 0.5f && m_fRightClearTimer > 0.0f)
            m_fTurnSpeed = Asura_Maths::Min(m_fTurnSpeed + 10.0f * fTimeSlice * (1.0f + fSpeed) / 6.0f, 1.5f);
        else if (m_fLeftClearTimer <= -0.1f && m_fRightClearTimer <= -0.1f)
            m_fTurnSpeed -= Asura_Maths::Sign(m_fTurnSpeed) * Asura_Maths::Min(Asura_Maths::Abs(m_fTurnSpeed), 10.0f * fTimeSlice * (1.0f + fSpeed) / 6.0f);
        m_fLookOrientY += m_fTurnSpeed * fTimeSlice;
        float fPitchBias = xPlayer->GetCameraPitchBias();
        if (0.0f != fPitchBias)
            m_fLookOrientX += fTimeSlice * (2.0f * Asura_Maths::RadiansToZeroCentredRange(fPitchBias - m_fLookOrientX));
        m_fLookOrientX = Asura_Maths::ClampToRange(m_fLookOrientX, Asura_Maths::Min(fPitchBias, -1.0471976f),
                                                   Asura_Maths::Max(fPitchBias, 0.5235988f));
    }

    const Asura_Physics_Object *pxPhysicsObject = xPlayer->GetPhysicsObject();
    if (m_xTrackingPlayerPos.y >= 999.0f) {
        m_xTrackingPlayerPos = xPlayerPosition;
    } else {
        m_xTrackingPlayerPos.x += (xPlayerPosition.x - m_xTrackingPlayerPos.x) * Asura_Maths::Min(1.0f, 50.0f * fTimeSlice);
        m_xTrackingPlayerPos.z += (xPlayerPosition.z - m_xTrackingPlayerPos.z) * Asura_Maths::Min(1.0f, 50.0f * fTimeSlice);
    }
    float fTargetPlayerY = xPlayerPosition.y;
    if (xPlayer->GetMovementSystem() && xPlayer->GetMovementSystem()->GetCurrentMove()) {
        Simp_Move *pxMove = xPlayer->GetMovementSystem()->GetCurrentMove();
        switch (pxMove->GetHash()) {
        case 0x4BE752C5:    // "Simp_Bart_Move_WireGrab_ExitDrop"
        case 0x57E5CDBA:    // "Simp_Bart_Move_WireGrab_Stop"
        case 0x7AF3ABD1:    // "Simp_Bart_Move_WireGrab_Turn_Left"
        case 0x57E1058C:    // "Simp_Bart_Move_WireGrab_Idle"
        case 0x032A8F87:    // "Simp_Bart_Move_WireGrab"
        case 0x0775520D:    // "Simp_Bart_Move_WireGrab_Forward"
        case 0xE3D82F92:    // "Simp_Bart_Move_WireGrab_Turn_Right"
        case 0xA47D2D61:    // "Simp_Bart_Move_WireGrab_Mount"
            fTargetPlayerY += 1.7f - xPlayer->GetHeightForCamera() + 0.3f;
            break;
        default:
            if (pxMove->m_bIgnoreGravity)
                fTargetPlayerY += 1.7f - xPlayer->GetHeightForCamera();
            break;
        }
    }
    if (m_xTrackingPlayerPos.y < fTargetPlayerY - 0.5f) {
        float fVelocityUp = Asura_Maths::Abs(Asura_Maths::ArcSine(Asura_Maths::ClampToRange(m_xVelocitySamples[0].y, -1.0f,
                                                                                           1.0f)));
        fVelocityUp = Asura_Maths::ClampToRange(fVelocityUp, -dbg_fFollowCamPitchLimit, dbg_fFollowCamPitchLimit);
        float fXDiff = Asura_Maths::RadiansToZeroCentredRange(-fVelocityUp - m_fLookOrientX);
        m_fLookOrientX += fXDiff * Asura_Maths::Min(1.0f, fSpeed * fTimeSlice * (fXDiff > 0.0f ? 0.15f : 0.2f));
        m_xTrackingPlayerPos.y = fTargetPlayerY - 0.5f;
    } else {
        if (pxPhysicsObject->IsInContactWithFloor() ||
            (xPlayer->GetMovementSystem() && xPlayer->GetMovementSystem()->GetCurrentMove() &&
             xPlayer->GetMovementSystem()->GetCurrentMove()->m_bIgnoreGravity)) {
            if (m_xTrackingPlayerPos.y < fTargetPlayerY)
                m_xTrackingPlayerPos.y += (fTargetPlayerY - m_xTrackingPlayerPos.y) * Asura_Maths::Min(1.0f, 3.0f * fTimeSlice);
            else if (m_xTrackingPlayerPos.y > fTargetPlayerY)
                m_xTrackingPlayerPos.y += (fTargetPlayerY - m_xTrackingPlayerPos.y) * Asura_Maths::Min(1.0f, 3.0f * fTimeSlice);
        } else {
            if (m_xTrackingPlayerPos.y < fTargetPlayerY)
                m_xTrackingPlayerPos.y += (fTargetPlayerY - m_xTrackingPlayerPos.y) * Asura_Maths::Min(1.0f, 0.0f);
            else if (m_xTrackingPlayerPos.y > fTargetPlayerY)
                m_xTrackingPlayerPos.y += (fTargetPlayerY - m_xTrackingPlayerPos.y) * Asura_Maths::Min(1.0f, 0.0f);
        }
    }
    m_xTrackingPlayerPos.y = Asura_Maths::ClampToRange(m_xTrackingPlayerPos.y, fTargetPlayerY - 0.5f, 3.0f + fTargetPlayerY);
    m_xTargetPosition.x = m_xTrackingPlayerPos.x;
    m_xTargetPosition.z = m_xTrackingPlayerPos.z;
    m_xTargetPosition.y = m_xTrackingPlayerPos.y + 0.2f * (fTargetPlayerY - m_xTrackingPlayerPos.y);
    m_xTargetPosition.y = Asura_Maths::ClampToRange(m_xTargetPosition.y, fTargetPlayerY - 0.5f, 2.0f + fTargetPlayerY);
    m_xTargetPosition.y -= 1.9f;
    Asura_Vector_3 xToTarget = m_xTargetPosition - m_xCameraPosition;
    if (m_fDistance * m_fDistance < xToTarget.MagnitudeSquared())
        m_fDistance = xToTarget.Magnitude();


    unsigned int uSample = 0;
    bool bFirstAttempt = true;
    bool bWasRecentring = m_bRecentring;
    float fLookHorizontalScaled = fLookHorizontal / (1.0f + fSpeed);
    float fLookVerticalScaled = fLookVertical / (1.0f + fSpeed);
    Asura_OBB xCameraBox(0.25f);
    Asura_Euler_3 xCamEuler(m_fLookOrientX, m_fLookOrientY, 0.0f);
    while (uSample < 100 && (bFirstAttempt || m_bRecentring)) {
        if (m_bRecentring && !bFirstAttempt) {
            m_fLookOrientX = fOldLookOrientX;
            if (uSample > 20) {
                float fPitchScale = Asura_Maths::Min(1.0f, (float)(uSample - 10) / 10.0f);
                m_fLookOrientX += fPitchScale * (2.0f * (Asura_Random::GetFloat() - 0.5f));
            }
            m_fLookOrientX = Asura_Maths::ClampToRange(m_fLookOrientX, Asura_Maths::Min(xPlayer->m_fCameraPitchBias, -1.0471976f),
                                                       Asura_Maths::Max(xPlayer->m_fCameraPitchBias, 0.5235988f));
            float fYawScale = 6.28318530718f * Asura_Maths::Min(1.0f, (float)uSample / 10.0f);
            m_fLookOrientY = Asura_Maths::RadiansToZeroCentredRange(fOldLookOrientY + fYawScale * (Asura_Random::GetFloat() - 0.5f));
            xCamEuler = Asura_Euler_3(m_fLookOrientX, m_fLookOrientY, 0.0f);
        }
        bFirstAttempt = false;
        ++uSample;
        xCamEuler.ToMatrix(m_xCameraOrientation);
        float fDesiredDistance = GetDesiredDistance();
        if (xPlayer->GetCharacterType() == SIMP_CHARACTER_TYPE_HOMER) {
            const Simp_ClientEntity_Homer *pxHomer = Simp_ClientEntity_Homer::FindEntity(xPlayer->GetGuid());
            if (pxHomer && pxHomer->m_eBallState == 2)
                fDesiredDistance = (dbg_fDesiredMaxDistance + GetDesiredDistance()) * 0.5f;
        } else if (xPlayer->GetCharacterType() == SIMP_CHARACTER_TYPE_MARGE) {
            fDesiredDistance = 2.0f + GetDesiredDistance();
        }
        float fDistance;
        if (m_xParent->m_bDetached)
            fDistance = m_fDistance;
        else if (m_bRecentring)
            fDistance = GetDesiredDistance();
        else
            fDistance = Asura_Maths::ClampToRange(m_fDistance + (fDesiredDistance - m_fDistance) *
                                                                   Asura_Maths::Min(1.0f, 8.0f * (0.5f * fTimeSlice)),
                                                  dbg_fDesiredMinDistance, dbg_fDesiredMaxDistance);
        Asura_Vector_3 xDesiredCamera(0.0f, 0.0f, -fDistance);
        xDesiredCamera = xDesiredCamera * m_xCameraOrientation;
        xDesiredCamera += m_xTargetPosition;
        bool bFromTarget = false;
        Asura_AVector3 xStart(m_xCameraPosition);
        if (m_fTimeSinceControlled > 0.25f || Asura_Maths::Min(m_fLeftClearTimer, m_fRightClearTimer) > 0.3f || m_bRecentring) {
            xStart = m_xTargetPosition;
            if (m_fLeftClearTimer > 0.7f && m_fRightClearTimer > 0.7f) {
                xStart = xPlayerPosition;
                xStart.SetY(xPlayerPosition.y - 0.25f);
            }
            bFromTarget = true;
        }
        Asura_AVector3 xMove = Asura_AVector3(xDesiredCamera) - xStart;
        if (!bFromTarget && xMove.MagnitudeSquared() < 0.00001f) {
            bool bOverlap = false;
            Asura_Physics_Broadphase_Query xBroadphase;
            Asura_Bounding_Box xBox;
            xBox.SetToPoint(m_xCameraPosition);
            xBox.Grow(0.25f / AsuraPlatformSqrt(2.0f));
            xBroadphase.MakeQuery(xBox, true, true, false, true);
            const Asura_Physics_Broadphase_Entry *pxEntry = xBroadphase.GetFirstEntry();
            while (pxEntry) {
                if (pxEntry->GetInstance()->GetHandle() != xPlayer->GetPhysicsObject()->GetHandle())
                    bOverlap = true;
                pxEntry = pxEntry->GetNextEntry();
                if (bOverlap)
                    break;
            }
            if (bOverlap) {
                bFromTarget = true;
                xStart = m_xTargetPosition;
                xMove = Asura_AVector3(xDesiredCamera) - xStart;
            }
        }
        bool bSlideAlongWalls = true;
        bool bFromCamera = true;
        if (bFromTarget)
            bFromCamera = false;
        if (!bFromCamera) {
            bool bClear = false;
            if (Asura_Maths::Min(m_fLeftClearTimer, m_fRightClearTimer) > 0.3f && !m_xParent->m_bDetached)
                bClear = true;
            if (!bClear)
                bSlideAlongWalls = false;
        }
        Asura_Physics_MovementQuery xQuery(xStart, xMove, xCameraBox, Asura_Physics_MovementQuery::ASURA_PMQCP_SPHERE, 0x6184,
                                           bSlideAlongWalls, true, true, true, true, false, 2, 0xFFFFFFFF);
        xQuery.SetHandleToIgnore(xPlayer->GetPhysicsObject()->GetHandle());
        Asura_Physics_MovementQuery_Results xResults(xQuery);
        if ((xResults.GetAllowedDisplacement() - xQuery.GetDisplacement()).MagnitudeSquared() > 0.00001f) {
            if (bFromTarget) {
                if (!(m_fLeftClearTimer > 0.7f && m_fRightClearTimer > 0.7f)) {
                    Asura_AVector3 xLowStart = xPlayerPosition;
                    xLowStart.SetY(xPlayerPosition.y - 0.25f);
                    xQuery.SetStartPosition(xLowStart);
                    Asura_AVector3 xLowDisplacement(m_xTargetPosition);
                    xLowDisplacement -= xLowStart;
                    xQuery.SetDisplacement(xLowDisplacement);
                    Asura_Physics_MovementQuery_Results xToTarget(xQuery);
                    xQuery.SetStartPosition(xToTarget.GetEndPosition());
                    xQuery.SetDisplacement(Asura_AVector3(xDesiredCamera) - xToTarget.GetEndPosition());
                    xResults = Asura_Physics_MovementQuery_Results(xQuery);
                }
            } else {
                float fMinSlide = dbg_fDesiredMinDistance +
                                  (GetDesiredDistance() - dbg_fDesiredMinDistance) * Asura_Maths::Min(fSpeed, 1.0f);
                xQuery.SetStartPosition(m_xTargetPosition);
                Asura_AVector3 xDisplacement = Asura_AVector3(xDesiredCamera - m_xTargetPosition);
                xQuery.SetDisplacement(xDisplacement);
                if (xQuery.GetDisplacement().MagnitudeSquared() > fMinSlide * fMinSlide) {
                    Asura_Physics_MovementQuery_Results xFirst(xQuery);
                    if (xFirst.GetAllowedDisplacement().MagnitudeSquared() >= fMinSlide * fMinSlide) {
                        xResults = xFirst;
                    } else {
                        Asura_AVector3 xNormal = xFirst.GetLastCollisionNormal();
                        if (Asura_Maths::Abs(xNormal.GetY()) < 0.1f &&
                            Asura_Maths::Abs(xDisplacement.GetY()) < Asura_Maths::Abs(xDisplacement.GetZ()) &&
                            Asura_Maths::Abs(xDisplacement.GetY()) < Asura_Maths::Abs(xDisplacement.GetX()))
                            xDisplacement.SetY(0.0f);
                        if (xDisplacement.MagnitudeSquared() > 0.0f) {
                            xDisplacement.Normalise();
                            Asura_AVector3 xSlide = xDisplacement - xNormal * (xDisplacement * xNormal);
                            if (xSlide.MagnitudeSquared() > 0.0f) {
                                xSlide.Normalise();
                                float fAngle = 3.14159265359f - (float)acos(Asura_Maths::ClampToRange(xSlide * -xDisplacement,
                                                                                                                 -1.0f, 1.0f));
                                float fSin = (float)sin(fAngle);
                                float fCos = (float)cos(fAngle);
                                float fHitDistance = xFirst.GetAllowedDisplacement().Magnitude();
                                float fRemaining = AsuraPlatformSqrt(fMinSlide * fMinSlide - fSin * (fSin * (fHitDistance * fHitDistance)));
                                xQuery.SetDisplacement(xSlide * (fRemaining - fHitDistance * fCos) * 1.01f);
                                xQuery.SetStartPosition(xFirst.GetEndPosition());
                                if ((xQuery.GetDisplacement() + xFirst.GetAllowedDisplacement()).MagnitudeSquared() >= fMinSlide * fMinSlide) {
                                    xFirst = Asura_Physics_MovementQuery_Results(xQuery);
                                    if ((xFirst.GetEndPosition() - Asura_AVector3(m_xTargetPosition)).MagnitudeSquared() >=
                                        fMinSlide * fMinSlide) {
                                        xResults = xFirst;
                                        xQuery.SetDisplacement(Asura_AVector3(xDesiredCamera) - xFirst.GetEndPosition());
                                        xQuery.SetStartPosition(xFirst.GetEndPosition());
                                        xFirst = Asura_Physics_MovementQuery_Results(xQuery);
                                        if (4.0f * xFirst.GetAllowedDisplacement().MagnitudeSquared() > xQuery.GetDisplacement().MagnitudeSquared())
                                            xResults = xFirst;
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
        m_xCameraPosition = xResults.GetEndPosition();
        fPreviousLookOrientX = m_fLookOrientX;
        fPreviousLookOrientY = m_fLookOrientY;
        Asura_Vector_3 xLook = m_xTargetPosition - m_xCameraPosition;
        Asura_Maths::OrientationFromDirection(m_xCameraOrientation, xLook);
        xCamEuler.FromMatrix(m_xCameraOrientation);
        m_fLookOrientX = xCamEuler.x;
        m_fLookOrientY = xCamEuler.y;
        if (xCamEuler.x >= 1.0995574f || xCamEuler.x <= -1.0995574f)
            m_fLookOrientY = fPreviousLookOrientY;
        m_fDistance = xLook.Magnitude();
        if (m_fDistance < dbg_fDesiredMinDistance ||
            0.99f * m_fLookOrientX > Asura_Maths::Max(xPlayer->m_fCameraPitchBias, 0.5235988f) ||
            0.99f * m_fLookOrientX < Asura_Maths::Min(xPlayer->m_fCameraPitchBias, -1.0471976f)) {
            m_fTimeSinceControlled += fTimeSlice;
            m_xCameraPosition = xOldCameraPosition;
            Asura_Vector_3 xBack = m_xTargetPosition - m_xCameraPosition;
            Asura_Maths::OrientationFromDirection(m_xCameraOrientation, xBack);
            xCamEuler.FromMatrix(m_xCameraOrientation);
            if (!m_bRecentring) {
                m_fLookOrientX = xCamEuler.x;
                m_fLookOrientY = xCamEuler.y;
            }
            m_fDistance = xBack.Magnitude();
        } else {
            m_bRecentring = false;
            m_fTimeSinceControlled = 0.0f;
        }
    }

    if (bWasRecentring) {
        if ((xOldCameraPosition - m_xTargetPosition).MagnitudeSquared() < dbg_fDesiredMaxDistance * dbg_fDesiredMaxDistance) {
            if (!m_bHaveSafePosition) {
                m_xSafePosition = m_xCameraPosition;
                Asura_Vector_3 xLook = m_xTargetPosition - xOldCameraPosition;
                Asura_Maths::OrientationFromDirection(m_xCameraOrientation, xLook);
                xCamEuler.FromMatrix(m_xCameraOrientation);
                fOldLookOrientX = xCamEuler.x;
                fOldLookOrientY = xCamEuler.y;
            }
            m_bHaveSafePosition = true;
        } else {
            m_bHaveSafePosition = false;
        }
    }

    // Line of sight from just left and right of the player's head to the camera.
    m_xLastHitNormal.Zero();
    Asura_Vector_3 xSide(m_xCameraOrientation.e11, m_xCameraOrientation.e21, m_xCameraOrientation.e31);
    xSide *= 0.25f;
    Asura_Vector_3 xLOSStart = xPlayerPosition;
    xLOSStart.y = xPlayerPosition.y - 0.5f;
    xLOSStart -= xSide;
    Asura_Vector_3 xLOSDirection = m_xCameraPosition;
    xLOSDirection -= xLOSStart;
    float fLOSLength = xLOSDirection.Normalise();
    Asura_LOS_InputData xLOSInput = Asura_LOS_InputData(xLOSStart, xLOSDirection, xPlayer->GetGuid(), fLOSLength, false, 0x88);
    const Asura_LOS_OutputData *pxLOSOutput = Asura_LOS::TestAgainstEverything(&xLOSInput);
    if (pxLOSOutput->m_bHitEnvironment || pxLOSOutput->m_uHitEntity) {
        m_xLastHitNormal = pxLOSOutput->m_xNormal;
        m_fLeftClearTimer += fTimeSlice;
    } else {
        if (m_fLeftClearTimer > 0.0f)
            m_fLeftClearTimer = 0.0f;
        m_fLeftClearTimer = Asura_Maths::Max(m_fLeftClearTimer - fTimeSlice, -0.1f);
    }
    xLOSStart = xPlayerPosition;
    xLOSStart.y = xPlayerPosition.y - 0.5f;
    xLOSStart += xSide;
    xLOSDirection = m_xCameraPosition;
    xLOSDirection -= xLOSStart;
    fLOSLength = xLOSDirection.Normalise();
    xLOSInput = Asura_LOS_InputData(xLOSStart, xLOSDirection, xPlayer->GetGuid(), fLOSLength, false, 0x88);
    pxLOSOutput = Asura_LOS::TestAgainstEverything(&xLOSInput);
    if (pxLOSOutput->m_bHitEnvironment || pxLOSOutput->m_uHitEntity) {
        m_xLastHitNormal = pxLOSOutput->m_xNormal;
        m_fRightClearTimer += fTimeSlice;
    } else {
        if (m_fRightClearTimer > 0.0f)
            m_fRightClearTimer = 0.0f;
        m_fRightClearTimer = Asura_Maths::Max(m_fRightClearTimer - fTimeSlice, -0.1f);
    }
    if (m_fLeftClearTimer > 0.0f && m_fRightClearTimer > 0.0f) {
        bool bRestore = false;
        if (!bWasRecentring && fSpeed < 4.0f && Asura_Maths::Abs(fLookVerticalScaled) <= 0.1f &&
            Asura_Maths::Abs(fLookHorizontalScaled) <= 0.1f)
            bRestore = true;
        if (fSpeed < 4.0f) {
            if (Asura_Maths::Abs(fLookHorizontalScaled) > 0.1f) {
                if (fLookHorizontalScaled > 0.0f) {
                    if (m_fLeftClearTimer > 0.0f)
                        bRestore = true;
                } else if (m_fRightClearTimer > 0.0f) {
                    bRestore = true;
                }
            }
            if (Asura_Maths::Abs(fLookVerticalScaled) > 0.1f)
                bRestore = true;
        }
        if (bRestore) {
            m_xCameraPosition = xOldCameraPosition;
            Asura_Vector_3 xLook = m_xTargetPosition - m_xCameraPosition;
            Asura_Maths::OrientationFromDirection(m_xCameraOrientation, xLook);
            xCamEuler.FromMatrix(m_xCameraOrientation);
            m_fLookOrientX = xCamEuler.x;
            m_fLookOrientY = xCamEuler.y;
            m_fDistance = xLook.Magnitude();
        }
    }
    if (Asura_Maths::Abs(fLookHorizontalScaled) <= 0.1f && Asura_Maths::Abs(fLookVerticalScaled) <= 0.1f)
        m_fBlockedTimer += fTimeSlice;
    else
        m_fBlockedTimer = 0.0f;

    // Look stick momentum: pitch and yaw speeds that carry on briefly after the stick is let go.
    if (fSpeed < 5.0f && Asura_Maths::Abs(fLookVerticalScaled) > 0.1f &&
        (Asura_Maths::Abs(Asura_Maths::RadiansToZeroCentredRange(fPreviousLookOrientX - m_fLookOrientX)) > 0.01f ||
         (0.0f != m_fPitchSpeed && Asura_Maths::Sign(m_fPitchSpeed) != Asura_Maths::Sign(fLookVerticalScaled)))) {
        m_fPitchSpeed = Asura_Maths::ClampToRange(m_fPitchSpeed + 0.4f * (fLookVerticalScaled * fTimeSlice), -0.2f, 0.2f);
        if (0.0f != m_fPitchSpeed && Asura_Maths::Sign(m_fPitchSpeed) != Asura_Maths::Sign(fLookVerticalScaled) &&
            Asura_Maths::Abs(m_fPitchSpeed) < 0.1f)
            m_fPitchSpeed = 0.0f;
        if (m_fDistance > dbg_fDesiredMinDistance)
            m_fTimeSinceControlled = 0.01f;
    } else if (m_fTimeSinceControlled > 0.0f || Asura_Maths::Min(m_fLeftClearTimer, m_fRightClearTimer) > 0.3f ||
               m_bRecentring || fSpeed > 1.0f) {
        m_fPitchSpeed -= Asura_Maths::Sign(m_fPitchSpeed) * Asura_Maths::Min(Asura_Maths::Abs(m_fPitchSpeed), 0.4f * fTimeSlice);
    }
    if (fSpeed < 5.0f && Asura_Maths::Abs(fLookHorizontalScaled) > 0.1f &&
        (Asura_Maths::Abs(Asura_Maths::RadiansToZeroCentredRange(fPreviousLookOrientY - m_fLookOrientY)) > 0.01f ||
         (0.0f != m_fYawSpeed && Asura_Maths::Sign(m_fYawSpeed) != Asura_Maths::Sign(fLookHorizontalScaled)))) {
        m_fYawSpeed = Asura_Maths::ClampToRange(m_fYawSpeed + 0.4f * (fLookHorizontalScaled * fTimeSlice), -0.4f,
                                                     0.4f);
        if (0.0f != m_fYawSpeed && Asura_Maths::Sign(m_fYawSpeed) != Asura_Maths::Sign(fLookHorizontalScaled) &&
            Asura_Maths::Abs(m_fYawSpeed) < 0.1f)
            m_fYawSpeed = 0.0f;
        if (m_fDistance > dbg_fDesiredMinDistance)
            m_fTimeSinceControlled = 0.01f;
    } else if (m_fTimeSinceControlled > 0.0f || Asura_Maths::Min(m_fLeftClearTimer, m_fRightClearTimer) > 0.3f ||
               m_bRecentring || fSpeed > 1.0f) {
        m_fYawSpeed -= Asura_Maths::Sign(m_fYawSpeed) *
                            Asura_Maths::Min(Asura_Maths::Abs(m_fYawSpeed), 0.4f * fTimeSlice);
    }

    // Brings the camera back smoothly from the safe position it was held at.
    if (m_bHaveSafePosition) {
        m_xCameraPosition = m_xSafePosition;
        Asura_Vector_3 xLook = m_xTargetPosition - m_xCameraPosition;
        Asura_Maths::OrientationFromDirection(m_xCameraOrientation, xLook);
        Asura_Euler_3 xSafeEuler;
        xSafeEuler.FromMatrix(m_xCameraOrientation);
        m_fLookOrientX = xSafeEuler.x;
        m_fLookOrientY = xSafeEuler.y;
        m_fDistance = xLook.Magnitude();
        Asura_Vector_3 xOldLook = m_xTargetPosition - xOldCameraPosition;
        float fOldDistance = xOldLook.Normalise();
        float fXDiff = Asura_Maths::RadiansToZeroCentredRange(m_fLookOrientX - fOldLookOrientX);
        float fYDiff = Asura_Maths::RadiansToZeroCentredRange(m_fLookOrientY - fOldLookOrientY);
        float fDistanceDiff = m_fDistance - fOldDistance;
        if (Asura_Maths::Abs(fXDiff) > 0.1f || Asura_Maths::Abs(fYDiff) > 0.1f) {
            m_fLookOrientX = fOldLookOrientX + Asura_Maths::Sign(fXDiff) * Asura_Maths::Min(Asura_Maths::Abs(fXDiff), 10.0f * fTimeSlice);
            m_fLookOrientY = fOldLookOrientY + Asura_Maths::Sign(fYDiff) * Asura_Maths::Min(Asura_Maths::Abs(fYDiff), 20.0f * fTimeSlice);
            m_fDistance = fOldDistance + Asura_Maths::Sign(fDistanceDiff) *
                                             Asura_Maths::Min(Asura_Maths::Abs(fDistanceDiff), 2.0f * fTimeSlice);
            xCamEuler = Asura_Euler_3(m_fLookOrientX, m_fLookOrientY, 0.0f);
            xCamEuler.ToMatrix(m_xCameraOrientation);
            Asura_Vector_3 xDesiredCamera(0.0f, 0.0f, -m_fDistance);
            xDesiredCamera = xDesiredCamera * m_xCameraOrientation;
            xDesiredCamera += m_xTargetPosition;
            Asura_AVector3 xStartPosition(m_xTargetPosition);
            Asura_AVector3 xDisplacement(xDesiredCamera - m_xTargetPosition);
            Asura_Physics_MovementQuery xQuery(xStartPosition, xDisplacement, xCameraBox,
                                               Asura_Physics_MovementQuery::ASURA_PMQCP_SPHERE, 0x6184, true, true, true, true,
                                               true, false, 2, 0xFFFFFFFF);
            xQuery.SetHandleToIgnore(xPlayer->GetPhysicsObject()->GetHandle());
            Asura_Physics_MovementQuery_Results xResults(xQuery);
            if (xResults.GetAllowedDisplacement().MagnitudeSquared() > 0.25f)
                m_xCameraPosition = xResults.GetEndPosition();
            else
                m_bHaveSafePosition = false;
        } else {
            m_bHaveSafePosition = false;
        }
    }
    if (!m_bRecentring) {
        float fPitchOffset = Asura_Maths::Abs(m_fPitchSpeed) < 0.1f ? 0.0f
                                                                   : m_fPitchSpeed - 0.1f * Asura_Maths::Sign(m_fPitchSpeed);
        float fYawOffset = Asura_Maths::Abs(m_fYawSpeed) < 0.1f ? 0.0f
                                                               : m_fYawSpeed - 0.1f * Asura_Maths::Sign(m_fYawSpeed);
        xCamEuler = Asura_Euler_3(m_fLookOrientX + fPitchOffset, m_fLookOrientY + fYawOffset, 0.0f);
        xCamEuler.ToMatrix(m_xCameraOrientation);
    }
}

#pragma dont_inline on
// Original follow camera, kept behind a console switch. Turns towards a locked target or with the look stick,
// follows the player's smoothed velocity and pitch, then springs back from the player, below the near offset and
// above the far offset, avoiding collision.
void Simp_CameraMode_Default::LegacyUpdate()
{
    const Simp_ClientEntity_Player *xPlayer = GetPlayer();
    const Asura_Vector_3 &xPlayerPosition = xPlayer->GetFeetPos();
    float fTimeSlice = Asura_Timers::GetGameTimeSlice();
    Simp_ClientEntity_PhysicalObject *pxTarget = Simp_ClientEntity_PhysicalObject::FindEntity(xPlayer->GetLockedGuid());
    if (pxTarget) {
        Asura_Vector_3 xDirection(*pxTarget->GetCurrentPosition());
        xDirection -= xPlayerPosition;
        Asura_Matrix_3x3 xOri;
        Asura_Maths::OrientationFromDirection(xOri, xDirection);
        Asura_Euler_3 xEuler;
        xEuler.FromMatrix(xOri);
        float fYDiff = Asura_Maths::RadiansToZeroCentredRange(xEuler.y - m_fLookOrientY);
        float fYScale = Asura_Maths::Min(2.0f, 2.0f * (Asura_Maths::Abs(fYDiff) / 0.5f));
        m_fLookOrientY += fTimeSlice * (fYScale * (3.14159265359f * Asura_Maths::Sign(fYDiff)));
        float fXDiff = Asura_Maths::RadiansToZeroCentredRange(xEuler.x - m_fLookOrientX);
        float fXScale = Asura_Maths::Min(2.0f, 2.0f * (Asura_Maths::Abs(fXDiff) / 0.4f));
        m_fLookOrientX += fTimeSlice * (fXScale * (3.14159265359f * Asura_Maths::Sign(fXDiff)));
        if (Asura_Maths::Abs(fXDiff) > 0.4f)
            m_fLookOrientX += fTimeSlice * (2.0f * (3.14159265359f * Asura_Maths::Sign(fXDiff)));
    } else {
        m_fLookOrientY += Asura_Maths::RadiansToZeroCentredRange(fTimeSlice * (3.14159265359f *
                                                                               xPlayer->GetControlLookHorizontal()));
        float fPitchChange = fTimeSlice * (1.57079632679f * xPlayer->GetControlLookVertical());
        m_fLookOrientX += Asura_Maths::ClampToRange(fPitchChange, -dbg_fCameraTiltLimit, dbg_fCameraTiltLimit);
    }
    if (xPlayer->GetHardLockCameraBehind()) {
        m_fLookOrientY = xPlayer->GetYOrientation();
    } else if (xPlayer->GetLockCameraBehind()) {
        m_fLookOrientY += fTimeSlice * (2.0f * Asura_Maths::RadiansToZeroCentredRange(xPlayer->GetYOrientation() -
                                                                                     m_fLookOrientY));
        m_fLookOrientX += fTimeSlice * (2.0f * Asura_Maths::RadiansToZeroCentredRange(-m_fLookOrientX));
    }
    m_fLookOrientX = Asura_Maths::ClampToRange(m_fLookOrientX, -1.0471976f, dbg_fCameraXConstraintLower);

    Asura_Vector_3 xActorVelocity;
    xPlayer->GetCurrentVelocity(xActorVelocity);
    m_xVelocitySamples[m_uCurrentVelocitySample] = xActorVelocity;
    m_uCurrentVelocitySample = (m_uCurrentVelocitySample + 1) & 3;
    Asura_Vector_3 xSmoothedVelocity(Asura_Maths::ZeroVector3);
    for (unsigned int uSample = 0; uSample < 4; ++uSample)
        xSmoothedVelocity += m_xVelocitySamples[uSample];
    xSmoothedVelocity *= 0.25f;
    xActorVelocity = xSmoothedVelocity;
    float fActorSpeed = xActorVelocity.Normalise();
    float fTheta = m_fLookOrientY;
    if (0.0f != xActorVelocity.x || 0.0f != xActorVelocity.z)
        fTheta = Asura_Maths::ArcTangent(xActorVelocity.x, xActorVelocity.z);
    float fDesiredX = Asura_Maths::RadiansToZeroCentredRange(fTheta - m_fLookOrientY);
    if (fActorSpeed > 0.1f) {
        float fTurn = fTimeSlice * (0.3f * fActorSpeed);
        if (Asura_Maths::Abs(fDesiredX) > 1.57079632679f)
            fDesiredX = Asura_Maths::Sign(fDesiredX) * (3.14159265359f - Asura_Maths::Abs(fDesiredX));
        m_fLookOrientY += fDesiredX * fTurn;
    }
    const Asura_Physics_Object *pxPhysicsObject = xPlayer->GetPhysicsObject();
    float fVelocityUp = Asura_Maths::ArcSine(Asura_Maths::ClampToRange(xActorVelocity.y, -1.0f, 1.0f));
    if (!pxPhysicsObject->IsInContactWithFloor() ||
        Asura_Maths::Abs(Asura_Maths::RadiansToZeroCentredRange(fTheta - m_fLookOrientY)) > 1.57079632679f)
        fVelocityUp = Asura_Maths::Abs(fVelocityUp);
    float fPitchBias = -Asura_Maths::ClampToRange(fVelocityUp, -dbg_fFollowCamPitchLimit, dbg_fFollowCamPitchLimit);
    if (pxPhysicsObject->IsInContactWithFloor()) {
        if (m_fOnGroundTimer < 0.35f) {
            m_fOnGroundTimer += fTimeSlice;
            if (m_fOnGroundTimer >= 0.35f)
                m_bLanding = true;
        }
    } else {
        m_bLanding = false;
        m_fOnGroundTimer = 0.0f;
    }
    if (m_bLanding) {
        if (0.0f == xPlayer->GetControlLookVertical() && fPitchBias - m_fLookOrientX > 0.1f)
            fActorSpeed = 8.0f;
        else
            m_bLanding = false;
    }
    if (fActorSpeed > 0.1f) {
        float fYDiff = Asura_Maths::RadiansToZeroCentredRange(fPitchBias - m_fLookOrientX);
        m_fLookOrientX += fYDiff * Asura_Maths::Min(1.0f, fActorSpeed * fTimeSlice * (fYDiff > 0.0f ? 0.15f : 0.2f));
    }
    float fCameraPitchBias = xPlayer->GetCameraPitchBias();
    if (0.0f != fCameraPitchBias)
        m_fLookOrientX += fTimeSlice * (2.0f * Asura_Maths::RadiansToZeroCentredRange(fCameraPitchBias - m_fLookOrientX));
    Asura_Euler_3 xCamEuler(m_fLookOrientX, m_fLookOrientY, 0.0f);
    xCamEuler.ToMatrix(m_xCameraOrientation);

    m_xTrackingPlayerPos.x = xPlayerPosition.x;
    m_xTrackingPlayerPos.z = xPlayerPosition.z;
    if (m_xTrackingPlayerPos.y >= 999.0f)
        m_xTrackingPlayerPos.y = xPlayerPosition.y;
    float fTargetPlayerY = xPlayerPosition.y;
    if (xPlayer->GetMovementSystem() && xPlayer->GetMovementSystem()->GetCurrentMove()) {
        unsigned int uGlideHash = Simp_Bart_Move_Glide::GetClassHash();
        unsigned int uMoveHash = xPlayer->GetMovementSystem()->GetCurrentMove()->GetHash();
        if (uMoveHash == uGlideHash)
            fTargetPlayerY += 2.0f;
    }
    m_xTrackingPlayerPos.y += (fTargetPlayerY - m_xTrackingPlayerPos.y) * Asura_Maths::Min(1.0f, 3.0f * fTimeSlice);
    m_xTrackingPlayerPos.y = Asura_Maths::ClampToRange(m_xTrackingPlayerPos.y, fTargetPlayerY - 0.5f, 3.0f + fTargetPlayerY);

    Asura_Vector_3 xSafePosition(xPlayerPosition);
    xSafePosition.y -= xPlayer->GetHeightForCamera() - 0.25f;
    m_xCameraPosition = xSafePosition;
    float fTargetHeightOffset = 1.9f - xPlayer->GetHeightForCamera();
    Asura_Vector_3 xIgnorePolePosition(xSafePosition);
    xIgnorePolePosition.y -= fTargetHeightOffset;
    Asura_Vector_3 xCameraDir = Asura_Vector_3(0.0f, 0.0f, -1.0f) * m_xCameraOrientation;
    xIgnorePolePosition += xCameraDir * 4.0f;
    Asura_Vector_3 xOffsetDir = xIgnorePolePosition - xSafePosition;
    float fOffsetLength = xOffsetDir.Normalise();
    float fOldOffSetNear = m_fCurrentOffsetNear;
    MoveCameraOnSpring(xOffsetDir, fOffsetLength, &m_fCurrentOffsetNear, 0x2304);
    Asura_Vector_3 xTrackingDir = m_xTrackingPlayerPos - xPlayerPosition;
    float fTrackingLength = xTrackingDir.Normalise();
    MoveCameraOnSpring(xTrackingDir, fTrackingLength, &fTrackingLength, 0x2104);
    float fMaxFarOffSet = GetDesiredDistance() - 4.0f * m_fCurrentOffsetNear / fOffsetLength;
    if (fOldOffSetNear > m_fCurrentOffsetNear && m_fCurrentOffsetFar < fMaxFarOffSet) {
        m_fCurrentOffsetFar += 4.0f * (fOldOffSetNear - m_fCurrentOffsetNear) / fOffsetLength;
        m_fCurrentOffsetFar = Asura_Maths::Min(m_fCurrentOffsetFar, fMaxFarOffSet);
    }
    MoveCameraOnSpring(xCameraDir, fMaxFarOffSet, &m_fCurrentOffsetFar, 0x2104);
    const Asura_Bounding_Box *xWorldSpaceBB = &pxPhysicsObject->GetBoundingBox();
    if (xWorldSpaceBB->Contains(m_xCameraPosition)) {
        m_xCameraPosition.y = xWorldSpaceBB->MinY;
        m_fCurrentOffsetFar = 0.0f;
    }
    m_xTargetPosition = m_xCameraPosition - xCameraDir * (m_fCurrentOffsetFar + m_fCurrentOffsetNear);
}
#pragma dont_inline reset
// Points the default camera along the given angles and resets its distances, timers and recentring.
void Simp_CameraMode_Default::SetOrient(float fOrientX, float fOrientY)
{
    m_fLookOrientX = fOrientX;
    m_fLookOrientY = fOrientY;
    m_xTrackingPlayerPos.y = 1000.0f;
    m_fCurrentOffsetNear = GetDesiredDistance();
    m_fCurrentOffsetFar = GetDesiredDistance();
    m_fOnGroundTimer = 0.35f;
    m_bLanding = false;
    m_fTimeSinceControlled = 0.75f;
    m_fLeftClearTimer = -0.1f;
    m_fRightClearTimer = -0.1f;
    m_fBlockedTimer = 0.0f;
    m_fTurnSpeed = 0.0f;
    m_fDistance = GetDesiredDistance();
    m_fPitchSpeed = 0.0f;
    m_fYawSpeed = 0.0f;
    m_bRecentring = true;
}

// Lets the spring distance grow back towards the max, then sweeps a small box from the camera along the direction
// by that distance. The distance becomes how far the box got.
void Simp_CameraMode_Default::MoveCameraOnSpring(const Asura_Vector_3 &xDirection, const float fMaximumDistance,
                                                 float *pfCurrentDistance, unsigned short uPhysicsFlagsToIgnore)
{
    float fTimeSlice = Asura_Timers::GetGameTimeSlice();
    if (*pfCurrentDistance < fMaximumDistance)
        *pfCurrentDistance += 8.0f * fTimeSlice;
    *pfCurrentDistance = Asura_Maths::ClampToRange(*pfCurrentDistance, 0.0f, fMaximumDistance);
    Asura_Vector_3 xStartPosition = m_xCameraPosition;
    Asura_Vector_3 xDesiredPosition = m_xCameraPosition + xDirection * *pfCurrentDistance;
    MoveBoxTowards(m_xCameraPosition, xDesiredPosition, uPhysicsFlagsToIgnore);
    PSVECSquareDistance((const Vec *)&m_xCameraPosition, (const Vec *)&xDesiredPosition);
    *pfCurrentDistance = Asura_Maths::ClampToRange((m_xCameraPosition - xStartPosition).Magnitude(), 0.0f,
                                                   fMaximumDistance);
}
// Keeps the camera at the volume's position, pointed at the target.
void Simp_CameraMode_StaticCam::Update()
{
    m_xCameraPosition = m_xStaticCam.m_xPosition;
    LookAtTarget(*this);
}

// Rail camera progress (0..1) along a rail. The target's projection on the player rail if the volume uses one,
// otherwise on the camera rail.
inline float Simp_CameraMode_RailCam::GetRailProgress(const Asura_Vector_3 &xPosition) const
{
    if (m_xShared.m_uFlags & 8)
        return GetProgressAlongLine(xPosition, m_xRailCam.m_xPlayerRailStart, m_xRailCam.m_xPlayerRailEnd);
    return GetProgressAlongLine(xPosition, m_xRailCam.m_xCameraRailStart, m_xRailCam.m_xCameraRailEnd);
}

// How far along a line a point projects (0 at the start, 1 at the end), clamped to the line.
inline float Simp_CameraMode_RailCam::GetProgressAlongLine(const Asura_Vector_3 &xPoint, const Asura_Vector_3 &xStart,
                                                           const Asura_Vector_3 &xEnd)
{
    Asura_Vector_3 xToPoint = xPoint - xStart;
    Asura_Vector_3 xLine = xEnd - xStart;
    float fLengthSq = xLine.MagnitudeSquared();
    float fProgress;
    if (fLengthSq <= 0.000001f)
        fProgress = 0.0f;
    else
        fProgress = Asura_Maths::ClampToRange((xToPoint * xLine) / fLengthSq, 0.0f, 1.0f);
    return fProgress;
}

// Slides the camera along its rail by the target's progress along the player rail (or the camera rail), then
// offsets it sideways by the smoothed perpendicular distance, up to the volume's radius.
void Simp_CameraMode_RailCam::Update()
{
    const Asura_Vector_3 &xTarget = m_xTargetPosition;
    float fLambda = GetRailProgress(xTarget);
    Asura_Vector_3 xRail = m_xRailCam.m_xCameraRailEnd - m_xRailCam.m_xCameraRailStart;
    m_xCameraPosition = m_xRailCam.m_xCameraRailStart + xRail * fLambda;
    float fHalfWidth = m_xRailCam.m_fRadius;
    if (fHalfWidth > 0.0f) {
        Asura_Vector_3 xUpward(0.0f, -1.0f, 0.0f);
        Asura_Vector_3 xPerp = xUpward ^ xRail;
        float fOffset = xPerp.Normalise();
        if (0.0f != fOffset) {
            Asura_Vector_3 xCamToTarget = (m_xTargetPosition + m_xTargetOffset) - m_xCameraPosition;
            float fPerpDist = SmoothPerpDist(xCamToTarget * xPerp);
            m_xCameraPosition += xPerp * Asura_Maths::ClampToRange(fPerpDist, -fHalfWidth, fHalfWidth);
        }
    }
    LookAtTarget(*this);
}

// Eases the perpendicular distance in and out around the volume's radius (within 0.4 of it, or the radius itself
// if smaller) so the camera doesn't stop dead at the edge.
#pragma auto_inline off
float Simp_CameraMode_RailCam::SmoothPerpDist(float fDist) const
{
    float fHalfWidth = m_xRailCam.m_fRadius;
    if (fHalfWidth <= 0.0f)
        return fDist;
    float fAbsPerp = Asura_Maths::Abs(fDist);
    float fDelta = 0.4f;
    if (fDelta > fHalfWidth)
        fDelta = fHalfWidth;
    float fHMinus = fHalfWidth - fDelta;
    float fHPlus = fHalfWidth + fDelta;
    if (fAbsPerp < fHMinus || fAbsPerp > fHPlus)
        return fDist;
    float fY0 = fHalfWidth - fHPlus * fHPlus / (4.0f * fDelta);
    float fY1 = 1.0f + fHMinus / (2.0f * fDelta);
    float fY = fY0 + fAbsPerp * fY1 - fAbsPerp * fAbsPerp / (4.0f * fDelta);
    float fSign = fDist >= 0.0f ? 1.0f : -1.0f;
    return fY * fSign;
}
#pragma auto_inline reset

// Spiral camera: placed on its rail by the target's progress, swung around the target to the spiral offset on the
// side the volume asks for (rail height kept), then pulled back in to the radius.
void Simp_CameraMode_SpiralCam::Update()
{
    const Asura_Vector_3 &xTarget = m_xTargetPosition;
    float fLambda = GetRailProgress(xTarget);
    Asura_Vector_3 xRail = m_xRailCam.m_xCameraRailEnd - m_xRailCam.m_xCameraRailStart;
    m_xCameraPosition = m_xRailCam.m_xCameraRailStart + xRail * fLambda;
    Asura_Vector_3 xUpward(0.0f, -1.0f, 0.0f);
    Asura_Vector_3 xTargetToCam = m_xCameraPosition - xTarget;
    Asura_Vector_3 xTargetToCamHoriz = xTargetToCam;
    xTargetToCamHoriz.y = 0.0f;
    float fDistanceHoriz = xTargetToCamHoriz.Normalise();
    xTargetToCam.Normalise();
    Asura_Vector_3 xPerp = xUpward ^ xTargetToCam;
    if (!(m_xShared.m_uFlags & 0x20))
        xPerp *= -1.0f;
    if (0.0f != xPerp.Normalise()) {
        float fCameraY = m_xCameraPosition.y;
        m_xCameraPosition = xTarget + xPerp * m_xRailCam.m_fSpiralTargetOffset;
        m_xCameraPosition.y = fCameraY;
        LookAtTarget(*this);
        m_xLookOrientation = m_xCameraOrientation;
        float fRadius = m_xRailCam.m_fRadius;
        if (fDistanceHoriz > fRadius) {
            m_xCameraPosition += xTargetToCamHoriz * (fDistanceHoriz - fRadius);
            m_xCameraPosition.y = fCameraY;
        }
    }
    LookAtTarget(*this);
}

// If the volume asks for it, forces a cut once the camera strays (on the ground plane) more than the radius plus
// half a unit from its rail.
bool Simp_CameraMode_SpiralCam::IsCutForced(const Asura_Vector_3 &xPosition) const
{
    if (!(m_xShared.m_uFlags & 0x40))
        return false;
    float fLambda = GetProgressAlongLine(xPosition, m_xRailCam.m_xCameraRailStart, m_xRailCam.m_xCameraRailEnd);
    Asura_Vector_3 xRail = m_xRailCam.m_xCameraRailEnd - m_xRailCam.m_xCameraRailStart;
    Asura_Vector_3 xRailPos = m_xRailCam.m_xCameraRailStart + xRail * fLambda;
    Asura_Vector_3 xI(xPosition.x, 0.0f, xPosition.z);
    Asura_Vector_3 xR(xRailPos.x, 0.0f, xRailPos.z);
    Asura_Vector_3 xJ = xI - xR;
    float fSpiralRadius = 0.5f + m_xRailCam.m_fRadius;
    float fR2 = fSpiralRadius * fSpiralRadius;
    float fJJ = xJ.MagnitudeSquared();
    if (fJJ > fR2)
        return true;
    return false;
}

// Debug fly cam starts where the game camera is.
Simp_CameraMode_DebugFlyCam::Simp_CameraMode_DebugFlyCam(const Simp_GameCamera &xParent) : Simp_CameraMode(xParent)
{
    Asura_Vector_3 xPosition = xParent.m_xFinalPosition;
    m_xCameraPosition = xPosition;
    Asura_Matrix_3x3 xOrientation = xParent.m_xFinalOrientation;
    m_xCameraOrientation = xOrientation;
}

// Turns the debug fly cam with the look stick (pitch limited) and flies it with the movement stick.
void Simp_CameraMode_DebugFlyCam::Update()
{
    float fTimeSlice = Asura_Timers::GetGameTimeSlice();
    Simp_Player_ControlData *pxControlData = m_xParent->GetControlData();
    Asura_Euler_3 xOriEuler;
    xOriEuler.FromMatrix(m_xCameraOrientation);
    xOriEuler.x = Asura_Maths::ClampToRange(xOriEuler.x - fTimeSlice * (1.57079632679f * pxControlData->m_fLookVertical),
                                         -dbg_fCameraTiltLimit, dbg_fCameraTiltLimit);
    xOriEuler.y = Asura_Maths::RadiansToZeroCentredRange(xOriEuler.y + fTimeSlice * (3.14159265359f *
                                                                                pxControlData->m_fLookHorizontal));
    xOriEuler.ToMatrix(m_xCameraOrientation);
    Asura_Vector_3 xPosDelta(pxControlData->m_xDirection.x, 0.0f, pxControlData->m_xDirection.y);
    float fFlySpeed = Simp_ClientEntity_Player::s_fFlySpeed;
    float fScale = fTimeSlice * fFlySpeed;
    xPosDelta = xPosDelta * m_xCameraOrientation;
    xPosDelta *= fScale;
    m_xCameraPosition += xPosDelta;
}

// Volume's field of view if bit 1 of its flags is set, else the default. In widescreen split screen the
// horizontal view is widened from 4:3.
float Simp_CameraMode_Shared::GetFOV() const
{
    float fFOV;
    if (m_xShared.m_uFlags & 2)
        fFOV = m_xShared.m_fFOV;
    else
        fFOV = Simp_GameCamera::GetDefaultFOV();
    if (Asura_Camera::s_bIsWidescreen && Simp_Settings::s_eGameType == 5)
        return 2.0f * Asura_Maths::ArcTangent(1.3333335f * (float)tan(0.5f * fFOV), 1.0f);
    return fFOV;
}

// Sets up the glide camera behind Bart (or along the game camera's current orientation).
Simp_CameraMode_BartWings::Simp_CameraMode_BartWings(const Simp_GameCamera &xParent, bool bUsePlayerOrientation)
    : Simp_CameraMode_Shared(xParent), m_fLookOrientX(0.0f), m_fLookOrientY(0.0f), m_fCurrentOffsetNear(4.0f),
      m_fCurrentOffsetFar(GetDesiredDistance() - 4.0f), m_uCurrentVelocitySample(0)
{
    for (unsigned int uSample = 0; uSample < 4; ++uSample)
        m_xVelocitySamples[uSample].Zero();
    m_xShared.m_fLookAtOffset = 1.7f;
    m_xShared.m_iType = TYPE_BARTWINGS_CAM;
    m_xShared.m_uFlags = 0;
    const Simp_ClientEntity_Player *xPlayer = GetPlayer();
    if (bUsePlayerOrientation) {
        m_fLookOrientX = 0.0f;
        m_fLookOrientY = xPlayer->GetYOrientation();
    } else {
        Asura_Euler_3 xEuler;
        Asura_Matrix_3x3 xOri = m_xParent->m_xFinalOrientation;
        xEuler.FromMatrix(xOri);
        m_fLookOrientX = xEuler.x;
        m_fLookOrientY = xEuler.y;
    }
}

// Turns the glide camera after Bart's heading and smoothed velocity, then springs it back from him.
void Simp_CameraMode_BartWings::Update()
{
    Simp_ClientEntity_Player *xPlayer = GetPlayer();
    const Asura_Vector_3 &xPlayerPosition = *xPlayer->GetCurrentPosition();
    float fTimeSlice = Asura_Timers::GetGameTimeSlice();
    m_fLookOrientY += fTimeSlice * (2.0f * Asura_Maths::RadiansToZeroCentredRange(xPlayer->GetYOrientation() -
                                                                                 m_fLookOrientY));
    m_fLookOrientX += fTimeSlice * (2.0f * Asura_Maths::RadiansToZeroCentredRange(-m_fLookOrientX));
    m_fLookOrientX = Asura_Maths::ClampToRange(m_fLookOrientX, -1.0471976f, dbg_fCameraXConstraintLower);

    Asura_Vector_3 xActorVelocity;
    xPlayer->GetCurrentVelocity(xActorVelocity);
    m_xVelocitySamples[m_uCurrentVelocitySample] = xActorVelocity;
    m_uCurrentVelocitySample = (m_uCurrentVelocitySample + 1) & 3;
    Asura_Vector_3 xSmoothedVelocity(Asura_Maths::ZeroVector3);
    for (unsigned int uSample = 0; uSample < 4; ++uSample)
        xSmoothedVelocity += m_xVelocitySamples[uSample];
    xSmoothedVelocity *= 0.25f;
    xActorVelocity = xSmoothedVelocity;
    float fActorSpeed = xActorVelocity.Normalise();
    if (fActorSpeed > 0.1f) {
        Asura_Matrix_3x3 xActorVelocityOrientation;
        Asura_Maths::OrientationFromDirection(xActorVelocityOrientation, xActorVelocity);
        Asura_Euler_3 xActorVelocityEuler;
        xActorVelocityEuler.FromMatrix(xActorVelocityOrientation);
        float fTurn = fTimeSlice * (0.3f * fActorSpeed);
        float fYDiff = Asura_Maths::RadiansToZeroCentredRange(xActorVelocityEuler.y - m_fLookOrientY);
        if (Asura_Maths::Abs(fYDiff) > 1.57079632679f)
            fYDiff = Asura_Maths::Sign(fYDiff) * (3.14159265359f - Asura_Maths::Abs(fYDiff));
        m_fLookOrientY += fYDiff * fTurn;
        float fXDiff = Asura_Maths::RadiansToZeroCentredRange(xActorVelocityEuler.x - m_fLookOrientX);
        m_fLookOrientX += fXDiff * fTurn;
    }
    if (0.0f != xPlayer->GetCameraPitchBias())
        m_fLookOrientX += fTimeSlice * (2.0f * Asura_Maths::RadiansToZeroCentredRange(xPlayer->GetCameraPitchBias() -
                                                                                     m_fLookOrientX));
    Asura_Euler_3 xCamEuler(m_fLookOrientX, m_fLookOrientY, 0.0f);
    xCamEuler.ToMatrix(m_xCameraOrientation);

    unsigned short usFlagsToIgnore = Simp_Physics::GetDefaultFlagsOfPolysToIgnore();
    Asura_Physics_Object *pxPhysicsObject = xPlayer->GetPhysicsObject();
    const Asura_Bounding_Box &xCollisionBB = pxPhysicsObject->GetCollisionObject()->GetBoundingBox();
    Asura_Vector_3 xSafePosition = xPlayerPosition;
    xSafePosition.y += 0.25f + xCollisionBB.MinY;
    m_xCameraPosition = xSafePosition;
    float fPoleOffset = 1.0f + xCollisionBB.MinY;
    Asura_Vector_3 xIgnorePolePosition(xSafePosition);
    xIgnorePolePosition.y -= fPoleOffset;
    Asura_Vector_3 xCameraDir = Asura_Vector_3(0.0f, 0.0f, -1.0f) * m_xCameraOrientation;
    xIgnorePolePosition += xCameraDir * 4.0f;
    Asura_Vector_3 xOffsetDir = xIgnorePolePosition - xSafePosition;
    float fOffsetLength = xOffsetDir.Normalise();
    float fOldOffSetNear = m_fCurrentOffsetNear;
    MoveCameraOnSpring(xOffsetDir, fOffsetLength, &m_fCurrentOffsetNear, usFlagsToIgnore | 0x200);
    float fMaxFarOffSet = GetDesiredDistance() - 4.0f * m_fCurrentOffsetNear / fOffsetLength;
    if (fOldOffSetNear > m_fCurrentOffsetNear && m_fCurrentOffsetFar < fMaxFarOffSet) {
        m_fCurrentOffsetFar += 4.0f * (fOldOffSetNear - m_fCurrentOffsetNear) / fOffsetLength;
        m_fCurrentOffsetFar = Asura_Maths::Min(m_fCurrentOffsetFar, fMaxFarOffSet);
    }
    MoveCameraOnSpring(xCameraDir, fMaxFarOffSet, &m_fCurrentOffsetFar, usFlagsToIgnore);
    const Asura_Bounding_Box &xWorldSpaceBB = pxPhysicsObject->GetBoundingBox();
    if (xWorldSpaceBB.Contains(m_xCameraPosition)) {
        m_xCameraPosition.y = xWorldSpaceBB.MinY;
        m_fCurrentOffsetFar = 0.0f;
    }
    m_xTargetPosition = m_xCameraPosition - xCameraDir * (m_fCurrentOffsetFar + m_fCurrentOffsetNear);
}

// Lets the spring distance grow back towards the max, then sweeps a small box from the camera along the direction
// by that distance. The distance becomes how far the box got.
inline void Simp_CameraMode_BartWings::MoveCameraOnSpring(const Asura_Vector_3 &xDirection, const float fMaximumDistance,
                                                          float *pfCurrentDistance, unsigned short uPhysicsFlagsToIgnore)
{
    float fTimeSlice = Asura_Timers::GetGameTimeSlice();
    if (*pfCurrentDistance < fMaximumDistance) {
        *pfCurrentDistance += 8.0f * fTimeSlice;
        *pfCurrentDistance = Asura_Maths::ClampToRange(*pfCurrentDistance, 0.0f, fMaximumDistance);
    }
    Asura_Vector_3 xStartPosition = m_xCameraPosition;
    Asura_Vector_3 xDesiredPosition = m_xCameraPosition + xDirection * *pfCurrentDistance;
    MoveBoxTowards(m_xCameraPosition, xDesiredPosition, uPhysicsFlagsToIgnore);
    PSVECSquareDistance((const Vec *)&m_xCameraPosition, (const Vec *)&xDesiredPosition);
    *pfCurrentDistance = Asura_Maths::ClampToRange((m_xCameraPosition - xStartPosition).Magnitude(), 0.0f,
                                                   fMaximumDistance);
}

inline bool Simp_CameraMode::IsEnabledFullScreenChatCam() const
{
    return false;
}

inline bool Simp_CameraMode::IsCutForced(const Asura_Vector_3 &) const
{
    return false;
}

inline Asura_Matrix_3x3 *Simp_CameraMode::GetLookOrientation() const
{
    return (Asura_Matrix_3x3 *)&m_xCameraOrientation;
}

// The look-at offset is enabled by bit 7 of the volume's flags.
inline bool Simp_CameraMode_Shared::IsEnabledOverrideLookAtOffset() const
{
    return (m_xShared.m_uFlags >> 7) & 1;
}

// Volume's target if bit 2 of its flags is set, otherwise the game camera's.
inline unsigned int Simp_CameraMode_Shared::GetTarget() const
{
    if (m_xShared.m_uFlags & 4)
        return m_xShared.m_uTarget;
    return m_xParent->GetDefaultTarget();
}

inline float Simp_CameraMode_Shared::GetLookAtOffset() const
{
    if (IsEnabledOverrideLookAtOffset())
        return m_xShared.m_fLookAtOffset;
    return 0.0f;
}

inline CameraType Simp_CameraMode_Shared::GetType() const
{
    return (CameraType)m_xShared.m_iType;
}

inline void Simp_CameraMode_Shared::SetData(const Simp_CameraVolumeData &xData)
{
    m_xShared = xData.m_xShared;
}

inline Asura_Matrix_3x3 *Simp_CameraMode_SpiralCam::GetLookOrientation() const
{
    return (Asura_Matrix_3x3 *)&m_xLookOrientation;
}

inline void Simp_CameraMode_SpiralCam::SetData(const Simp_CameraVolumeData &xData)
{
    m_xShared = xData.m_xShared;
    m_xRailCam = xData.m_xRailCam;
}

inline void Simp_CameraMode_RailCam::SetData(const Simp_CameraVolumeData &xData)
{
    m_xShared = xData.m_xShared;
    m_xRailCam = xData.m_xRailCam;
}

inline void Simp_CameraMode_StaticCam::SetData(const Simp_CameraVolumeData &xData)
{
    m_xShared = xData.m_xShared;
    m_xStaticCam = xData.m_xStaticCam;
}

// The full-screen chat camera is enabled by bit 9 of the volume's flags.
inline bool Simp_CameraMode_ChatCam::IsEnabledFullScreenChatCam() const
{
    return (m_xShared.m_uFlags >> 9) & 1;
}

inline void Simp_CameraMode_ChatCam::SetData(const Simp_CameraVolumeData &xData)
{
    Simp_CameraMode_FixedAngle::SetData(xData);
}

inline void Simp_CameraMode_FixedAngle::SetData(const Simp_CameraVolumeData &xData)
{
    m_xShared = xData.m_xShared;
    m_xFixedAngle = xData.m_xFixedAngle;
}

inline CameraType Simp_CameraMode_HandOfBuddhaCam::GetType() const
{
    return TYPE_HOB_CAM;
}

inline void Simp_CameraMode_HandOfBuddhaCam::SetData(const Simp_CameraVolumeData &xData)
{
    Simp_CameraMode_FixedAngle::SetData(xData);
}

// Game camera's default field of view.
inline float Simp_CameraMode::GetFOV() const
{
    return Simp_GameCamera::GetDefaultFOV();
}

inline CameraType Simp_CameraMode::GetType() const
{
    return NUM_CAMERA_TYPES;
}

