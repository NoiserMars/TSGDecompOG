// TSG game camera, one per player. The camera volume the player's in picks the mode; modes blend into one camera
// pos; shakes applied; each player gets their share of the screen (fullscreen chat cam and the Wii Moments take
// the whole screen).
// NOTE: the original is compiled with code generation deferred to the end of the file (-ipa file).
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_GameCamera.h"
#include "Simp_CameraMode.h"
#include "Simp_CameraVolumeData.h"
#include "Simp_CameraShake.h"
#include "Simp_ClientEntity_Player.h"
#include "Simp_Game_Core.h"
#include "Simp_Settings.h"
#include "Simp_ClientEntity_CameraVolume.h"
#include "Asura_Render.h"
#include "Asura_Camera.h"
#include "Asura_Maths.h"
#include "Asura_Maths_Scalar.h"
#include "Asura_Vector_3.h"
#include "Asura_Euler_3_FromMatrix.h"
#include "Asura_Entity_Renderable.h"
#include "Asura_CombinedList.h"   // Asura_Entity_Renderable::FindEntity

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Default horizontal FOV in degrees, by widescreen flag and camera count (one or two).
static const float dbg_aafFOVs[2][2] = {{46.826f, 24.433f}, {60.0f, 32.204f}};

// Simp_CameraMode's header inline GetFOV, i.e. the default field of view.
// NOTE: defined here, where the original emits a copy of it.
inline float Simp_CameraMode::GetFOV() const
{
    return Simp_GameCamera::GetDefaultFOV();
}

// No camera index yet, final position/orientation at the origin, not detached, no snap, fullscreen chat camera off
// and four idle shakes. Then the mode list's parent.
Simp_GameCamera::Simp_GameCamera(const Simp_ClientEntity_Player &xPlayer)
    : m_xPlayer(const_cast<Simp_ClientEntity_Player *>(&xPlayer)), m_iCameraIndex(0),
      m_xFinalPosition(Asura_Maths::ZeroVector3), m_xFinalOrientation(Asura_Maths::IdentityMatrix3x3),
      m_bDetached(false), m_bSnapNextUpdate(false), m_bFullscreenChatCamWasActive(false)
{
    m_xModeList.m_pxParent = this;
}

// Releases the modes and stops the shakes.
Simp_GameCamera::~Simp_GameCamera()
{
    m_xModeList.Reset();
    for (unsigned int u = 0; u < 4; u++)
        m_axCameraShakes[u].m_bActive = false;
    m_bFullscreenChatCamWasActive = false;
}

// Camera volume, then the modes, then the camera.
bool Simp_GameCamera::Update()
{
    bool bInVolume = UpdateCameraVolume();
    m_xModeList.Update();
    SetCamera();
    return bInVolume;
}

