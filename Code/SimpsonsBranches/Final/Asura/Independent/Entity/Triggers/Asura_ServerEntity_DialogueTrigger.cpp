// Dialogue trigger (classification 62). Starts a dialogue event with its character mappings on every client (message
// 129 to guid 8); fires event 12 on message 125.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ServerEntity_DialogueTrigger.h"
#include "Asura_Dialogue_System.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Network.h"
#include "Asura_Message.h"
#include "Asura_Entity_Classification.h"
#include "Asura_Guid.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Message 129 payload header (12 bytes); the character mappings follow it.
class Asura_DialogueTrigger_MessageHeader {
public:
    unsigned int m_uEventID;
    unsigned int m_uNumMappings;
    unsigned short m_usMessageBlock;
};

Asura_ServerEntity_DialogueTrigger::Asura_ServerEntity_DialogueTrigger(unsigned int uGuid, const char *&pcChunkBuffer)
    : Asura_ServerEntity_Activatable(uGuid, pcChunkBuffer)
{
    Classification = AsuraEntityClass_DialogueTrigger;
    int iVersion = *(const int *)pcChunkBuffer;
    pcChunkBuffer += sizeof(int);
    m_uEventHash = *(const unsigned int *)pcChunkBuffer;
    pcChunkBuffer += sizeof(unsigned int);
    m_pxEvent = Asura_Dialogue_System::FindEvent(m_uEventHash);
    unsigned int uNumMappings = *(const unsigned int *)pcChunkBuffer;
    pcChunkBuffer += sizeof(unsigned int);
    m_pxMappings = new Asura_Dialogue_CharacterMappingList;
    m_pxMappings->m_xMappings.SetSize(uNumMappings);
    for (unsigned int u = 0; u < uNumMappings; u++) {
        m_pxMappings->m_xMappings[u].m_uCharacterHashID = *(const unsigned int *)pcChunkBuffer;
        pcChunkBuffer += sizeof(unsigned int);
        m_pxMappings->m_xMappings[u].m_uCharacterGuid = *(const unsigned int *)pcChunkBuffer;
        pcChunkBuffer += sizeof(unsigned int);
    }
    if (iVersion >= 1) {
        m_usMessageBlock = *(const unsigned short *)pcChunkBuffer;
        pcChunkBuffer += sizeof(unsigned short);
        pcChunkBuffer += sizeof(unsigned short);
    } else {
        m_usMessageBlock = 0xffff;
    }
}

Asura_ServerEntity_DialogueTrigger::~Asura_ServerEntity_DialogueTrigger()
{
    delete m_pxMappings;
}

void Asura_ServerEntity_DialogueTrigger::CreateFromChunkBuffer(unsigned int uGuid, const char *&pcChunkBuffer)
{
    new Asura_ServerEntity_DialogueTrigger(uGuid, pcChunkBuffer);
}

void Asura_ServerEntity_DialogueTrigger::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    Asura_ServerEntity_Activatable::WriteToChunkStream(xStream);
    xStream << 1;
    xStream << m_uEventHash;
    unsigned int uNumMappings = m_pxMappings ? m_pxMappings->m_xMappings.m_uArraySize : 0;
    xStream << uNumMappings;
    for (unsigned int u = 0; u < uNumMappings; u++) {
        xStream << m_pxMappings->m_xMappings[u].m_uCharacterHashID;
        xStream << m_pxMappings->m_xMappings[u].m_uCharacterGuid;
    }
    xStream << m_usMessageBlock;
    xStream.WritePadding((4 - xStream.GetChunkSize()) & 3, Asura_Chunk_Stream::s_ucPaddingValue);
}

void Asura_ServerEntity_DialogueTrigger::OnTrigger()
{
    unsigned int uNumMappings = m_pxMappings ? m_pxMappings->m_xMappings.m_uArraySize : 0;
    Asura_Message *pxMsg = Asura_Network::CreateMessage(
        ASURA_MSG_DIALOGUE_TRIGGER, uNumMappings * sizeof(Asura_Dialogue_CharacterMapping) + sizeof(Asura_DialogueTrigger_MessageHeader), 0, 0);
    Asura_DialogueTrigger_MessageHeader *pxMessageData = (Asura_DialogueTrigger_MessageHeader *)pxMsg->m_pData;
    pxMessageData->m_uEventID = m_uEventHash;
    pxMessageData->m_uNumMappings = uNumMappings;
    pxMessageData->m_usMessageBlock = m_usMessageBlock;
    Asura_Dialogue_CharacterMapping *pxMapping = (Asura_Dialogue_CharacterMapping *)(pxMessageData + 1);
    for (unsigned int u = 0; u < uNumMappings; u++)
        pxMapping[u] = m_pxMappings->m_xMappings[u];
    pxMsg->To = ASURA_GUID_ALL_CLIENTMACHINES;
    pxMsg->From = Guid;
    Asura_Network::Send(pxMsg, true, true);
}

bool Asura_ServerEntity_DialogueTrigger::HandleMessage(const Asura_Message *pxMessage)
{
    if (IsDestroyed())
        return true;
    if (pxMessage) {
        switch (pxMessage->m_usMsgID) {
        case ASURA_MSG_NOTIFYFINISHED:
            SendMessagesForEvent(12);
            return true;
        }
    }
    return Asura_ServerEntity_Activatable::HandleMessage(pxMessage);
}
