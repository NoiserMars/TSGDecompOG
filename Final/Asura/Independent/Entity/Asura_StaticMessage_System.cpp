// Static message system. Messages live in two sets of message blocks (entity and cutscene ids). A block's messages are
// sent at once (subject to their probability and the project filter) or queued with their delay. Up to 100 delayed
// messages; when full, the soonest is sent early to make room. Update counts delays down and sends due ones in delay
// order.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_StaticMessage_System.h"
#include "Asura_StaticMessage.h"
#include "Asura_ResourceAllocator.h"
#include "Asura_Message.h"
#include "Asura_Network.h"
#include "Asura_Random.h"
#include "Asura_Timers.h"
#include "Asura_Mem.h"
#include "MSL_stdlib.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

static const unsigned short g_ausFirstBlockID[ASURA_STATICMESSAGE_NUMSETS] = {0, 30000};
static const unsigned short g_ausLastBlockID[ASURA_STATICMESSAGE_NUMSETS] = {29999, 59999};
static bool (*g_pfnMessageFilterCallback)(const Asura_StaticMessage *);

Asura_StaticMessage_Handler Asura_StaticMessage_System::s_xHandler;

// Allocates an array of iCount elements; frees an array and clears its pointer.
template <class T> static inline void NewArray(T *&rpxArray, int iCount)
{
    if (!iCount)
        rpxArray = 0;
    else
        rpxArray = new T[iCount];
}
template <class T> static inline void DeleteArray(T *&rpxArray)
{
    if (rpxArray) {
        delete[] rpxArray;
        rpxArray = 0;
    }
}

inline void Asura_StaticMessageSet::Initialise()
{
    m_usNumberOfMessageBlocks = 0;
    m_ppxMessagesInBlock = 0;
    m_pucNumberOfMessagesInBlock = 0;
}

inline int Asura_StaticMessageSet::GetNumberOfMessagesInBlock(int iBlockIndex)
{
    if (iBlockIndex >= 0 && iBlockIndex < m_usNumberOfMessageBlocks)
        return m_pucNumberOfMessagesInBlock[iBlockIndex];
    return 0;
}

inline Asura_StaticMessage *Asura_StaticMessageSet::GetMessagePointer(int iBlockIndex, int iMessageIndex)
{
    return &m_ppxMessagesInBlock[iBlockIndex][iMessageIndex];
}

inline Asura_StaticMessage_Handler::Asura_StaticMessage_Handler()
{
    ResetDelayedMessages();
}

inline void Asura_StaticMessage_Handler::ResetDelayedMessages()
{
    m_iNumDelayedMessages = 0;
    m_iNumDelayedMessagesBeingSent = 0;
}

inline void Asura_StaticMessage_Handler::Initialise()
{
    for (int i = 0; i < ASURA_STATICMESSAGE_NUMSETS; i++)
        m_xMessageSet[i].Initialise();
    ResetDelayedMessages();
}

inline void Asura_StaticMessage_Handler::Shutdown()
{
    for (int i = 0; i < ASURA_STATICMESSAGE_NUMSETS; i++)
        m_xMessageSet[i].Shutdown();
    ResetDelayedMessages();
}

inline void Asura_StaticMessage_Handler::Reset()
{
    for (int i = 0; i < ASURA_STATICMESSAGE_NUMSETS; i++)
        m_xMessageSet[i].Shutdown();
    Initialise();
}

inline bool Asura_StaticMessage_Handler::ConvertIDToIndex(int iBlockID, int *piBlockIndex,
                                                          Asura_StaticMessageSetIndex *peSet)
{
    if (iBlockID == 0xffff) {
        *peSet = ASURA_STATICMESSAGE_ENTITYSET;
        *piBlockIndex = 0xffff;
        return true;
    }
    for (int i = 0; i < ASURA_STATICMESSAGE_NUMSETS; i++) {
        if (iBlockID >= g_ausFirstBlockID[i] && iBlockID <= g_ausLastBlockID[i]) {
            *peSet = (Asura_StaticMessageSetIndex)i;
            *piBlockIndex = iBlockID - g_ausFirstBlockID[i];
            return true;
        }
    }
    return false;
}

