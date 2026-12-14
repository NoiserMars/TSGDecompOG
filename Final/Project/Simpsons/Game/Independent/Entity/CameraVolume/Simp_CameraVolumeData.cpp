// Camera properties of a TSG camera volume. The chunk block is version 3 (current): shared properties, the guids
// the camera can interpolate from, then a per-camera-type block with its own version. Older versions get upgraded
// on load. Anything unknown or unloaded falls back to the defaults.
// NOTE: the original compiles this file at optimization level 3.
#pragma optimization_level 3
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_CameraVolumeData.h"
#include "Simp_CameraMode.h"   // CameraType
#include "Asura_Guid.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Older chunk layouts read on load. Shared block v2 lacks the look-at offset, v1 also lacks the interpolation
// count. Rail-camera v1 lacks the radius, v0 also lacks the spiral target offset.
class ChunkData_Shared_V2 {
public:
    int m_iType;
    unsigned int m_uFlags;
    float m_fTimeToReset;
    float m_fFOV;
    unsigned int m_uTarget;
    int m_iNumInterpolateFrom;
};

class ChunkData_Shared_V1 {
public:
    int m_iType;
    unsigned int m_uFlags;
    float m_fTimeToReset;
    float m_fFOV;
    unsigned int m_uTarget;
};

class ChunkData_RailCam_V1 {
public:
    Asura_Vector_3 m_xCameraRailStart;
    Asura_Vector_3 m_xCameraRailEnd;
    Asura_Vector_3 m_xPlayerRailStart;
    Asura_Vector_3 m_xPlayerRailEnd;
    float m_fSpiralTargetOffset;
};

class ChunkData_RailCam_V0 {
public:
    Asura_Vector_3 m_xCameraRailStart;
    Asura_Vector_3 m_xCameraRailEnd;
    Asura_Vector_3 m_xPlayerRailStart;
    Asura_Vector_3 m_xPlayerRailEnd;
};

// Default shared properties: a fixed-angle camera with a 60-degree FOV.
static const Simp_CameraVolumeData::ChunkData_Shared g_xShared_Default =
{
    TYPE_FIXED_ANGLE,   // m_iType
    0,                  // m_uFlags
    1.0f,               // m_fTimeToReset
    1.0471976f,         // m_fFOV
    999,                // m_uTarget
    0.0f,               // m_fLookAtOffset
    0                   // m_iNumInterpolateFrom
};

// Default fixed-angle camera: 30 degrees of elevation at a distance of 6.
static const Simp_CameraVolumeData::ChunkData_FixedAngle g_xFixedAngle_Default =
{
    0.0f,               // m_fRotation
    0.5235988f,         // m_fElevation
    6.0f                // m_fDistance
};

// Size of each camera type's block.
const unsigned long Simp_CameraVolumeData::s_auChunkSize[NUM_CAMERA_TYPES] =
{
    sizeof(ChunkData_FixedAngle),   // TYPE_FIXED_ANGLE
    sizeof(ChunkData_StaticCam),    // TYPE_STATIC_CAM
    sizeof(ChunkData_RailCam),      // TYPE_RAIL_CAM
    sizeof(ChunkData_RailCam),      // TYPE_SPIRAL_CAM
    sizeof(ChunkData_FixedAngle),   // TYPE_CHAT_CAM
    sizeof(ChunkData_FixedAngle),   // TYPE_DEFAULT_CAM
    sizeof(ChunkData_FixedAngle),   // TYPE_HOB_CAM
    sizeof(ChunkData_FixedAngle)    // TYPE_BARTWINGS_CAM
};

Simp_CameraVolumeData::Simp_CameraVolumeData()
{
    SetToDefaults();
}

// Resets every property to the defaults.
inline void Simp_CameraVolumeData::SetToDefaults()
{
    m_xShared = g_xShared_Default;
    m_xFixedAngle = g_xFixedAngle_Default;
    m_xStaticCam.m_xPosition.Zero();
    m_xRailCam.m_xCameraRailStart.Zero();
    m_xRailCam.m_xCameraRailEnd.Zero();
    m_xRailCam.m_xPlayerRailStart.Zero();
    m_xRailCam.m_xPlayerRailEnd.Zero();
    m_xRailCam.m_fSpiralTargetOffset = 2.0f;
    m_xRailCam.m_fRadius = 0.0f;
    for (int i = 0; i < 4; i++)
    {
        m_auInterpolateFromGuid[i] = 999;
    }
}

// Chunk version, shared block and camera block version, then the camera block and the guids.
int Simp_CameraVolumeData::GetChunkBufferSize() const
{
    unsigned int uSize = sizeof(int) + sizeof(ChunkData_Shared) + sizeof(int);

    int iType = m_xShared.m_iType;
    if (iType >= 0 && iType < NUM_CAMERA_TYPES)
    {
        uSize += s_auChunkSize[iType];

        int iNum = m_xShared.m_iNumInterpolateFrom;

        if (iNum > 0) uSize += iNum * sizeof(unsigned int);
    }

    return uSize;
}

