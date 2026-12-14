// TSG client camera volume. The engine camera volume plus the TSG camera properties.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_ClientEntity_CameraVolume.h"
#include "Asura_CombinedList.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Camera properties come after the volume data in the chunk.
Simp_ClientEntity_CameraVolume::Simp_ClientEntity_CameraVolume(unsigned int uGuid, const char *&pcChunkBuffer)
    : Asura_ClientEntity_CameraVolume(uGuid, pcChunkBuffer)
{
    m_xProperty.InitialiseFromChunkBuffer(pcChunkBuffer);
}

Simp_ClientEntity_CameraVolume::~Simp_ClientEntity_CameraVolume()
{
}

// A volume whose properties set flag 0x4 only counts while its target entity exists. Otherwise the caller's
// priority is restored.
bool Simp_ClientEntity_CameraVolume::CheckVolume(const Asura_Vector_3 &xPosition, int &iPriority,
                                                 unsigned int uGuidRequesting) const
{
    int iPreviousPriority = iPriority;
    bool bInVolume = Asura_ClientEntity_CameraVolume::CheckVolume(xPosition, iPriority, uGuidRequesting);

    if (bInVolume && (m_xProperty.m_xShared.m_uFlags & 4))
    {
        if (!Asura_Entity_Client::FindEntity(m_xProperty.m_xShared.m_uTarget))
        {
            iPriority = iPreviousPriority;
            bInVolume = false;
        }
    }

    return bInVolume;
}