// Player's camera volume picks the mode. New volume -> swap to (or create) its mode, interpolating if the volume
// allows it. Same volume keeps interpolating at its reset time. No volume -> default mode.
// Entering or leaving a type-6 volume (always interpolates, resets at once) fades the player's camera out, and the
// snap flag makes the next update immediate.
bool Simp_GameCamera::UpdateCameraVolume()
{
    Asura_Vector_3 xCamVolPos = m_xPlayer->GetPlayerPosition();
    Asura_ClientEntity_CameraVolume *pxVolume = 0;
    if (!m_bDetached) {
        // NOTE: the player's guid is read before the current volume's, as in the original.
        unsigned int uPlayerGuid = m_xPlayer->Guid;
        pxVolume = Asura_ClientEntity_CameraVolume::FindVolume(
            xCamVolPos, GetCameraMode() ? GetCameraMode()->GetCameraVolumeGuid() : -1, uPlayerGuid);
    }

    if (pxVolume) {
        unsigned int uCurrentVolume = GetCameraMode() ? GetCameraMode()->GetCameraVolumeGuid() : -1;
        unsigned int uNewVolume = pxVolume->GetGuid();
        const Simp_CameraVolumeData &xData = ((Simp_ClientEntity_CameraVolume *)pxVolume)->GetProperty();
        if (uCurrentVolume != uNewVolume) {
            bool bInterpolate = xData.m_xShared.m_iType == TYPE_HOB_CAM ||
                                (xData.ShouldInterpolateFrom(uCurrentVolume) && !m_bSnapNextUpdate);
            if (xData.m_xShared.m_iType == TYPE_HOB_CAM)
                Simp_Game_Core::FadeOut(Simp_Game_Core::GetCameraIDFromGuid(m_xPlayer->Guid), 0.5f);
            if (!m_xModeList.TrySwapModes(uNewVolume, bInterpolate)) {
                Simp_CameraMode *pxNewMode = Simp_CameraMode::Create(*this, xData, uNewVolume);
                m_xModeList.AddNewMode(pxNewMode, bInterpolate);
            }
        } else {
            float fTimeToReset = 1.0f;
            if (xData.m_xShared.m_uFlags & 1)
                fTimeToReset = xData.m_xShared.m_fTimeToReset;
            if (xData.m_xShared.m_iType == TYPE_HOB_CAM)
                fTimeToReset = 1.0f;
            if (m_bSnapNextUpdate || fTimeToReset <= 0.0f)
                fTimeToReset = 0.00001f;
            m_xModeList.UpdateInterpolation(fTimeToReset);
        }
    } else if (!GetCameraMode()) {
        m_xModeList.AddNewMode(new Simp_CameraMode_Default(*this, true), true);
    } else if ((GetCameraMode() ? GetCameraMode()->GetCameraVolumeGuid() : -1) != 999) {
        if (GetCameraMode()->GetType() == TYPE_HOB_CAM)
            Simp_Game_Core::FadeOut(Simp_Game_Core::GetCameraIDFromGuid(m_xPlayer->Guid), 0.5f);
        bool bInterpolate = GetCameraMode()->GetType() == TYPE_HOB_CAM || !m_bSnapNextUpdate;
        if (!m_xModeList.TrySwapModes(999, bInterpolate))
            m_xModeList.AddNewMode(new Simp_CameraMode_Default(*this, true), bInterpolate);
    } else {
        float fTimeToReset = m_bSnapNextUpdate ? 0.00001f : 1.0f;
        m_xModeList.UpdateInterpolation(fTimeToReset);
    }

    m_bSnapNextUpdate = false;
    return true;
}

// Player's guid.
unsigned int Simp_GameCamera::GetDefaultTarget() const
{
    return m_xPlayer->Guid;
}

// Sets the camera from one mode's position, orientation and field of view.
inline void Simp_GameCamera::SetCameraFromMode(Simp_CameraMode *pxMode)
{
    if (pxMode)
        SetCamera(pxMode->m_xCameraPosition, pxMode->m_xCameraOrientation, pxMode->GetFOV(), false);
}

// Nothing while a cutscene owns the camera. Debug fly cam wins. Current mode still blending in: camera looks
// along the interpolated positions unless the mode forces a cut. Otherwise the current mode.
void Simp_GameCamera::SetCamera()
{
    if (Asura_Render::s_bCutsceneHasCameraControl)
        return;

    // NOTE: the mode list is read directly, as the original build needs.
    Simp_CameraMode *pxDebugCam = m_xModeList.m_apxMode[4];
    Simp_CameraMode *pxCurrentCam = m_xModeList.m_apxMode[0];
    if (pxDebugCam) {
        SetCameraFromMode(pxDebugCam);
    } else if (pxCurrentCam && pxCurrentCam->m_fInterpolationWeight < 1.0f) {
        Asura_Vector_3 xPosition;
        m_xModeList.GetInterpolatedPosition(xPosition);
        Asura_Vector_3 xLookAtPosition;
        m_xModeList.GetInterpolatedLookAtPosition(xLookAtPosition);
        Asura_Vector_3 xDirection = xLookAtPosition - xPosition;
        float fDistance = xDirection.Normalise();
        Asura_Matrix_3x3 xOriMat;
        if (0.0f == fDistance)
            xOriMat = Asura_Maths::IdentityMatrix3x3;
        else
            Asura_Maths::OrientationFromDirection(xOriMat, xDirection);
        bool bForceFOV = false;
        float fFOV = 0.0f;
        m_xModeList.GetInterpolatedFOV(fFOV, bForceFOV);
        if (pxCurrentCam->IsCutForced(xPosition)) {
            m_xModeList.ResetBlended(true);
            SetCameraFromMode(pxCurrentCam);
        } else {
            SetCamera(xPosition, xOriMat, fFOV, bForceFOV);
        }
    } else if (pxCurrentCam) {
        SetCameraFromMode(pxCurrentCam);
    }
}

