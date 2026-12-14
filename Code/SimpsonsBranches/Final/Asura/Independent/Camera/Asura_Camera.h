#ifndef ASURA_CAMERA_H
#define ASURA_CAMERA_H

// Camera service. Up to four cameras; the current one's pos, orientation, viewing area and FOV; the view frustum
// built from it. All members static.
#include "Asura_StreamValueViews.h"     // Asura_Vector_3, Asura_Matrix_3x3, Asura_Euler_3
#include "Asura_Frustum_Planes.h"

// Screen area a camera draws to, as size + offset.
class Asura_ViewingArea {
public:
    // NOTE: does not initialise; the camera data's constructor leaves its viewing area alone.
    Asura_ViewingArea() {}
    Asura_ViewingArea(float fWidth, float fHeight, float fXOffset, float fYOffset)
        : Width(fWidth), Height(fHeight), XOffset(fXOffset), YOffset(fYOffset) {}
    float Width, Height, XOffset, YOffset; // 0x00, 0x04, 0x08, 0x0C
};

// One camera. Pos and orientation, viewing area, clip planes and the FOV values derived from them, LOD metric, an
// entity to ignore, active flag.
class Asura_CameraData {
public:
    // No entity to ignore, active, at the origin with identity orientation and zero angles; then the platform's clip
    // planes.
    Asura_CameraData()
    {
        EntityToIgnore = 0;
        m_bIsActive = true;
        Position.x = Position.y = Position.z = 0.0f;
        Orientation.Identity();
        OriEuler.x = OriEuler.y = OriEuler.z = 0.0f;
        Platform_InitialiseNearFarClip();
    }
private:
    void Platform_InitialiseNearFarClip();      // in Asura_Platform_Camera.cpp

public:
    Asura_Vector_3 Position;                    // 0x00
    Asura_Matrix_3x3 Orientation;               // 0x0C
    Asura_Euler_3 OriEuler;                     // 0x30
    Asura_ViewingArea ViewingArea;              // 0x3C
    float m_fFarClip;                           // 0x4C
    float m_fNearClip;                          // 0x50
    float XOverYAspectRatio;                    // 0x54
    float YOverXAspectRatio;                    // 0x58
    float HalfFieldOfViewX;                     // 0x5C
    float OneOverCosHalfFovX;                   // 0x60
    float TanHalfFovX;                          // 0x64
    float OneOverTanHalfFovX;                   // 0x68
    float HalfFieldOfViewY;                     // 0x6C
    float OneOverCosHalfFovY;                   // 0x70
    float TanHalfFovY;                          // 0x74
    float OneOverTanHalfFovY;                   // 0x78
    float m_fLODMetric;                         // 0x7C
    unsigned int EntityToIgnore;                // 0x80
    bool m_bIsActive;                           // 0x84
};
typedef char AsuraCameraDataSize[sizeof(Asura_CameraData) == 136 ? 1 : -1];
typedef char AsuraCameraDataActive[(unsigned int)&((Asura_CameraData *)0)->m_bIsActive == 132 ? 1 : -1];

//-----------------------------------------------------------------------------
// Purpose: Static camera service: camera storage, current camera, shared frustum planes.
//-----------------------------------------------------------------------------
class Asura_Camera {
public:
    static int GetNumberOfCameras() { return s_iNumberOfCameras; }
    // Makes another camera current and marks the camera and the frustum as changed.
    static void SetCameraIndex(unsigned int uCamIdx)
    {
        if (uCamIdx != s_uCameraIndex) {
            s_pxCurrentCamera = &s_axCameraStorage[uCamIdx];
            s_uCameraIndex = uCamIdx;
            s_ucCameraIndexBitFlag = 1 << uCamIdx;
            s_bCameraHasChanged = true;
            s_xFrustumPlanes.m_bInvalid = true;
        }
    }
    static bool IsCameraActive();
    // Sphere-in-view test. Centre moved into camera space, then tested against the near plane and the horizontal and
    // vertical edges of the view cone, each widened by the radius.
    static bool IsSphereInFrustum(const Asura_Vector_3 &xCentre, const float fRadius);
    static bool IsCameraActive(unsigned int uIndex) { return s_axCameraStorage[uIndex].m_bIsActive; }
    static const Asura_Matrix_3x3 &GetOrientation();
    static const Asura_Vector_3 &GetPosition();
    static void SetToDefaults();
    static void SetOrientation(const Asura_Euler_3 &xEuler);
    static void SetOrientation(const Asura_Matrix_3x3 &xOrientation);
    static void SetPosition(const Asura_Vector_3 &xPosition);
    static void SetNumberOfCameras(int iNumber);
    static void SetViewingArea(float fWidth, float fHeight, float fXOffset, float fYOffset);
    static void SetViewingArea(const Asura_ViewingArea &xViewingArea);
    static const Asura_ViewingArea *GetViewingArea() { return &s_pxCurrentCamera->ViewingArea; }
    static float GetPhysicalScreenAspectRatio() { return s_fPhysicalScreenXOverYAspectRatio; }
    static void SetEntityToIgnore(unsigned int uGuid);
    static void SetPhysicalScreenAspectRatio(float fAspect);
    static void SetHorizontalFieldOfView(float fHorizontalFOV, float fNormalisedXOverYAspectRatio);
    // Defined inline in Asura_Camera.cpp.
    static void SetVerticalFieldOfView(float fVerticalFOV, float fNormalisedXOverYAspectRatio);
    static bool ProjectWorldCoordsToScreenSpace(Asura_Vector_3 &xPosition, const bool bInPixels);

    static Asura_CameraData s_axCameraStorage[4];
    static Asura_CameraData *s_pxCurrentCamera;
    static int s_iNumberOfCameras;
    static unsigned int s_uCameraIndex;
    static unsigned char s_ucCameraIndexBitFlag;
private:
    static float s_fPhysicalScreenXOverYAspectRatio;
public:
    static bool s_bIsWidescreen;
    static bool s_bCameraHasChanged;
private:
    static float s_fOneOverTanHalfStandardFOV;
public:
    static Asura_Frustum_Planes s_xFrustumPlanes;
};

inline bool Asura_Camera::IsCameraActive() { return s_pxCurrentCamera->m_bIsActive; }
inline const Asura_Matrix_3x3 &Asura_Camera::GetOrientation() { return s_pxCurrentCamera->Orientation; }
inline const Asura_Vector_3 &Asura_Camera::GetPosition() { return s_pxCurrentCamera->Position; }
inline bool Asura_Camera::IsSphereInFrustum(const Asura_Vector_3 &xCentre, const float fRadius)
{
    const Asura_Matrix_3x3 &xOrientation = GetOrientation();
    Asura_Vector_3 xCameraSpace = xOrientation.ApplyTranspose(xCentre - GetPosition());
    if (xCameraSpace.z + fRadius >= 0.0f) {
        float fLimit = fRadius * s_pxCurrentCamera->OneOverCosHalfFovX;
        float fConeOffset = xCameraSpace.z * s_pxCurrentCamera->TanHalfFovX;
        if (xCameraSpace.x - fConeOffset <= fLimit && -xCameraSpace.x - fConeOffset <= fLimit) {
            fConeOffset *= s_pxCurrentCamera->YOverXAspectRatio;
            fLimit = fRadius * s_pxCurrentCamera->OneOverCosHalfFovY;
            if (xCameraSpace.y - fConeOffset <= fLimit && -xCameraSpace.y - fConeOffset <= fLimit)
                return true;
        }
    }
    return false;
}

#endif
