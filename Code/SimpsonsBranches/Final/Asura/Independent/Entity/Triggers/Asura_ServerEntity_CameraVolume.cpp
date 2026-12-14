// Server camera volume (classification 51). Never updates. Its chunk data is the client volume's (written from the
// client camera volume with the same guid, or the version 0 layout if there is none) and is skipped on read. 3 / 4
// activate / deactivate it and pass the same message to the clients (address 2).
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ServerEntity_CameraVolume.h"
#include "Asura_ClientEntity_CameraVolume.h"
#include "Asura_Entity_Classification.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_ServerEntity_CameraVolume::Asura_ServerEntity_CameraVolume(unsigned int uGuid)
    : Asura_ServerEntity_Activatable(uGuid)
{
    Classification = AsuraEntityClass_CameraVolume;
    SetNeverUpdates(true);
}

Asura_ServerEntity_CameraVolume::~Asura_ServerEntity_CameraVolume()
{
}

int Asura_ServerEntity_CameraVolume::GetChunkBufferSize()
{
    unsigned int uSize;
    Asura_ClientEntity_CameraVolume *pxVolume = Asura_ClientEntity_CameraVolume::FindEntity(Guid);
    if (pxVolume)
        uSize = pxVolume->m_xVolume.GetChunkBufferSize();
    else
        uSize = Asura_CameraMultiVolume::GetChunkBufferSize_V0();
    return uSize + Asura_ServerEntity_Activatable::GetChunkBufferSize();
}

void Asura_ServerEntity_CameraVolume::FillInChunkBuffer(char *&pcChunkBuffer)
{
    Asura_ServerEntity_Activatable::FillInChunkBuffer(pcChunkBuffer);
    Asura_ClientEntity_CameraVolume *pxVolume = Asura_ClientEntity_CameraVolume::FindEntity(Guid);
    if (pxVolume)
        pxVolume->m_xVolume.FillInChunkBuffer(pcChunkBuffer);
    else
        Asura_CameraMultiVolume::FillInChunkBuffer_V0(pcChunkBuffer);
}

void Asura_ServerEntity_CameraVolume::InitialiseFromChunkBuffer(const char *&pcChunkBuffer)
{
    Asura_ServerEntity_Activatable::InitialiseFromChunkBuffer(pcChunkBuffer);
    SetNeverUpdates(true);
    Asura_CameraMultiVolume::SkipChunk(pcChunkBuffer);
}

void Asura_ServerEntity_CameraVolume::Update()
{
}

bool Asura_ServerEntity_CameraVolume::HandleMessage(const Asura_Message *pxMessage)
{
    if (!pxMessage)
        return false;
    if (IsDestroyed())
        return true;
    switch (pxMessage->m_usMsgID) {
    case ASURA_MSG_ACTIVATE:
        if (!m_bActive)
            OnActivation();
        return true;
    case ASURA_MSG_DEACTIVATE:
        if (m_bActive)
            OnDeactivation();
        return true;
    }
    return false;
}