void Asura_StaticMessage_System::Initialise()
{
    s_xHandler.Initialise();
}

void Asura_StaticMessage_System::Shutdown()
{
    s_xHandler.Shutdown();
}

void Asura_StaticMessage_System::Reset()
{
    s_xHandler.Reset();
}

void Asura_StaticMessage_System::Update()
{
    s_xHandler.Update();
}

void Asura_StaticMessage_System::ResetDelayedMessages()
{
    s_xHandler.ResetDelayedMessages();
}

bool Asura_StaticMessage_System::ShouldSendMessage(const Asura_StaticMessage *pxMessage)
{
    if (pxMessage->IsRandom() && Asura_Random::GetFloat() > pxMessage->m_fProbability)
        return false;
    if (g_pfnMessageFilterCallback && !g_pfnMessageFilterCallback(pxMessage))
        return false;
    return true;
}

void Asura_StaticMessage_System::SetMessageFilterCallback(bool (*pfnCallback)(const Asura_StaticMessage *))
{
    g_pfnMessageFilterCallback = pfnCallback;
}

Asura_StaticMessage_Handler::~Asura_StaticMessage_Handler()
{
}

void Asura_StaticMessage_Handler::Update()
{
    float fTime = Asura_Timers::GetGameTimeSlice();
    m_iNumDelayedMessagesBeingSent = 0;
    Asura_DelayedStaticMessage *pxDelayedMessage = m_xDelayedMessages;
    for (int i = 0; i < m_iNumDelayedMessages;) {
        pxDelayedMessage->m_fDelay -= fTime;
        if (pxDelayedMessage->m_fDelay <= 0.0f) {
            Asura_DelayedStaticMessage xTemp = *pxDelayedMessage;
            m_iNumDelayedMessages--;
            *pxDelayedMessage = m_xDelayedMessages[m_iNumDelayedMessages];
            m_iNumDelayedMessagesBeingSent++;
            m_xDelayedMessages[100 - m_iNumDelayedMessagesBeingSent] = xTemp;
        } else {
            i++;
            pxDelayedMessage++;
        }
    }

    if (m_iNumDelayedMessagesBeingSent) {
        pxDelayedMessage = &m_xDelayedMessages[100 - m_iNumDelayedMessagesBeingSent];
        qsort(pxDelayedMessage, m_iNumDelayedMessagesBeingSent, sizeof(Asura_DelayedStaticMessage), DelayedMessageSort);
        while (m_iNumDelayedMessagesBeingSent) {
            m_iNumDelayedMessagesBeingSent--;
            const Asura_StaticMessage *pxStaticMessage =
                GetMessagePointer(pxDelayedMessage->m_usBlockID, pxDelayedMessage->m_usMessageIndex);
            if (pxStaticMessage)
                SendMessage(pxStaticMessage, pxDelayedMessage->m_uFromGuid);
            pxDelayedMessage++;
        }
    }
}

int Asura_StaticMessage_Handler::DelayedMessageSort(const void *p1, const void *p2)
{
    const Asura_DelayedStaticMessage *pxDelayedMessage1 = (const Asura_DelayedStaticMessage *)p1;
    const Asura_DelayedStaticMessage *pxDelayedMessage2 = (const Asura_DelayedStaticMessage *)p2;
    if (pxDelayedMessage1->m_fDelay < pxDelayedMessage2->m_fDelay)
        return -1;
    if (pxDelayedMessage1->m_fDelay > pxDelayedMessage2->m_fDelay)
        return 1;
    if (pxDelayedMessage1->m_usMessageIndex < pxDelayedMessage2->m_usMessageIndex)
        return -1;
    if (pxDelayedMessage1->m_usMessageIndex > pxDelayedMessage2->m_usMessageIndex)
        return 1;
    return 0;
}

