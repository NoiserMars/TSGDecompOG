#ifndef SIMP_CAMERAMODELIST_H
#define SIMP_CAMERAMODELIST_H

class Simp_GameCamera;
class Simp_CameraMode;
class Asura_Vector_3;

//-----------------------------------------------------------------------------
// Purpose: Game camera's stack of active modes. Blends up to five; returns interpolated pos, look-at pos and
//          FOV.
//-----------------------------------------------------------------------------
class Simp_CameraModeList {
public:
    Simp_CameraModeList();
    ~Simp_CameraModeList();
    void Reset();
    void ResetBlended(bool bKeepCurrent);
    void Update();
    void ToggleDebugFlyCam();
    bool TrySwapModes(const unsigned int uMode, const bool bBlend);
    void AddNewMode(Simp_CameraMode *pxMode, const bool bBlend);
    void UpdateInterpolation(const float fTime);
    void GetInterpolatedPosition(Asura_Vector_3 &xPosition) const;
    void GetInterpolatedLookAtPosition(Asura_Vector_3 &xPosition) const;
    void GetInterpolatedFOV(float &fFOV, bool &bForceFOV) const;

    Simp_GameCamera *m_pxParent;                // 0x00 owning camera
    Simp_CameraMode *m_apxMode[5];              // 0x04 blended modes
    int m_iNumActiveBlendedModes;               // 0x18
};
typedef char SimpCameraModeListSize[sizeof(Simp_CameraModeList) == 28 ? 1 : -1];

#endif
