// Streaming background sound controller. Server entity; activate / deactivate switches a streamed background sound
// on / off on the clients.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ServerEntity_StreamingBackgroundSoundController.h"
#include "Asura_StreamingBackgroundSound_System.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Message.h"
#include "Asura_Network.h"
#include "Asura_Guid.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_ServerEntity_StreamingBackgroundSoundController::~Asura_ServerEntity_StreamingBackgroundSoundController()
{
}

// Creates a controller and reads it from the chunk stream.
void Asura_ServerEntity_StreamingBackgroundSoundController::Create(unsigned int uGuid, Asura_Chunk_Stream &xStream)
{
    Asura_ServerEntity_StreamingBackgroundSoundController *pxController =
        new Asura_ServerEntity_StreamingBackgroundSoundController(uGuid);
    pxController->ReadFromChunkStream(xStream);
}

// Reads version word, server entity data, sound ID.
void Asura_ServerEntity_StreamingBackgroundSoundController::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    int iVersion;
    xStream >> iVersion;
    Asura_Entity_Server::ReadFromChunkStream(xStream);
    xStream >> m_uSoundID;
}

// Writes version 0, the server entity data and the sound ID.
void Asura_ServerEntity_StreamingBackgroundSoundController::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 0;
    Asura_Entity_Server::WriteToChunkStream(xStream);
    xStream << m_uSoundID;
}

// Activate / deactivate message the clients to set / clear the sound's enabled flag.
bool Asura_ServerEntity_StreamingBackgroundSoundController::HandleMessage(const Asura_Message *pxMessage)
{
    if (IsDestroyed())
        return true;
    if (pxMessage) {
        switch (pxMessage->m_usMsgID) {
        case ASURA_MSG_ACTIVATE:
        case ASURA_MSG_DEACTIVATE: {
            bool bEnable = pxMessage->m_usMsgID == ASURA_MSG_ACTIVATE;
            Asura_Message *pxSoundMessage = Asura_Network::CreateMessage(ASURA_MSG_STREAMINGBACKGROUNDSOUND_FLAGS, sizeof(Asura_Message_StreamingBackgroundSoundFlags), 0, 0);
            Asura_Message_StreamingBackgroundSoundFlags *pxData = (Asura_Message_StreamingBackgroundSoundFlags *)pxSoundMessage->m_pData;
            pxData->m_uFlagsToSet = 1;
            pxData->m_uFlags = bEnable;
            pxData->m_uSoundID = m_uSoundID;
            pxSoundMessage->To = ASURA_GUID_ALL_CLIENTMACHINES;
            pxSoundMessage->From = Guid;
            Asura_Network::Send(pxSoundMessage, true, true);
            return true;
        }
        }
    }
    return false;
}