// Shakes move a copy of the camera, and that copy is this player's camera. FOV updates when forced or when it
// moves by > half a degree; viewport = this player's share of the screen. Fullscreen chat cam (and the Wii
// Moments) get the whole screen, with a FOV refresh when it starts or ends.
void Simp_GameCamera::SetCamera(const Asura_Vector_3 &xPos, const Asura_Matrix_3x3 &xOriMat, const float fFOV,
                                const bool bForceFOV)
{
    Asura_Vector_3 xPosition = xPos;
    Asura_Matrix_3x3 xOrientation = xOriMat;
    for (unsigned int u = 0; u < 4; u++) {
        m_axCameraShakes[u].Update(&xPosition);
        m_axCameraShakes[u].Apply(&xOrientation);
    }

    Asura_Camera::SetCameraIndex(m_iCameraIndex);
    Asura_Camera::SetPosition(xPosition);
    Asura_Camera::SetOrientation(xOrientation);

    float fChange = fFOV - 2.0f * Asura_Camera::s_pxCurrentCamera->HalfFieldOfViewX;
    float fNumLocalPlayers = (float)(IsFullscreenChatCamActive() ? 1 :
                                     Simp_Settings::IsWiiMoment() ? 1 : Simp_Settings::s_uNumberOfLocalPlayers);
    if (bForceFOV || Asura_Maths::Abs(fChange) > 0.0087266462f ||
        m_bFullscreenChatCamWasActive != IsFullscreenChatCamActive())
        Asura_Camera::SetHorizontalFieldOfView(fFOV, fNumLocalPlayers == 1.0f ? 1.0f : 0.5f);

    float fIndex = (float)(IsFullscreenChatCamActive() ? 0 : m_iCameraIndex);
    Asura_ViewingArea xVA;
    xVA.XOffset = 0.5f * fIndex;
    xVA.YOffset = 0.0f;
    xVA.Width = 1.0f / fNumLocalPlayers;
    xVA.Height = 1.0f;
    Asura_Camera::SetViewingArea(xVA);

    // NOTE: both are copied through temporaries, as in the original.
    m_xFinalPosition = Asura_Vector_3(xPos);
    m_xFinalOrientation = Asura_Matrix_3x3(xOriMat);
    m_bFullscreenChatCamWasActive = IsFullscreenChatCamActive();
}

Simp_Player_ControlData *Simp_GameCamera::GetControlData() const
{
    return m_xPlayer->GetControlData();
}

// Current mode's look orientation as Euler angles, else zero.
Asura_Euler_3 Simp_GameCamera::GetCameraLookOrient() const
{
    Simp_CameraMode *pxCurrent = GetCameraMode();
    if (pxCurrent) {
        Asura_Euler_3 xCamEuler;
        xCamEuler.FromMatrix(*pxCurrent->GetLookOrientation());
        return xCamEuler;
    }
    return Asura_Maths::ZeroEuler3;
}

// Creates a default mode if there isn't one, then every default mode takes the orientation.
void Simp_GameCamera::SetDefaultCameraOrient(float fOrientX, float fOrientY)
{
    if (!GetCameraMode())
        m_xModeList.AddNewMode(new Simp_CameraMode_Default(*this, true), true);
    for (int i = 0; i < m_xModeList.m_iNumActiveBlendedModes; i++) {
        Simp_CameraMode *pxDefaultCamera = m_xModeList.m_apxMode[i];
        if (pxDefaultCamera->GetType() == TYPE_DEFAULT_CAM)
            ((Simp_CameraMode_Default *)pxDefaultCamera)->SetOrient(fOrientX, fOrientY);
    }
}

