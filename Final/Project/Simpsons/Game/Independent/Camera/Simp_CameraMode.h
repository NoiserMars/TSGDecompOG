#ifndef SIMP_CAMERAMODE_H
#define SIMP_CAMERAMODE_H

// Game camera modes: abstract mode, the camera-volume ones (fixed angle, static, rail, spiral, chat,
// hand-of-Buddha), default follow, Bart Wings camera, debug fly cam.
#include "Asura_StreamValueViews.h"   // Asura_Vector_3, Asura_Matrix_3x3
#include "Simp_CameraVolumeData.h"    // ChunkData_Shared
#include "Asura_Guid.h"

namespace Asura_Maths {
    extern Asura_Vector_3 ZeroVector3;
    extern Asura_Matrix_3x3 IdentityMatrix3x3;
}

class Simp_GameCamera;
class Simp_CameraVolumeData;
class Simp_ClientEntity_Player;

// Camera kinds a camera volume can select.
enum CameraType {
    TYPE_FIXED_ANGLE, TYPE_STATIC_CAM, TYPE_RAIL_CAM, TYPE_SPIRAL_CAM, TYPE_CHAT_CAM, TYPE_DEFAULT_CAM, TYPE_HOB_CAM,
    TYPE_BARTWINGS_CAM, NUM_CAMERA_TYPES
};

//-----------------------------------------------------------------------------
// Purpose: One game camera mode. Computes camera pos/orientation from its target each frame. The mode list
//          blends active modes by their interpolation weights.
//-----------------------------------------------------------------------------
class Simp_CameraMode {
public:
    Simp_CameraMode(const Simp_GameCamera &xParent)
        : m_xParent((Simp_GameCamera *)&xParent), m_xCameraPosition(Asura_Maths::ZeroVector3),
          m_xCameraOrientation(Asura_Maths::IdentityMatrix3x3), m_xTargetPosition(Asura_Maths::ZeroVector3),
          m_xTargetOrientation(Asura_Maths::IdentityMatrix3x3), m_xTargetOffset(0.0f, 0.0f, 0.0f),
          m_uCameraVolumeGuid(ASURA_GUID_UNREGISTERED), m_fInterpolationWeight(1.0f), m_fOffsetSpeed(0.0f)
    {
    }
    inline virtual ~Simp_CameraMode();
    virtual void Update() = 0;
    inline virtual void SetData(const Simp_CameraVolumeData &);
    inline virtual CameraType GetType() const;
    inline virtual bool IsEnabledOverrideLookAtOffset() const;
    inline virtual float GetLookAtOffset() const;
    inline virtual unsigned int GetTarget() const;
    inline virtual Asura_Matrix_3x3 *GetLookOrientation() const;
    inline virtual float GetFOV() const;
    inline virtual bool IsCutForced(const Asura_Vector_3 &) const;
    virtual void UpdateTargetPosOrient();
    virtual bool IsEnabledFullScreenChatCam() const;
    unsigned int GetCameraVolumeGuid() const { return m_uCameraVolumeGuid; }
    Simp_ClientEntity_Player *GetPlayer() const;
    // Creates the mode a camera volume's data asks for.
    static Simp_CameraMode *Create(const Simp_GameCamera &xParent, const Simp_CameraVolumeData &xData,
                                   const unsigned int uCameraVolumeGuid);

    Simp_GameCamera *m_xParent;                 // 0x04 owning camera
    Asura_Vector_3 m_xCameraPosition;           // 0x08
    Asura_Matrix_3x3 m_xCameraOrientation;      // 0x14
    Asura_Vector_3 m_xTargetPosition;           // 0x38
    Asura_Matrix_3x3 m_xTargetOrientation;      // 0x44
    Asura_Vector_3 m_xTargetOffset;             // 0x68
    unsigned int m_uCameraVolumeGuid;           // 0x74 camera volume that created the mode
    float m_fInterpolationWeight;               // 0x78 weight in the blend
    float m_fOffsetSpeed;                       // 0x7C
};

// Layout checks
typedef char CameraModeParentOffset[(unsigned)&((Simp_CameraMode *)0)->m_xParent == 4 ? 1 : -1];
typedef char CameraModeSize[sizeof(Simp_CameraMode) == 128 ? 1 : -1];
typedef char CameraModeVolumeGuidOffset[(unsigned)&((Simp_CameraMode *)0)->m_uCameraVolumeGuid == 116 ? 1 : -1];

