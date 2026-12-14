// Server-side camera volume. The camera properties in its chunk belong to the client volume.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_ServerEntity_CameraVolume.h"
#include "Simp_ClientEntity_CameraVolume.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Simp_ServerEntity_CameraVolume::Simp_ServerEntity_CameraVolume(unsigned int uGuid)
    : Asura_ServerEntity_CameraVolume(uGuid)
{
}

Simp_ServerEntity_CameraVolume::~Simp_ServerEntity_CameraVolume()
{
}

// No client volume -> the size of a version-0 property chunk.
int Simp_ServerEntity_CameraVolume::GetChunkBufferSize()
{
    unsigned int uSize;
    const Simp_ClientEntity_CameraVolume *pxVolume = Simp_ClientEntity_CameraVolume::FindEntity(GetGuid());

    if (pxVolume) uSize = pxVolume->GetProperty().GetChunkBufferSize(); else uSize = Simp_CameraVolumeData::GetChunkBufferSize_V0();

    return uSize + Asura_ServerEntity_CameraVolume::GetChunkBufferSize();
}

// Writes the client volume's properties, or default version-0 ones if there's no client volume.
void Simp_ServerEntity_CameraVolume::FillInChunkBuffer(char *&pcChunkBuffer)
{
    Asura_ServerEntity_CameraVolume::FillInChunkBuffer(pcChunkBuffer);

    Simp_ClientEntity_CameraVolume *pxVolume = Simp_ClientEntity_CameraVolume::FindEntity(Guid);
    if (pxVolume)
    {
        pxVolume->m_xProperty.FillInChunkBuffer(pcChunkBuffer);
    }
    else
    {
        Simp_CameraVolumeData::FillInChunkBuffer_V0(pcChunkBuffer);
    }
}

// The client volume reads the camera data in the chunk, so the server skips it.
void Simp_ServerEntity_CameraVolume::InitialiseFromChunkBuffer(const char *&pcChunkBuffer)
{
    Asura_ServerEntity_CameraVolume::InitialiseFromChunkBuffer(pcChunkBuffer);

    Simp_CameraVolumeData::SkipChunk(pcChunkBuffer);
}
