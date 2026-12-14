// Server advanced volume trigger: a set of oriented boxes. Triggers once the volumes' occupancy differs from
// m_bTriggerOnNotOccupied, un-triggers when it matches again; trigger-once volumes deactivate on un-triggering.
// Chunk versions 2..4: the 16-byte header record + the volumes (box, then orientation). Versions 0 / 1 held one
// axis-aligned box (identity orientation; version 0 has no specific guid, 999 is "none"). Version 2 predates
// m_bTriggerOnce, versions up to 3 predate m_bTriggerOnNotOccupied.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ServerEntity_AdvancedVolumeTrigger.h"
#include "Asura_Entity_Classification.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_ClientEntity_CameraVolume.h"   // Asura_OrientedVolume
#include "Asura_Maths.h"
#include "Asura_Guid.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// The chunk records.
struct Asura_ServerEntity_AdvancedVolumeTrigger::ChunkData {
    enum { CURRENT_VERSION = 4 };
    int m_iListFlags;
    unsigned int m_uFlags;
    unsigned int m_uSpecificGuid;
    int m_iNumberOfVolumes;
};

struct Asura_ServerEntity_AdvancedVolumeTrigger::ChunkData_V1 {
    Asura_Bounding_Box m_xVolume;
    int m_iListFlags;
    unsigned int m_uFlags;
    unsigned int m_uSpecificGuid;
};

struct Asura_ServerEntity_AdvancedVolumeTrigger::ChunkData_V0 {
    Asura_Bounding_Box m_xVolume;
    int m_iListFlags;
    unsigned int m_uFlags;
};

// Guid-only ctor: sets the classification, no volumes. Never used by the game.
Asura_ServerEntity_AdvancedVolumeTrigger::Asura_ServerEntity_AdvancedVolumeTrigger(unsigned int uGuid)
    : Asura_ServerEntity_Trigger(uGuid)
{
    Classification = AsuraEntityClass_AdvancedVolumeTrigger;
    m_iNumberOfVolumes = 0;
    m_pxVolumes = 0;
}

Asura_ServerEntity_AdvancedVolumeTrigger::Asura_ServerEntity_AdvancedVolumeTrigger(unsigned int uGuid,
                                                                                   const char *&chunkBuffer)
    : Asura_ServerEntity_Trigger(uGuid, chunkBuffer)
{
    Classification = AsuraEntityClass_AdvancedVolumeTrigger;
    m_iNumberOfVolumes = 0;
    m_pxVolumes = 0;

    int iVersion;
    iVersion = *(const int *)chunkBuffer;
    chunkBuffer += sizeof(int);

    if (iVersion >= 2 && iVersion <= ChunkData::CURRENT_VERSION) {
        int iListFlags = ((const int *)chunkBuffer)[0];
        unsigned int uFlags = ((const unsigned int *)chunkBuffer)[1];
        unsigned int uSpecificGuid = ((const unsigned int *)chunkBuffer)[2];
        int iNumberOfVolumes = ((const int *)chunkBuffer)[3];
        chunkBuffer += sizeof(ChunkData);

        m_iListFlags = iListFlags;
        m_uFlags = uFlags;
        m_uSpecificGuid = uSpecificGuid;
        m_iNumberOfVolumes = iNumberOfVolumes;

        if (iVersion == 2)
            m_bTriggerOnce = false;

        m_pxVolumes = new Asura_OrientedVolume[m_iNumberOfVolumes];
        for (int i = 0; i < m_iNumberOfVolumes; i++) {
            m_pxVolumes[i].m_xBox = *(const Asura_Bounding_Box *)chunkBuffer;
            chunkBuffer += sizeof(Asura_Bounding_Box);
            m_pxVolumes[i].m_xOrient = *(const Asura_Quat *)chunkBuffer;
            chunkBuffer += sizeof(Asura_Quat);
        }
    } else {
        Asura_Bounding_Box xOldVolume;
        if (iVersion == 1) {
            ChunkData_V1 xChunkData;
            xChunkData = *(const ChunkData_V1 *)chunkBuffer;
            chunkBuffer += sizeof(ChunkData_V1);
            xOldVolume = xChunkData.m_xVolume;
            m_iListFlags = xChunkData.m_iListFlags;
            m_uFlags = xChunkData.m_uFlags;
            m_uSpecificGuid = xChunkData.m_uSpecificGuid;
        } else {
            ChunkData_V0 xChunkData;
            xChunkData = *(const ChunkData_V0 *)chunkBuffer;
            chunkBuffer += sizeof(ChunkData_V0);
            xOldVolume = xChunkData.m_xVolume;
            m_iListFlags = xChunkData.m_iListFlags;
            m_uFlags = xChunkData.m_uFlags;
            m_uSpecificGuid = ASURA_GUID_UNREGISTERED;
        }

        m_iNumberOfVolumes = 1;
        m_pxVolumes = new Asura_OrientedVolume[m_iNumberOfVolumes];
        m_pxVolumes[0].m_xBox = xOldVolume;
        m_pxVolumes[0].m_xOrient = Asura_Maths::IdentityQuat;
    }

    if (iVersion <= 3)
        m_bTriggerOnNotOccupied = false;
}