// Writes version 3. Each camera block starts with its own version (fixed angle 0, static 0, rail 2).
void Simp_CameraVolumeData::FillInChunkBuffer(char *&pcBuffer)
{
    *(int *)pcBuffer = 3; pcBuffer += sizeof(int);

    *(int *)pcBuffer = m_xShared.m_iType; pcBuffer += sizeof(int);
    *(unsigned int *)pcBuffer = m_xShared.m_uFlags; pcBuffer += sizeof(unsigned int);
    *(float *)pcBuffer = m_xShared.m_fTimeToReset; pcBuffer += sizeof(float);
    *(float *)pcBuffer = m_xShared.m_fFOV; pcBuffer += sizeof(float);
    *(unsigned int *)pcBuffer = m_xShared.m_uTarget; pcBuffer += sizeof(unsigned int);
    *(float *)pcBuffer = m_xShared.m_fLookAtOffset; pcBuffer += sizeof(float);

    *(int *)pcBuffer = m_xShared.m_iNumInterpolateFrom; pcBuffer += sizeof(int);

    for (int i = 0; i < m_xShared.m_iNumInterpolateFrom; i++)
    {
        *(unsigned int *)pcBuffer = m_auInterpolateFromGuid[i]; pcBuffer += sizeof(unsigned int);
    }

    switch (m_xShared.m_iType)
    {
    default:
        break;

    case TYPE_FIXED_ANGLE:
    case TYPE_CHAT_CAM:
    case TYPE_DEFAULT_CAM:
    case TYPE_HOB_CAM:
    case TYPE_BARTWINGS_CAM:
        *(int *)pcBuffer = 0; pcBuffer += sizeof(int);

        *(float *)pcBuffer = m_xFixedAngle.m_fRotation; pcBuffer += sizeof(float);
        *(float *)pcBuffer = m_xFixedAngle.m_fElevation; pcBuffer += sizeof(float);
        *(float *)pcBuffer = m_xFixedAngle.m_fDistance; pcBuffer += sizeof(float);
        break;

    case TYPE_STATIC_CAM:
        *(int *)pcBuffer = 0; pcBuffer += sizeof(int);

        *(Asura_Vector_3 *)pcBuffer = m_xStaticCam.m_xPosition; pcBuffer += sizeof(Asura_Vector_3);
        break;

    case TYPE_RAIL_CAM:
    case TYPE_SPIRAL_CAM:
        *(int *)pcBuffer = 2; pcBuffer += sizeof(int);

        *(Asura_Vector_3 *)pcBuffer = m_xRailCam.m_xCameraRailStart; pcBuffer += sizeof(Asura_Vector_3);
        *(Asura_Vector_3 *)pcBuffer = m_xRailCam.m_xCameraRailEnd; pcBuffer += sizeof(Asura_Vector_3);
        *(Asura_Vector_3 *)pcBuffer = m_xRailCam.m_xPlayerRailStart; pcBuffer += sizeof(Asura_Vector_3);
        *(Asura_Vector_3 *)pcBuffer = m_xRailCam.m_xPlayerRailEnd; pcBuffer += sizeof(Asura_Vector_3);
        *(float *)pcBuffer = m_xRailCam.m_fSpiralTargetOffset; pcBuffer += sizeof(float);
        *(float *)pcBuffer = m_xRailCam.m_fRadius; pcBuffer += sizeof(float);
        break;
    }
}