void Asura_StaticMessage_Handler::SendMessages(int iBlockID, unsigned int uFrom, float fDelay)
{
    if (iBlockID == 0xffff)
        return;
    for (int i = 0; i < ASURA_STATICMESSAGE_NUMSETS; i++) {
        if (iBlockID >= g_ausFirstBlockID[i] && iBlockID <= g_ausLastBlockID[i]) {
            int iBlockIndex = iBlockID - g_ausFirstBlockID[i];
            int iNumMessages = m_xMessageSet[i].GetNumberOfMessagesInBlock(iBlockIndex);
            for (int j = 0; j < iNumMessages; j++) {
                const Asura_StaticMessage *pxStaticMessage = m_xMessageSet[i].GetMessagePointer(iBlockIndex, j);
                if (Asura_StaticMessage_System::ShouldSendMessage(pxStaticMessage)) {
                    if (pxStaticMessage->m_fDelay > 0.0f || fDelay > 0.0f)
                        QueueMessage(iBlockID, j, pxStaticMessage, uFrom, fDelay);
                    else
                        SendMessage(pxStaticMessage, uFrom);
                }
            }
            return;
        }
    }
}

void Asura_StaticMessage_Handler::QueueMessage(int iBlockID, int iMessageIndex, const Asura_StaticMessage *pxStaticMessage,
                                               unsigned int uFrom, float fExtraDelay)
{
    bool bHasDisplacedMessage = false;
    Asura_DelayedStaticMessage xDisplacedMessage = {0, 0, 0.0f, 0};
    Asura_DelayedStaticMessage *pxNewDelayedMessage = 0;

    if (m_iNumDelayedMessages + m_iNumDelayedMessagesBeingSent < 100) {
        pxNewDelayedMessage = &m_xDelayedMessages[m_iNumDelayedMessages++];
    } else {
        Asura_DelayedStaticMessage *pxDelayedMessage = m_xDelayedMessages;
        Asura_DelayedStaticMessage *pxMessageToReplace = 0;
        float fLowestDelay = pxStaticMessage->m_fDelay + fExtraDelay;
        for (int i = 0; i < m_iNumDelayedMessages; i++, pxDelayedMessage++) {
            if (pxDelayedMessage->m_fDelay < fLowestDelay) {
                fLowestDelay = pxDelayedMessage->m_fDelay;
                pxMessageToReplace = pxDelayedMessage;
            }
        }
        if (pxMessageToReplace) {
            pxNewDelayedMessage = pxMessageToReplace;
            bHasDisplacedMessage = true;
            xDisplacedMessage = *pxMessageToReplace;
        }
    }

    if (!pxNewDelayedMessage) {
        SendMessage(pxStaticMessage, uFrom);
        return;
    }

    pxNewDelayedMessage->m_usBlockID = iBlockID;
    pxNewDelayedMessage->m_usMessageIndex = iMessageIndex;
    pxNewDelayedMessage->m_uFromGuid = uFrom;
    pxNewDelayedMessage->m_fDelay = pxStaticMessage->m_fDelay + fExtraDelay;

    if (bHasDisplacedMessage) {
        const Asura_StaticMessage *pxDisplacedStaticMessage =
            GetMessagePointer(xDisplacedMessage.m_usBlockID, xDisplacedMessage.m_usMessageIndex);
        if (pxDisplacedStaticMessage)
            SendMessage(pxDisplacedStaticMessage, xDisplacedMessage.m_uFromGuid);
    }
}

void Asura_StaticMessage_Handler::SendMessage(const Asura_StaticMessage *pxStaticMessage, unsigned int uFrom)
{
    Asura_Message *pxMessage = Asura_Network::CreateMessage(pxStaticMessage->m_usMsgID, pxStaticMessage->m_usDataSize, 0, 0);
    if (pxMessage) {
        pxMessage->To = pxStaticMessage->m_uSendTo;
        pxMessage->From = uFrom;
        if (pxStaticMessage->m_usDataSize)
            memcpy(pxMessage->m_pData, pxStaticMessage->m_pData, pxStaticMessage->m_usDataSize);
        Asura_Network::Send(pxMessage, true, true);
    }
}

