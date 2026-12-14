// Attractor controller: server entity read from a chunk stream (version word, server entity data, tools attractor ID,
// compiled attractor IDs). Messages 3 and 4 set / clear flag 1 on all its compiled attractors via message 141 to
// address 8.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ServerEntity_AttractorController.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Message.h"
#include "Asura_Network.h"
#include "Asura_Guid.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_ServerEntity_AttractorController::~Asura_ServerEntity_AttractorController()
{
    delete[] m_puCompiledAttractorIDs;
}

void Asura_ServerEntity_AttractorController::Create(unsigned int uGuid, Asura_Chunk_Stream &xStream)
{
    Asura_ServerEntity_AttractorController *pxController = new Asura_ServerEntity_AttractorController(uGuid);
    pxController->ReadFromChunkStream(xStream);
}

void Asura_ServerEntity_AttractorController::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    int iVersion;
    xStream >> iVersion;
    Asura_Entity_Server::ReadFromChunkStream(xStream);
    xStream >> m_uToolsAttractorID;
    xStream >> m_uNumCompiledAttractorIDs;
    if (m_uNumCompiledAttractorIDs)
        m_puCompiledAttractorIDs = new unsigned int[m_uNumCompiledAttractorIDs];
    for (unsigned int i = 0; i < m_uNumCompiledAttractorIDs; i++)
        xStream >> m_puCompiledAttractorIDs[i];
}

void Asura_ServerEntity_AttractorController::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 0;
    Asura_Entity_Server::WriteToChunkStream(xStream);
    xStream << m_uToolsAttractorID;
    xStream << m_uNumCompiledAttractorIDs;
    for (unsigned int i = 0; i < m_uNumCompiledAttractorIDs; i++)
        xStream << m_puCompiledAttractorIDs[i];
}

bool Asura_ServerEntity_AttractorController::HandleMessage(const Asura_Message *pxMessage)
{
    if (IsDestroyed())
        return true;
    if (pxMessage) {
        switch (pxMessage->m_usMsgID) {
        case ASURA_MSG_ACTIVATE:
        case ASURA_MSG_DEACTIVATE:
            SendAttractorFlagMessage(1, pxMessage->m_usMsgID == ASURA_MSG_ACTIVATE);
            return true;
        }
    }
    return false;
}

void Asura_ServerEntity_AttractorController::SendAttractorFlagMessage(unsigned int uFlagsToSet, unsigned int uFlags)
{
    if (m_uNumCompiledAttractorIDs) {
        Asura_Message *pxMsg = Asura_Network::CreateMessage(ASURA_MSG_ATTRACTOR_FLAGS, sizeof(Asura_Message_AttractorFlags) +
                                                            m_uNumCompiledAttractorIDs * sizeof(unsigned int), 0, 0);
        Asura_Message_AttractorFlags *pxMessageData = (Asura_Message_AttractorFlags *)pxMsg->m_pData;
        pxMessageData->m_uFlagsToSet = uFlagsToSet;
        pxMessageData->m_uFlags = uFlags;
        pxMessageData->m_uNumAttractorIDs = m_uNumCompiledAttractorIDs;
        for (unsigned int u = 0; u < m_uNumCompiledAttractorIDs; u++)
            ((unsigned int *)(pxMessageData + 1))[u] = m_puCompiledAttractorIDs[u];
        pxMsg->To = ASURA_GUID_ALL_CLIENTMACHINES;
        pxMsg->From = Guid;
        Asura_Network::Send(pxMsg, true, true);
    }
}