// Reads any version, upgrading older layouts. The camera block's version gets read into the same local.
void Simp_CameraVolumeData::InitialiseFromChunkBuffer(const char *&pcBuffer)
{
    int iVersion;
    iVersion = *(const int *)pcBuffer; pcBuffer += sizeof(int);

    if (iVersion < 1 || iVersion > 3)
    {
        SetToDefaults();
        return;
    }

    if (iVersion == 3)
    {
        m_xShared = *(const ChunkData_Shared *)pcBuffer; pcBuffer += sizeof(ChunkData_Shared);
    }
    else if (iVersion == 2)
    {
        ChunkData_Shared_V2 xDummy;
        xDummy = *(const ChunkData_Shared_V2 *)pcBuffer; pcBuffer += sizeof(ChunkData_Shared_V2);

        m_xShared.m_iType = xDummy.m_iType;
        m_xShared.m_uFlags = xDummy.m_uFlags;
        m_xShared.m_fTimeToReset = xDummy.m_fTimeToReset;
        m_xShared.m_fFOV = xDummy.m_fFOV;
        m_xShared.m_uTarget = xDummy.m_uTarget;
        m_xShared.m_iNumInterpolateFrom = xDummy.m_iNumInterpolateFrom;

        m_xShared.m_fLookAtOffset = 0.0f;
    }
    else if (iVersion == 1)
    {
        ChunkData_Shared_V1 xDummy;
        xDummy = *(const ChunkData_Shared_V1 *)pcBuffer; pcBuffer += sizeof(ChunkData_Shared_V1);

        m_xShared.m_iType = xDummy.m_iType;
        m_xShared.m_uFlags = xDummy.m_uFlags;

        m_xShared.m_fTimeToReset = 2.0f;
        m_xShared.m_fFOV = xDummy.m_fFOV;
        m_xShared.m_uTarget = xDummy.m_uTarget;

        m_xShared.m_iNumInterpolateFrom = 0;
        m_xShared.m_fLookAtOffset = 0.0f;
    }

    for (int i = 0; i < m_xShared.m_iNumInterpolateFrom; i++)
    {
        unsigned int uGuid;
        uGuid = *(const unsigned int *)pcBuffer; pcBuffer += sizeof(unsigned int);

        if (i < 4)
        {
            m_auInterpolateFromGuid[i] = uGuid;
        }
    }

    if (m_xShared.m_iNumInterpolateFrom > 4)
    {
        m_xShared.m_iNumInterpolateFrom = 4;
    }

    iVersion = *(const int *)pcBuffer; pcBuffer += sizeof(int);

    bool bLoaded = false;

    switch (m_xShared.m_iType)
    {
    case TYPE_FIXED_ANGLE:
    case TYPE_CHAT_CAM:
    case TYPE_DEFAULT_CAM:
    case TYPE_HOB_CAM:
    case TYPE_BARTWINGS_CAM:
        if (iVersion == 0)
        {
            bLoaded = true;
            m_xFixedAngle = *(const ChunkData_FixedAngle *)pcBuffer; pcBuffer += sizeof(ChunkData_FixedAngle);
        }
        break;

    case TYPE_STATIC_CAM:
        if (iVersion == 0)
        {
            bLoaded = true;
            m_xStaticCam = *(const ChunkData_StaticCam *)pcBuffer; pcBuffer += sizeof(ChunkData_StaticCam);
        }
        break;

    case TYPE_RAIL_CAM:
    case TYPE_SPIRAL_CAM:
        if (iVersion == 2)
        {
            bLoaded = true;
            m_xRailCam = *(const ChunkData_RailCam *)pcBuffer; pcBuffer += sizeof(ChunkData_RailCam);
        }
        else if (iVersion == 1)
        {
            bLoaded = true;
            ChunkData_RailCam_V1 xDummy;
            xDummy = *(const ChunkData_RailCam_V1 *)pcBuffer; pcBuffer += sizeof(ChunkData_RailCam_V1);

            m_xRailCam.m_xCameraRailStart = xDummy.m_xCameraRailStart;
            m_xRailCam.m_xCameraRailEnd = xDummy.m_xCameraRailEnd;
            m_xRailCam.m_xPlayerRailStart = xDummy.m_xPlayerRailStart;
            m_xRailCam.m_xPlayerRailEnd = xDummy.m_xPlayerRailEnd;

            m_xRailCam.m_fSpiralTargetOffset = xDummy.m_fSpiralTargetOffset;
            m_xRailCam.m_fRadius = 0.0f;
        }
        else if (iVersion == 0)
        {
            bLoaded = true;
            ChunkData_RailCam_V0 xDummy;
            xDummy = *(const ChunkData_RailCam_V0 *)pcBuffer; pcBuffer += sizeof(ChunkData_RailCam_V0);

            m_xRailCam.m_xCameraRailStart = xDummy.m_xCameraRailStart;
            m_xRailCam.m_xCameraRailEnd = xDummy.m_xCameraRailEnd;
            m_xRailCam.m_xPlayerRailStart = xDummy.m_xPlayerRailStart;
            m_xRailCam.m_xPlayerRailEnd = xDummy.m_xPlayerRailEnd;

            m_xRailCam.m_fSpiralTargetOffset = 2.0f;
            m_xRailCam.m_fRadius = 0.0f;
        }
        break;
    }

    // The old rail flag (0x10) becomes the spiral camera type.
    if (m_xShared.m_uFlags & 0x10)
    {
        if (m_xShared.m_iType == TYPE_RAIL_CAM)
        {
            m_xShared.m_iType = TYPE_SPIRAL_CAM;
        }

        m_xShared.m_uFlags &= ~0x10;
    }

    if (!bLoaded)
    {
        SetToDefaults();
    }
}

// Reads a camera block into a throwaway copy.
void Simp_CameraVolumeData::SkipChunk(const char *&pcBuffer)
{
    Simp_CameraVolumeData xDummy;
    xDummy.InitialiseFromChunkBuffer(pcBuffer);
}

// A version-0 chunk is only its version.
int Simp_CameraVolumeData::GetChunkBufferSize_V0()
{
    return sizeof(int);
}

void Simp_CameraVolumeData::FillInChunkBuffer_V0(char *&pcBuffer)
{
    *(int *)pcBuffer = 0; pcBuffer += sizeof(int);
}

// Guid 999 can always be interpolated from, 0xFFFFFFFF never. Otherwise only the listed guids can.
bool Simp_CameraVolumeData::ShouldInterpolateFrom(const unsigned int uGuid) const
{
    if (uGuid == 0xFFFFFFFF)
    {
        return false;
    }

    if (uGuid == ASURA_GUID_UNREGISTERED)
    {
        return true;
    }

    for (int i = 0; i < m_xShared.m_iNumInterpolateFrom; i++)
    {
        if (uGuid == m_auInterpolateFromGuid[i])
        {
            return true;
        }
    }

    return false;
}