// Camera type 5.
bool Simp_GameCamera::IsDefaultCameraActive() const
{
    Simp_CameraMode *pxCurrent = GetCameraMode();
    return pxCurrent ? pxCurrent->GetType() == TYPE_DEFAULT_CAM : false;
}

// Camera type 1.
bool Simp_GameCamera::IsStaticCameraActive() const
{
    Simp_CameraMode *pxCurrent = GetCameraMode();
    return pxCurrent ? pxCurrent->GetType() == TYPE_STATIC_CAM : false;
}

// Camera type 0.
bool Simp_GameCamera::IsFixedCameraActive() const
{
    Simp_CameraMode *pxCurrent = GetCameraMode();
    return pxCurrent ? pxCurrent->GetType() == TYPE_FIXED_ANGLE : false;
}

// Type-4 mode with its fullscreen chat camera enabled.
bool Simp_GameCamera::IsFullscreenChatCamActive() const
{
    Simp_CameraMode *pxCurrent = GetCameraMode();
    if (pxCurrent && pxCurrent->GetType() == TYPE_CHAT_CAM)
        return pxCurrent->IsEnabledFullScreenChatCam();
    return false;
}

// Final orientation turned about the vertical axis only (heading kept, pitch and roll cleared).
void Simp_GameCamera::GetFlatCameraOri(Asura_Matrix_3x3 &xMatrix) const
{
    Asura_Euler_3 xEuler;
    xEuler.FromMatrix(m_xFinalOrientation);
    xEuler.x = xEuler.z = 0.0f;
    xEuler.ToMatrix(xMatrix);
}

// Default FOV, by widescreen flag and camera count.
// NOTE: the original is compiled with dead-assignment removal off here.
#pragma push
#pragma opt_dead_assignments off
float Simp_GameCamera::GetDefaultFOV()
{
    return Asura_Maths::DegToRad(dbg_aafFOVs[Asura_Camera::s_bIsWidescreen][Asura_Camera::GetNumberOfCameras() - 1]);
}
#pragma pop

// Starts a shake in the first idle slot, from an entity within fMaxDist of the camera.
void Simp_GameCamera::StartShake(const float fAmplitude, const float fFrequency, const float fDuration,
                                 const unsigned int uSourceGuid, const float fMaxDist)
{
    Asura_Vector_3 xCameraPosition = m_xFinalPosition;
    Asura_Entity_Renderable *pxRenderableEntity = Asura_Entity_Renderable::FindEntity(uSourceGuid);
    if (pxRenderableEntity && (*pxRenderableEntity->GetCurrentPosition() - xCameraPosition).Magnitude() < fMaxDist) {
        unsigned int uSlot = 0xffffffff;
        for (unsigned int u = 0; u < 4; u++) {
            if (!m_axCameraShakes[u].m_bActive) {
                uSlot = u;
                break;
            }
        }
        if (uSlot != 0xffffffff)
            m_axCameraShakes[uSlot].Start(fAmplitude, fFrequency, fDuration, uSourceGuid, fMaxDist);
    }
}

// Same, but from a fixed position.
void Simp_GameCamera::StartShake(const float fAmplitude, const float fFrequency, const float fDuration,
                                 const Asura_Vector_3 &xSourcePosition, const float fMaxDist)
{
    Asura_Vector_3 xCameraPosition = m_xFinalPosition;
    if ((xSourcePosition - xCameraPosition).Magnitude() < fMaxDist) {
        unsigned int uSlot = 0xffffffff;
        for (unsigned int u = 0; u < 4; u++) {
            if (!m_axCameraShakes[u].m_bActive) {
                uSlot = u;
                break;
            }
        }
        if (uSlot != 0xffffffff)
            m_axCameraShakes[uSlot].Start(fAmplitude, fFrequency, fDuration, xSourcePosition, fMaxDist);
    }
}
