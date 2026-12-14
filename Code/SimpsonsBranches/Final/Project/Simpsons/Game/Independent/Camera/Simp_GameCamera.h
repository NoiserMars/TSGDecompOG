#ifndef SIMP_GAMECAMERA_H
#define SIMP_GAMECAMERA_H

#include "Simp_CameraModeList.h"
#include "Simp_CameraShake.h"
#include "Asura_StreamValueViews.h"   // Asura_Vector_3, Asura_Matrix_3x3

class Simp_ClientEntity_Player;
class Simp_CameraMode;
class Simp_Player_ControlData;
class Asura_Vector_3;
class Asura_Matrix_3x3;
class Asura_Euler_3;

// A player's game camera. Picks modes from the camera volumes the player's in, blends them via its mode list,
// adds up to four shakes, sets the final camera.
class Simp_GameCamera {
public:
    Simp_GameCamera(const Simp_ClientEntity_Player &xPlayer);
    ~Simp_GameCamera();
    bool Update();
    bool UpdateCameraVolume();
    void SetCamera();
    void SetCamera(const Asura_Vector_3 &xPos, const Asura_Matrix_3x3 &xOriMat, const float fFOV, const bool bForceFOV);
    unsigned int GetDefaultTarget() const;
    Simp_Player_ControlData *GetControlData() const;
    Asura_Euler_3 GetCameraLookOrient() const;
    void SetDefaultCameraOrient(float fOrientX, float fOrientY);
    bool IsDefaultCameraActive() const;
    bool IsFullscreenChatCamActive() const;
    static float GetDefaultFOV();
    void StartShake(const float fAmplitude, const float fFrequency, const float fDuration, const unsigned int uSourceGuid, const float fMaxDist);
    void StartShake(const float fAmplitude, const float fFrequency, const float fDuration, const Asura_Vector_3 &xSourcePosition, const float fMaxDist);
    bool IsStaticCameraActive() const;
    bool IsFixedCameraActive() const;
    // Camera orientation flattened to the horizontal.
    void GetFlatCameraOri(Asura_Matrix_3x3 &xMatrix) const;
    // Sets the camera from one mode.
    void SetCameraFromMode(Simp_CameraMode *pxMode);
    Simp_CameraMode *GetCameraMode() const { return m_xModeList.m_apxMode[0]; }
    int GetCameraIndex() const { return m_iCameraIndex; }
    Asura_Matrix_3x3 GetFinalCameraOri() const { return m_xFinalOrientation; }

    Simp_ClientEntity_Player *m_xPlayer;   // 0x00 the player the camera follows
    int m_iCameraIndex;                    // 0x04
    Simp_CameraModeList m_xModeList;       // 0x08
    Asura_Vector_3 m_xFinalPosition;       // 0x24 camera position after shakes and the mode blend
    Asura_Matrix_3x3 m_xFinalOrientation;  // 0x30
    bool m_bDetached;                      // 0x54
    bool m_bSnapNextUpdate;                // 0x55 makes the next camera-volume update immediate
    bool m_bFullscreenChatCamWasActive;    // 0x56 true if the fullscreen chat camera was active at the last SetCamera
    Simp_CameraShake m_axCameraShakes[4];  // 0x58
};

// Layout checks
typedef char GameCameraModeListOffset[(unsigned)&((Simp_GameCamera *)0)->m_xModeList == 8 ? 1 : -1];
typedef char GameCameraShakesOffset[(unsigned)&((Simp_GameCamera *)0)->m_axCameraShakes == 88 ? 1 : -1];
typedef char GameCameraSize[sizeof(Simp_GameCamera) == 280 ? 1 : -1];

#endif
