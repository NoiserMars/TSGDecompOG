#ifndef SIMP_CAMERAVOLUMEDATA_H
#define SIMP_CAMERAVOLUMEDATA_H

#include "Asura_StreamValueViews.h"   // Asura_Vector_3

// Camera volume settings for the mode it selects: shared settings, per-camera-type settings, and the volumes the
// camera may blend from. Read/written via the level's chunk buffers.
class Simp_CameraVolumeData {
public:
    // Settings every camera type uses. Bit 8 of m_uFlags overrides the sound listener position.
    class ChunkData_Shared {
    public:
        int m_iType;
        unsigned int m_uFlags;
        float m_fTimeToReset, m_fFOV;
        unsigned int m_uTarget;
        float m_fLookAtOffset;
        int m_iNumInterpolateFrom;
    };
    class ChunkData_FixedAngle { public: float m_fRotation, m_fElevation, m_fDistance; };
    class ChunkData_StaticCam { public: Asura_Vector_3 m_xPosition; };
    class ChunkData_RailCam {
    public:
        Asura_Vector_3 m_xCameraRailStart, m_xCameraRailEnd;
        Asura_Vector_3 m_xPlayerRailStart, m_xPlayerRailEnd;
        float m_fSpiralTargetOffset, m_fRadius;
    };

    Simp_CameraVolumeData();
    // NOTE: the member-wise body is defined in Simp_Game_Core.cpp, where the original has it.
    Simp_CameraVolumeData(const Simp_CameraVolumeData &other);
    ChunkData_Shared &GetProperties_Shared() { return m_xShared; }
    bool IsOverridingSoundPosition() const { return (m_xShared.m_uFlags >> 8) & 1; }
    int GetChunkBufferSize() const;
    void FillInChunkBuffer(char *&pcBuffer);
    void InitialiseFromChunkBuffer(const char *&pcBuffer);
    bool ShouldInterpolateFrom(const unsigned int uGuid) const;
    // Resets every setting to the defaults. Used by the ctor, for unknown chunk versions, and when skipping a chunk.
    void SetToDefaults();
    // Chunk block size per camera type, indexed by CameraType (NUM_CAMERA_TYPES entries).
    static const unsigned long s_auChunkSize[8];
    // Static helpers for reading and writing a volume's chunk without an object.
    static void SkipChunk(const char *&pcBuffer);
    static int GetChunkBufferSize_V0();
    static void FillInChunkBuffer_V0(char *&pcBuffer);

    ChunkData_Shared m_xShared;                    // 0x00
    ChunkData_FixedAngle m_xFixedAngle;            // 0x1C
    ChunkData_StaticCam m_xStaticCam;              // 0x28
    ChunkData_RailCam m_xRailCam;                  // 0x34
    unsigned int m_auInterpolateFromGuid[4];       // 0x6C volumes the camera may blend from
};

// Layout checks
typedef char CameraVolumeDataSize[sizeof(Simp_CameraVolumeData) == 124 ? 1 : -1];
typedef char CameraVolumeSharedSize[sizeof(Simp_CameraVolumeData::ChunkData_Shared) == 28 ? 1 : -1];
typedef char CameraVolumeFixedAngleSize[sizeof(Simp_CameraVolumeData::ChunkData_FixedAngle) == 12 ? 1 : -1];
typedef char CameraVolumeStaticCamSize[sizeof(Simp_CameraVolumeData::ChunkData_StaticCam) == 12 ? 1 : -1];
typedef char CameraVolumeRailCamSize[sizeof(Simp_CameraVolumeData::ChunkData_RailCam) == 56 ? 1 : -1];
typedef char CameraVolumeGuidsOffset[(unsigned)&((Simp_CameraVolumeData *)0)->m_auInterpolateFromGuid == 108 ? 1 : -1];

#endif