inline void Asura_StaticMessageSet::DeleteMessageBlock(unsigned short usBlockIndex)
{
    if (usBlockIndex < m_usNumberOfMessageBlocks && m_pucNumberOfMessagesInBlock[usBlockIndex]) {
        Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_STATIC_MESSAGE);
        for (int i = 0; i < m_pucNumberOfMessagesInBlock[usBlockIndex]; i++)
            Asura_ResourceAllocator::DeallocateMemoryBlock<void>(m_ppxMessagesInBlock[usBlockIndex][i].m_pData);
        m_pucNumberOfMessagesInBlock[usBlockIndex] = 0;
        DeleteArray(m_ppxMessagesInBlock[usBlockIndex]);
        m_ppxMessagesInBlock[usBlockIndex] = 0;
        Asura_ResourceAllocator::PopResource();
    }
}

void Asura_StaticMessage_Handler::DeleteMessageBlock(unsigned short usBlockID)
{
    if (usBlockID == 0xffff)
        return;
    for (int i = 0; i < ASURA_STATICMESSAGE_NUMSETS; i++) {
        if (usBlockID >= g_ausFirstBlockID[i] && usBlockID <= g_ausLastBlockID[i]) {
            m_xMessageSet[i].DeleteMessageBlock(usBlockID - g_ausFirstBlockID[i]);
            return;
        }
    }
}

int Asura_StaticMessage_Handler::GetNumberOfMessagesInBlock(int iBlock)
{
    Asura_StaticMessageSetIndex eSet;
    int iBlockIndex;
    if (ConvertIDToIndex(iBlock, &iBlockIndex, &eSet)) {
        if (iBlockIndex == 0xffff)
            return 0;
        return m_xMessageSet[eSet].GetNumberOfMessagesInBlock(iBlockIndex);
    }
    return 0;
}

Asura_StaticMessage *Asura_StaticMessage_Handler::GetMessagePointer(int iBlock, int iIndex)
{
    Asura_StaticMessageSetIndex eSet;
    int iBlockIndex;
    if (ConvertIDToIndex(iBlock, &iBlockIndex, &eSet))
        return m_xMessageSet[eSet].GetMessagePointer(iBlockIndex, iIndex);
    return 0;
}

void Asura_StaticMessageSet::Shutdown()
{
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_STATIC_MESSAGE);
    if (m_ppxMessagesInBlock) {
        for (int i = 0; i < m_usNumberOfMessageBlocks; i++) {
            for (unsigned int j = 0; j < m_pucNumberOfMessagesInBlock[i]; j++)
                Asura_ResourceAllocator::DeallocateMemoryBlock<void>(m_ppxMessagesInBlock[i][j].m_pData);
            DeleteArray(m_ppxMessagesInBlock[i]);
        }
        DeleteArray(m_ppxMessagesInBlock);
        m_ppxMessagesInBlock = 0;
    }
    if (m_pucNumberOfMessagesInBlock) {
        DeleteArray(m_pucNumberOfMessagesInBlock);
        m_pucNumberOfMessagesInBlock = 0;
    }
    m_usNumberOfMessageBlocks = 0;
    Asura_ResourceAllocator::PopResource();
}

void Asura_StaticMessageSet::SetupStorageSpace(unsigned short usNumberOfMessageBlocks)
{
    m_usNumberOfMessageBlocks = usNumberOfMessageBlocks;
    if (m_usNumberOfMessageBlocks) {
        Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_STATIC_MESSAGE);
        NewArray(m_ppxMessagesInBlock, m_usNumberOfMessageBlocks);
        NewArray(m_pucNumberOfMessagesInBlock, m_usNumberOfMessageBlocks);
        Asura_ResourceAllocator::PopResource();
    }
}

void Asura_StaticMessage::DeallocateMessageData()
{
    if (m_pData) {
        Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_STATIC_MESSAGE);
        Asura_ResourceAllocator::DeallocateMemoryBlock<void>(m_pData);
        Asura_ResourceAllocator::PopResource();
        m_pData = 0;
        m_usDataSize = 0;
    }
}
