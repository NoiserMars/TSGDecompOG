// Advanced volume trigger, client half. Chunk: version, list flags, trigger flags, specific guid, then the oriented
// volumes (box, then orientation). Triggers once the volumes' occupancy differs from m_bTriggerOnNotOccupied
// (versions up to 3 predate that flag), un-triggers when it matches again. Trigger-once volumes deactivate on
// un-triggering.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ClientEntity_AdvancedVolumeTrigger.h"
#include "Asura_ClientEntity_CameraVolume.h"   // Asura_OrientedVolume
#include "Asura_Maths.h"                      // Asura_Maths::IdentityQuat
#include "Asura_Guid.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Guid-only ctor: no flags, specific guid 999, one volume with the identity orientation. Never used by the game.
Asura_ClientEntity_AdvancedVolumeTrigger::Asura_ClientEntity_AdvancedVolumeTrigger(unsigned int uGuid)
    : Asura_ClientEntity_Trigger(uGuid)
{
    m_uFlags = 0;
    m_iListFlags = 0;
    m_uSpecificGuid = ASURA_GUID_UNREGISTERED;
    m_iNumberOfVolumes = 1;
    m_pxVolumes = new Asura_OrientedVolume;
    m_pxVolumes->m_xOrient = Asura_Maths::IdentityQuat;
}

Asura_ClientEntity_AdvancedVolumeTrigger::Asura_ClientEntity_AdvancedVolumeTrigger(unsigned int uGuid,
                                                                                   const char *&pcChunkBuffer)
    : Asura_ClientEntity_Trigger(uGuid, pcChunkBuffer)
{
    m_iNumberOfVolumes = 0;
    m_pxVolumes = 0;

    int iVersion = *(const int *)pcChunkBuffer;
    pcChunkBuffer += sizeof(int);
    int iListFlags = ((const int *)pcChunkBuffer)[0];
    unsigned int uFlags = ((const unsigned int *)pcChunkBuffer)[1];
    unsigned int uSpecificGuid = ((const unsigned int *)pcChunkBuffer)[2];
    int iNumberOfVolumes = ((const int *)pcChunkBuffer)[3];
    pcChunkBuffer += 4 * sizeof(int);
    m_iListFlags = iListFlags;
    m_uFlags = uFlags;
    m_uSpecificGuid = uSpecificGuid;
    m_iNumberOfVolumes = iNumberOfVolumes;

    m_pxVolumes = new Asura_OrientedVolume[m_iNumberOfVolumes];
    for (int i = 0; i < m_iNumberOfVolumes; i++) {
        m_pxVolumes[i].m_xBox = *(const Asura_Bounding_Box *)pcChunkBuffer;
        pcChunkBuffer += sizeof(Asura_Bounding_Box);
        m_pxVolumes[i].m_xOrient = *(const Asura_Quat *)pcChunkBuffer;
        pcChunkBuffer += sizeof(Asura_Quat);
    }

    if (iVersion <= 3)
        m_bTriggerOnNotOccupied = false;
}

Asura_ClientEntity_AdvancedVolumeTrigger::~Asura_ClientEntity_AdvancedVolumeTrigger()
{
    delete[] m_pxVolumes;
}

bool Asura_ClientEntity_AdvancedVolumeTrigger::IsTriggered()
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

bool Asura_ClientEntity_AdvancedVolumeTrigger::IsUnTriggered()
{
    if (!m_bHasAlreadyTriggered)
        return false;
    bool bTriggerOnNotOccupied = m_bTriggerOnNotOccupied;
    if (bTriggerOnNotOccupied == !IsVolumeOccupied()) {
        m_bHasAlreadyTriggered = false;
        return true;
    }
    return false;
}

bool Asura_ClientEntity_AdvancedVolumeTrigger::Contains(const Asura_Vector_3 &xPosition)
{
    for (int i = 0; i < m_iNumberOfVolumes; i++) {
        if (m_pxVolumes[i].Contains(xPosition))
            return true;
    }
    return false;
}

void Asura_ClientEntity_AdvancedVolumeTrigger::OnUnTrigger()
{
    Asura_ClientEntity_Trigger::OnUnTrigger();
    if (m_bTriggerOnce && m_bActive) {
        OnDeactivation();
        m_bActive = false;
    }
}
