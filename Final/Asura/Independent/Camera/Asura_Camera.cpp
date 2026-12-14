// Engine camera. Up to four cameras (one per split-screen view), each with pos, orientation, FOV and viewing area;
// also the screen aspect ratio and projection of world positions onto the screen.
// NOTE: the maths functions are declared free of side effects, so the current camera pointer stays loaded across their
// calls as it does in the original.
extern "C" {
double tan(double x) __attribute__((const));
double cos(double x) __attribute__((const));
double sin(double x) __attribute__((const));
double atan2(double y, double x) __attribute__((const));
double asin(double x) __attribute__((const));
}
#include "Asura_MemoryManagement_System.h"
#include "Asura_Camera.h"
#include "MSL_math.h"
#include "RVL_Mtx.h"
#include "Asura_Render.h"
#include "Asura_Viewport.h"
#include "Asura_Euler_3_FromMatrix.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_CameraData Asura_Camera::s_axCameraStorage[4];
Asura_CameraData *Asura_Camera::s_pxCurrentCamera = &Asura_Camera::s_axCameraStorage[0];
int Asura_Camera::s_iNumberOfCameras = 1;
unsigned int Asura_Camera::s_uCameraIndex = 0xffff;
unsigned char Asura_Camera::s_ucCameraIndexBitFlag;
float Asura_Camera::s_fPhysicalScreenXOverYAspectRatio = 4.0f / 3.0f;
bool Asura_Camera::s_bIsWidescreen;
bool Asura_Camera::s_bCameraHasChanged = true;
float Asura_Camera::s_fOneOverTanHalfStandardFOV = 1.3032254f;
Asura_Frustum_Planes Asura_Camera::s_xFrustumPlanes(4);

// Sets the vertical FOV, derives the horizontal one.
inline void Asura_Camera::SetVerticalFieldOfView(float fVerticalFOV, float fNormalisedXOverYAspectRatio)
{
    float fAspectRatio = fNormalisedXOverYAspectRatio * Asura_Camera::s_fPhysicalScreenXOverYAspectRatio;
    Asura_Camera::s_bCameraHasChanged = true;
    Asura_Camera::s_xFrustumPlanes.m_bInvalid = true;
    Asura_Camera::s_pxCurrentCamera->XOverYAspectRatio = fAspectRatio;
    Asura_Camera::s_pxCurrentCamera->YOverXAspectRatio = 1.0f / fAspectRatio;
    Asura_Camera::s_pxCurrentCamera->HalfFieldOfViewY = 0.5f * fVerticalFOV;
    Asura_Camera::s_pxCurrentCamera->TanHalfFovY = tanf(Asura_Camera::s_pxCurrentCamera->HalfFieldOfViewY);
    Asura_Camera::s_pxCurrentCamera->OneOverTanHalfFovY = 1.0f / Asura_Camera::s_pxCurrentCamera->TanHalfFovY;
    Asura_Camera::s_pxCurrentCamera->OneOverCosHalfFovY = 1.0f / cosf(Asura_Camera::s_pxCurrentCamera->HalfFieldOfViewY);
    Asura_Camera::s_pxCurrentCamera->HalfFieldOfViewX =
        atan2f(Asura_Camera::s_pxCurrentCamera->TanHalfFovY, Asura_Camera::s_pxCurrentCamera->YOverXAspectRatio);
    Asura_Camera::s_pxCurrentCamera->TanHalfFovX = tanf(Asura_Camera::s_pxCurrentCamera->HalfFieldOfViewX);
    Asura_Camera::s_pxCurrentCamera->OneOverTanHalfFovX = 1.0f / Asura_Camera::s_pxCurrentCamera->TanHalfFovX;
    Asura_Camera::s_pxCurrentCamera->OneOverCosHalfFovX = 1.0f / cosf(Asura_Camera::s_pxCurrentCamera->HalfFieldOfViewX);
    Asura_Camera::s_pxCurrentCamera->m_fLODMetric =
        Asura_Camera::s_fOneOverTanHalfStandardFOV / Asura_Camera::s_pxCurrentCamera->OneOverTanHalfFovX;
}

// Physical screen width / height.
void Asura_Camera::SetPhysicalScreenAspectRatio(float fAspect)
{
    s_fPhysicalScreenXOverYAspectRatio = fAspect;
    s_bIsWidescreen = fAspect == 16.0f / 9.0f;
}

void Asura_Camera::SetPosition(const Asura_Vector_3 &xPosition)
{
    s_bCameraHasChanged = true;
    s_xFrustumPlanes.m_bInvalid = true;
    s_pxCurrentCamera->Position = xPosition;
}

void Asura_Camera::SetOrientation(const Asura_Matrix_3x3 &xOrientation)
{
    s_bCameraHasChanged = true;
    s_xFrustumPlanes.m_bInvalid = true;
    s_pxCurrentCamera->Orientation = xOrientation;
    s_pxCurrentCamera->OriEuler.FromMatrix(s_pxCurrentCamera->Orientation);
}

void Asura_Camera::SetOrientation(const Asura_Euler_3 &xEuler)
{
    s_bCameraHasChanged = true;
    s_xFrustumPlanes.m_bInvalid = true;
    s_pxCurrentCamera->OriEuler = xEuler;
    s_pxCurrentCamera->OriEuler.ToMatrix(s_pxCurrentCamera->Orientation);
}