// Free-flying debug camera. The mode list toggles it on and off.
class Simp_CameraMode_DebugFlyCam : public Simp_CameraMode {
public:
    Simp_CameraMode_DebugFlyCam(const Simp_GameCamera &xParent);
    virtual void Update();
};
typedef char CameraModeDebugFlyCamSize[sizeof(Simp_CameraMode_DebugFlyCam) == 128 ? 1 : -1];

// Camera mode that keeps the shared settings of the camera volume that made it.
class Simp_CameraMode_Shared : public Simp_CameraMode {
public:
    Simp_CameraMode_Shared(const Simp_GameCamera &xParent) : Simp_CameraMode(xParent) {}
    inline virtual void SetData(const Simp_CameraVolumeData &xData);
    inline virtual CameraType GetType() const;
    inline virtual float GetLookAtOffset() const;
    inline virtual unsigned int GetTarget() const;
    virtual float GetFOV() const;
    inline virtual bool IsEnabledOverrideLookAtOffset() const;

    Simp_CameraVolumeData::ChunkData_Shared m_xShared;   // 0x80 volume's shared settings
};
typedef char CameraModeSharedSize[sizeof(Simp_CameraMode_Shared) == 156 ? 1 : -1];

// Fixed rotation, elevation and distance from the target.
class Simp_CameraMode_FixedAngle : public Simp_CameraMode_Shared {
public:
    Simp_CameraMode_FixedAngle(const Simp_GameCamera &xParent) : Simp_CameraMode_Shared(xParent) {}
    virtual void Update();
    virtual void SetData(const Simp_CameraVolumeData &xData);

    Simp_CameraVolumeData::ChunkData_FixedAngle m_xFixedAngle;   // 0x9C
};
typedef char CameraModeFixedAngleSize[sizeof(Simp_CameraMode_FixedAngle) == 168 ? 1 : -1];

// Hand of Buddha fixed-angle camera. Turns with its target.
class Simp_CameraMode_HandOfBuddhaCam : public Simp_CameraMode_FixedAngle {
public:
    Simp_CameraMode_HandOfBuddhaCam(const Simp_GameCamera &xParent) : Simp_CameraMode_FixedAngle(xParent) {}
    virtual void Update();
    virtual void SetData(const Simp_CameraVolumeData &xData);
    virtual CameraType GetType() const;
};
typedef char CameraModeHandOfBuddhaCamSize[sizeof(Simp_CameraMode_HandOfBuddhaCam) == 168 ? 1 : -1];

// Conversation fixed-angle camera, optionally full screen.
class Simp_CameraMode_ChatCam : public Simp_CameraMode_FixedAngle {
public:
    Simp_CameraMode_ChatCam(const Simp_GameCamera &xParent) : Simp_CameraMode_FixedAngle(xParent) {}
    virtual void Update();
    virtual void SetData(const Simp_CameraVolumeData &xData);
    virtual bool IsEnabledFullScreenChatCam() const;
};
typedef char CameraModeChatCamSize[sizeof(Simp_CameraMode_ChatCam) == 168 ? 1 : -1];

// Default follow cam behind the player, used when no camera volume picks another mode. Follows player speed and
// heading, springs back to its desired distance. Side LOS probes keep the player in view round corners.
class Simp_CameraMode_Default : public Simp_CameraMode_Shared {
public:
    Simp_CameraMode_Default(const Simp_GameCamera &xParent, bool bUsePlayerOrientation);
    virtual void Update();
    virtual void UpdateTargetPosOrient();
    void LegacyUpdate();
    void SetOrient(float fOrientX, float fOrientY);
    void MoveCameraOnSpring(const Asura_Vector_3 &xDirection, const float fMaximumDistance, float *pfCurrentDistance,
                            unsigned short uPhysicsFlagsToIgnore);