Asura_ServerEntity_AdvancedVolumeTrigger::~Asura_ServerEntity_AdvancedVolumeTrigger()
{
    delete[] m_pxVolumes;
}

bool Asura_ServerEntity_AdvancedVolumeTrigger::IsTriggered()
{
    if (m_bHasAlreadyTriggered)
        return false;
    bool bTriggerOnNotOccupied = m_bTriggerOnNotOccupied;
    if (bTriggerOnNotOccupied != IsVolumeOccupied()) {
        m_bHasAlreadyTriggered = true;
        return true;
    }
    return false;
}

bool Asura_ServerEntity_AdvancedVolumeTrigger::IsUnTriggered()
{
    if (!m_bHasAlreadyTriggered)
        return false;
    bool bTriggerOnNotOccupied = m_bTriggerOnNotOccupied;
    if (bTriggerOnNotOccupied == IsVolumeOccupied()) {
        m_bHasAlreadyTriggered = false;
        return true;
    }
    return false;
}

bool Asura_ServerEntity_AdvancedVolumeTrigger::IsVolumeOccupied()
{
    return false;
}

bool Asura_ServerEntity_AdvancedVolumeTrigger::Contains(const Asura_Vector_3 &xPosition) const
{
    for (int i = 0; i < m_iNumberOfVolumes; i++) {
        if (m_pxVolumes[i].Contains(xPosition))
            return true;
    }
    return false;
}

void Asura_ServerEntity_AdvancedVolumeTrigger::OnUnTrigger()
{
    Asura_ServerEntity_Trigger::OnUnTrigger();
    if (m_bTriggerOnce)
        OnDeactivation();
}

int Asura_ServerEntity_AdvancedVolumeTrigger::GetChunkBufferSize()
{
    int iNumberOfVolumes = m_iNumberOfVolumes;
    return Asura_ServerEntity_Trigger::GetChunkBufferSize() + sizeof(int) + sizeof(ChunkData) +
           iNumberOfVolumes * sizeof(Asura_Bounding_Box) + iNumberOfVolumes * sizeof(Asura_Quat);
}

void Asura_ServerEntity_AdvancedVolumeTrigger::FillInChunkBuffer(char *&chunkBuffer)
{
    Asura_ServerEntity_Trigger::FillInChunkBuffer(chunkBuffer);

    *(int *)chunkBuffer = ChunkData::CURRENT_VERSION;
    chunkBuffer += sizeof(int);

    ChunkData xChunkData;
    xChunkData.m_uFlags = m_uFlags;
    xChunkData.m_uSpecificGuid = m_uSpecificGuid;
    xChunkData.m_iNumberOfVolumes = m_iNumberOfVolumes;
    xChunkData.m_iListFlags = m_iListFlags;
    *(ChunkData *)chunkBuffer = xChunkData;
    chunkBuffer += sizeof(ChunkData);

    for (int i = 0; i < m_iNumberOfVolumes; i++) {
        *(Asura_Bounding_Box *)chunkBuffer = m_pxVolumes[i].m_xBox;
        chunkBuffer += sizeof(Asura_Bounding_Box);
        *(Asura_Quat *)chunkBuffer = m_pxVolumes[i].m_xOrient;
        chunkBuffer += sizeof(Asura_Quat);
    }
}

void Asura_ServerEntity_AdvancedVolumeTrigger::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    Asura_ServerEntity_Trigger::WriteToChunkStream(xStream);

    xStream << ChunkData::CURRENT_VERSION;

    xStream << m_iListFlags;
    xStream << m_uFlags;
    xStream << m_uSpecificGuid;
    xStream << m_iNumberOfVolumes;

    for (int i = 0; i < m_iNumberOfVolumes; i++) {
        xStream << m_pxVolumes[i].m_xBox;
        xStream << m_pxVolumes[i].m_xOrient;
    }
}

void Asura_ServerEntity_AdvancedVolumeTrigger::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    int iVersion;

    Asura_ServerEntity_Trigger::ReadFromChunkStream(xStream);

    xStream >> iVersion;
    xStream >> m_iListFlags;
    xStream >> m_uFlags;
    xStream >> m_uSpecificGuid;
    xStream >> m_iNumberOfVolumes;

    for (int i = 0; i < m_iNumberOfVolumes; i++) {
        xStream >> m_pxVolumes[i].m_xBox;
        xStream >> m_pxVolumes[i].m_xOrient;
    }
}