// Sets the horizontal FOV; vertical comes from the aspect ratio.
void Asura_Camera::SetHorizontalFieldOfView(float fHorizontalFOV, float fNormalisedXOverYAspectRatio)
{
    float fXOverYAspectRatio = fNormalisedXOverYAspectRatio * s_fPhysicalScreenXOverYAspectRatio;

    s_bCameraHasChanged = true;
    s_xFrustumPlanes.m_bInvalid = true;

    s_pxCurrentCamera->XOverYAspectRatio = fXOverYAspectRatio;
    s_pxCurrentCamera->YOverXAspectRatio = 1.0f / fXOverYAspectRatio;

    s_pxCurrentCamera->HalfFieldOfViewX = 0.5f * fHorizontalFOV;
    s_pxCurrentCamera->TanHalfFovX = tanf(s_pxCurrentCamera->HalfFieldOfViewX);
    s_pxCurrentCamera->OneOverTanHalfFovX = 1.0f / s_pxCurrentCamera->TanHalfFovX;
    s_pxCurrentCamera->OneOverCosHalfFovX = 1.0f / cosf(s_pxCurrentCamera->HalfFieldOfViewX);

    s_pxCurrentCamera->HalfFieldOfViewY = atan2f(s_pxCurrentCamera->TanHalfFovX, s_pxCurrentCamera->XOverYAspectRatio);
    s_pxCurrentCamera->TanHalfFovY = tanf(s_pxCurrentCamera->HalfFieldOfViewY);
    s_pxCurrentCamera->OneOverTanHalfFovY = 1.0f / s_pxCurrentCamera->TanHalfFovY;
    s_pxCurrentCamera->OneOverCosHalfFovY = 1.0f / cosf(s_pxCurrentCamera->HalfFieldOfViewY);

    s_pxCurrentCamera->m_fLODMetric = s_fOneOverTanHalfStandardFOV / s_pxCurrentCamera->OneOverTanHalfFovX;
}

void Asura_Camera::SetViewingArea(float fWidth, float fHeight, float fXOffset, float fYOffset)
{
    s_bCameraHasChanged = true;
    s_xFrustumPlanes.m_bInvalid = true;
    s_pxCurrentCamera->ViewingArea.Width = fWidth;
    s_pxCurrentCamera->ViewingArea.Height = fHeight;
    s_pxCurrentCamera->ViewingArea.XOffset = fXOffset;
    s_pxCurrentCamera->ViewingArea.YOffset = fYOffset;
}

void Asura_Camera::SetViewingArea(const Asura_ViewingArea &xViewingArea)
{
    s_bCameraHasChanged = true;
    s_xFrustumPlanes.m_bInvalid = true;
    s_pxCurrentCamera->ViewingArea = xViewingArea;
}

// Resets the current camera to the standard FOV and full screen.
void Asura_Camera::SetToDefaults()
{
    s_xFrustumPlanes.m_bInvalid = true;
    s_pxCurrentCamera->ViewingArea.Width = s_pxCurrentCamera->ViewingArea.Height = 1.0f;
    s_pxCurrentCamera->ViewingArea.XOffset = s_pxCurrentCamera->ViewingArea.YOffset = 0.0f;

    SetVerticalFieldOfView(1.1780972f, 1.0f);

    s_pxCurrentCamera->EntityToIgnore = 0;
}

void Asura_Camera::SetEntityToIgnore(unsigned int uGuid)
{
    s_pxCurrentCamera->EntityToIgnore = uGuid;
}

void Asura_Camera::SetNumberOfCameras(int iNumber)
{
    s_iNumberOfCameras = iNumber;
}

// A position relative to the camera.
static inline Asura_Vector_3 CameraRelative(const Asura_Vector_3 &xPosition, const Asura_Vector_3 &xCamera)
{
    Asura_Vector_3 xRelative;
    PSVECSubtract((const Vec *)&xPosition, (const Vec *)&xCamera, (Vec *)&xRelative);
    return xRelative;
}

// World pos -> screen (0..1, or pixels if asked). True if it lands on screen.
bool Asura_Camera::ProjectWorldCoordsToScreenSpace(Asura_Vector_3 &xPosition, const bool bInPixels)
{
    xPosition = s_pxCurrentCamera->Orientation.ApplyTranspose(CameraRelative(xPosition, s_pxCurrentCamera->Position));

    if (xPosition.z != 0.0f) {
        float fOneOverZ = 0.5f / xPosition.z;

        if (Asura_Render::s_bRenderMirrored) {
            xPosition.x = -xPosition.x;
        }

        xPosition.x = 0.5f + fOneOverZ * (xPosition.x * s_pxCurrentCamera->OneOverTanHalfFovX);
        xPosition.y = 0.5f + fOneOverZ * (s_pxCurrentCamera->XOverYAspectRatio * (xPosition.y * s_pxCurrentCamera->OneOverTanHalfFovX));
    } else {
        xPosition.x = 0.5f;
        xPosition.y = 0.5f;
    }

    bool bOnScreen = xPosition.x >= 0.0f && xPosition.x <= 1.0f && xPosition.y >= 0.0f && xPosition.y <= 1.0f;

    if (bInPixels) {
        xPosition.x = s_pxCurrentCamera->ViewingArea.XOffset + xPosition.x * s_pxCurrentCamera->ViewingArea.Width;
        xPosition.x *= (float)Asura_Viewport::Width;
        xPosition.x += Asura_Render::GetSubPixelOffset().x;

        xPosition.y = s_pxCurrentCamera->ViewingArea.YOffset + xPosition.y * s_pxCurrentCamera->ViewingArea.Height;
        xPosition.y *= (float)Asura_Viewport::Height;
        xPosition.y += Asura_Render::GetSubPixelOffset().y;
    }

    return bOnScreen;
}