    float m_fLookOrientX;                       // 0x9C
    float m_fLookOrientY;                       // 0xA0
    Asura_Vector_3 m_xUnusedA4;                 // 0xA4
    float m_fTimeSinceControlled;               // 0xB0
    float m_fLeftClearTimer;                    // 0xB4
    float m_fRightClearTimer;                   // 0xB8
    float m_fBlockedTimer;                      // 0xBC
    float m_fTurnSpeed;                         // 0xC0
    Asura_Vector_3 m_xLastHitNormal;            // 0xC4
    float m_fDistance;                          // 0xD0
    float m_fPitchSpeed;                        // 0xD4
    float m_fYawSpeed;                     // 0xD8
    bool m_bRecentring;                         // 0xDC
    bool m_bHaveSafePosition;                   // 0xDD
    Asura_Vector_3 m_xSafePosition;             // 0xE0
    float m_fSpeedTurnAmount;                   // 0xEC
    float m_fCurrentOffsetNear;                 // 0xF0
    float m_fCurrentOffsetFar;                  // 0xF4
    Asura_Vector_3 m_xVelocitySamples[4];       // 0xF8
    unsigned int m_uCurrentVelocitySample;      // 0x128
    Asura_Vector_3 m_xTrackingPlayerPos;        // 0x12C
    float m_fOnGroundTimer;                     // 0x138
    bool m_bLanding;                            // 0x13C
};
typedef char CameraModeDefaultSize[sizeof(Simp_CameraMode_Default) == 320 ? 1 : -1];
typedef char CameraModeDefaultOffsetNear[(unsigned)&((Simp_CameraMode_Default *)0)->m_fCurrentOffsetNear == 240 ? 1 : -1];

// Fixed position, looking at the target.
class Simp_CameraMode_StaticCam : public Simp_CameraMode_Shared {
public:
    Simp_CameraMode_StaticCam(const Simp_GameCamera &xParent) : Simp_CameraMode_Shared(xParent) {}
    virtual void Update();
    virtual void SetData(const Simp_CameraVolumeData &xData);

    Simp_CameraVolumeData::ChunkData_StaticCam m_xStaticCam;   // 0x9C
};
typedef char CameraModeStaticCamSize[sizeof(Simp_CameraMode_StaticCam) == 168 ? 1 : -1];

// Slides along a rail as the player moves along a matching rail.
class Simp_CameraMode_RailCam : public Simp_CameraMode_Shared {
public:
    Simp_CameraMode_RailCam(const Simp_GameCamera &xParent) : Simp_CameraMode_Shared(xParent) {}
    virtual void Update();
    virtual void SetData(const Simp_CameraVolumeData &xData);
    float SmoothPerpDist(float fDist) const;
    float GetRailProgress(const Asura_Vector_3 &xPosition) const;
    static float GetProgressAlongLine(const Asura_Vector_3 &xPoint, const Asura_Vector_3 &xStart,
                                      const Asura_Vector_3 &xEnd);

    Simp_CameraVolumeData::ChunkData_RailCam m_xRailCam;   // 0x9C
};
typedef char CameraModeRailCamSize[sizeof(Simp_CameraMode_RailCam) == 212 ? 1 : -1];

// Rail camera that circles its rail's axis, looking along its own orientation.
class Simp_CameraMode_SpiralCam : public Simp_CameraMode_RailCam {
public:
    Simp_CameraMode_SpiralCam(const Simp_GameCamera &xParent) : Simp_CameraMode_RailCam(xParent)
    {
        m_xLookOrientation = Asura_Maths::IdentityMatrix3x3;
    }
    virtual void Update();
    virtual void SetData(const Simp_CameraVolumeData &xData);
    virtual Asura_Matrix_3x3 *GetLookOrientation() const;
    virtual bool IsCutForced(const Asura_Vector_3 &xPosition) const;

    Asura_Matrix_3x3 m_xLookOrientation;   // 0xD4
};
typedef char CameraModeSpiralCamSize[sizeof(Simp_CameraMode_SpiralCam) == 248 ? 1 : -1];

// Follow camera for Bart's glide.
class Simp_CameraMode_BartWings : public Simp_CameraMode_Shared {
public:
    Simp_CameraMode_BartWings(const Simp_GameCamera &xParent, bool bUsePlayerOrientation);
    virtual void Update();
    void MoveCameraOnSpring(const Asura_Vector_3 &xDirection, const float fMaximumDistance, float *pfCurrentDistance,
                            unsigned short uPhysicsFlagsToIgnore);

    float m_fLookOrientX;                       // 0x9C
    float m_fLookOrientY;                       // 0xA0
    float m_fCurrentOffsetNear;                 // 0xA4
    float m_fCurrentOffsetFar;                  // 0xA8
    Asura_Vector_3 m_xVelocitySamples[4];       // 0xAC
    unsigned int m_uCurrentVelocitySample;      // 0xDC
};
typedef char CameraModeBartWingsSize[sizeof(Simp_CameraMode_BartWings) == 224 ? 1 : -1];

#endif
