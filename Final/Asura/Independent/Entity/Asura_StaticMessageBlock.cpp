// Static message block: messages read from a chunk stream and sent for the dialogue system. Type 73 indirects into the
// handler's extra block (its data holds the index); messages addressed to 12 go to the current speaker instead.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_StaticMessageBlock.h"
#include "Asura_StaticMessage_System.h"
#include "Asura_Chunk_StaticMessages.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_ResourceAllocator.h"
#include "Asura_Message.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_StaticMessageBlock::Asura_StaticMessageBlock() : m_uNumMessages(0), m_pxMessages(0)
{
}

Asura_StaticMessageBlock::~Asura_StaticMessageBlock()
{
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_STATIC_MESSAGE);
    for (unsigned int i = 0; i < m_uNumMessages; i++)
        m_pxMessages[i].DeallocateMessageData();
    if (m_pxMessages) {
        delete[] m_pxMessages;
        m_pxMessages = 0;
    }
    Asura_ResourceAllocator::PopResource();
}

void Asura_StaticMessageBlock::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    int iVersion;
    xStream >> iVersion;
    int iMessageVersion;
    xStream >> iMessageVersion;
    unsigned int uChunkFlags;
    xStream >> uChunkFlags;
    xStream >> m_uNumMessages;
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_STATIC_MESSAGE);
    if (!m_uNumMessages)
        m_pxMessages = 0;
    else
        m_pxMessages = new Asura_StaticMessage[m_uNumMessages];
    Asura_ResourceAllocator::PopResource();
    bool bHasToolsData = uChunkFlags & 1;
    for (unsigned int i = 0; i < m_uNumMessages; i++)
        Asura_Chunk_StaticMessages::ReadSingleMessageFromChunkStream(iMessageVersion, xStream, &m_pxMessages[i],
                                                                     bHasToolsData);
}

void Asura_StaticMessageBlock::SendMessagesForDialogueSystem(unsigned int uSpeaker, unsigned short usExtraMessageBlock,
                                                             Asura_StaticMessage_Handler *pxHandler) const
{
    const Asura_StaticMessage *pxStaticMessage = m_pxMessages;
    for (unsigned int i = 0; i < m_uNumMessages; i++, pxStaticMessage++) {
        if (!Asura_StaticMessage_System::ShouldSendMessage(pxStaticMessage))
            continue;
        const Asura_StaticMessage *pxMessageToSend = pxStaticMessage;
        if (pxStaticMessage->m_usMsgID == ASURA_MSG_DIALOGUE_FROMINSTANCE) {
            if (!pxHandler)
                continue;
            int iIndex = *(const int *)pxStaticMessage->m_pData;
            int iMessages = pxHandler->GetNumberOfMessagesInBlock(usExtraMessageBlock);
            if (iIndex >= iMessages)
                continue;
            pxMessageToSend = pxHandler->GetMessagePointer(usExtraMessageBlock, iIndex);
            if (!Asura_StaticMessage_System::ShouldSendMessage(pxMessageToSend))
                continue;
        }
        if (pxMessageToSend->m_uSendTo == 12) {
            if (uSpeaker != 999) {
                Asura_StaticMessage xMessageCopy = *pxMessageToSend;
                xMessageCopy.m_uSendTo = uSpeaker;
                Asura_StaticMessage_Handler::SendMessage(&xMessageCopy, 999);
            }
        } else {
            Asura_StaticMessage_Handler::SendMessage(pxMessageToSend, 999);
        }
    }
}
