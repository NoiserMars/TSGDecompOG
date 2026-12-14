// Counted trigger (classification 13). Counts triggers; each message block fires its static messages once the count
// reaches the block's trigger count (again only if retriggerable). Chunk versions 0 / 1 had a single block, taken from
// the trigger's own third message block. Messages: 14 reset count, 49 / 50 switch a block (by hash), 51 set a block's
// trigger count, 48 set the count, 86 add to it.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ServerEntity_CountedTrigger.h"
#include "Asura_StaticMessage_System.h"
#include "Asura_Message.h"
#include "Asura_Entity_Classification.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

struct CountedTriggerCountData {
    unsigned int m_uHashID;
    int m_iTriggerCount;
};

Asura_ServerEntity_CountedTrigger::Asura_ServerEntity_CountedTrigger(unsigned int uGuid, const char *&pcChunkBuffer)
    : Asura_ServerEntity_Trigger(uGuid, pcChunkBuffer)
{
    Classification = AsuraEntityClass_CountedTrigger;
    int iVersion = *(const int *)pcChunkBuffer;
    pcChunkBuffer += sizeof(int);
    if (iVersion < 2) {
        m_uNumberOfMessageBlocks = 1;
        m_pxMessageBlocks = new Asura_CountedTrigger_MessageBlock[1];
        {
            Asura_CountedTrigger_MessageBlock *pxBlock = m_pxMessageBlocks;
            pxBlock->m_uHashID = 0;
            pxBlock->m_iTriggerCount = 1;
            pxBlock->m_usMessageBlock = 0xffff;
            pxBlock->m_usFlags = 0;
            pxBlock->m_bActive = true;
            pxBlock->m_bRetriggerable = true;
        }
        m_pxMessageBlocks[0].m_usMessageBlock = MessageBlock[2];
        MessageBlock[2] = 0xffff;
        m_pxMessageBlocks[0].m_iTriggerCount = *(const int *)pcChunkBuffer;
        pcChunkBuffer += sizeof(int);
        {
            int iRemainingInputs = m_pxMessageBlocks[0].m_iTriggerCount;
            if (iVersion > 0) {
                iRemainingInputs = *(const int *)pcChunkBuffer;
                pcChunkBuffer += sizeof(int);
            }
            m_iCounter = m_pxMessageBlocks[0].m_iTriggerCount - iRemainingInputs;
        }
    } else {
        m_iCounter = *(const int *)pcChunkBuffer;
        pcChunkBuffer += sizeof(int);
        m_uNumberOfMessageBlocks = *(const unsigned int *)pcChunkBuffer;
        pcChunkBuffer += sizeof(unsigned int);
        m_pxMessageBlocks = m_uNumberOfMessageBlocks ? new Asura_CountedTrigger_MessageBlock[m_uNumberOfMessageBlocks] : 0;
        for (unsigned int i = 0; i < m_uNumberOfMessageBlocks; i++) {
            m_pxMessageBlocks[i].m_uHashID = *(const unsigned int *)pcChunkBuffer;
            pcChunkBuffer += sizeof(unsigned int);
            m_pxMessageBlocks[i].m_iTriggerCount = *(const int *)pcChunkBuffer;
            pcChunkBuffer += sizeof(int);
            m_pxMessageBlocks[i].m_usMessageBlock = *(const unsigned short *)pcChunkBuffer;
            pcChunkBuffer += sizeof(unsigned short);
            m_pxMessageBlocks[i].m_usFlags = *(const unsigned short *)pcChunkBuffer;
            pcChunkBuffer += sizeof(unsigned short);
        }
        int iToolsDataSize = *(const int *)pcChunkBuffer;
        pcChunkBuffer += sizeof(int);
        pcChunkBuffer += iToolsDataSize;
    }
}

Asura_ServerEntity_CountedTrigger::~Asura_ServerEntity_CountedTrigger()
{
    delete[] m_pxMessageBlocks;
}

bool Asura_ServerEntity_CountedTrigger::HandleMessage(const Asura_Message *pxMessage)
{
    if (IsDestroyed())
        return true;
    if (pxMessage) {
        switch (pxMessage->m_usMsgID) {
        case ASURA_MSG_RESET:
            m_iCounter = 0;
            return true;
        case ASURA_MSG_COUNTEDTRIGGER_ENABLEMESSAGE:
        case ASURA_MSG_COUNTEDTRIGGER_DISABLEMESSAGE: {
            const unsigned int *puHashID = (const unsigned int *)pxMessage->m_pData;
            for (unsigned int u = 0; u < m_uNumberOfMessageBlocks; u++) {
                if (*puHashID == m_pxMessageBlocks[u].m_uHashID) {
                    m_pxMessageBlocks[u].m_bActive = pxMessage->m_usMsgID == ASURA_MSG_COUNTEDTRIGGER_ENABLEMESSAGE;
                    break;
                }
            }
            return true;
        }
        case ASURA_MSG_COUNTEDTRIGGER_SETTRIGGERCOUNT: {
            const CountedTriggerCountData *pxData = (const CountedTriggerCountData *)pxMessage->m_pData;
            for (unsigned int u = 0; u < m_uNumberOfMessageBlocks; u++) {
                if (pxData->m_uHashID == m_pxMessageBlocks[u].m_uHashID) {
                    Asura_CountedTrigger_MessageBlock *pxBlock = &m_pxMessageBlocks[u];
                    int iOldTriggerCount;
                    int iNewTriggerCount = pxData->m_iTriggerCount;
                    iOldTriggerCount = pxBlock->m_iTriggerCount;
                    pxBlock->m_iTriggerCount = iNewTriggerCount;
                    if (IsActive() && pxBlock->m_bActive && iNewTriggerCount <= m_iCounter &&
                        m_iCounter < iOldTriggerCount) {
                        if (!pxBlock->m_bRetriggerable)
                            pxBlock->m_bActive = false;
                        if (pxBlock->m_usMessageBlock != 0xffff)
                            Asura_StaticMessage_System::s_xHandler.SendMessages(pxBlock->m_usMessageBlock, Guid, 0.0f);
                    }
                    break;
                }
            }
            return true;
        }
        case ASURA_MSG_COUNTEDTRIGGER_SETCOUNTER: {
            int iOldCount = m_iCounter;
            m_iCounter = *(const int *)pxMessage->m_pData;
            TriggerMessages(iOldCount, m_iCounter);
            return true;
        }
        case ASURA_MSG_COUNTEDTRIGGER_ADDCOUNTER: {
            int iOldCount = m_iCounter;
            m_iCounter += *(const int *)pxMessage->m_pData;
            if (m_iCounter < 0)
                m_iCounter = 0;
            TriggerMessages(iOldCount, m_iCounter);
            return true;
        }
        }
    }
    return Asura_ServerEntity_Activatable::HandleMessage(pxMessage);
}

void Asura_ServerEntity_CountedTrigger::OnTrigger()
{
    m_iCounter++;
    TriggerMessages(m_iCounter - 1, m_iCounter);
}

void Asura_ServerEntity_CountedTrigger::OnUnTrigger()
{
    if (--m_iCounter < 0)
        m_iCounter = 0;
}

void Asura_ServerEntity_CountedTrigger::TriggerMessages(int iOldCounter, int iNewCounter)
{
    if (IsActive() && iNewCounter > iOldCounter) {
        Asura_CountedTrigger_MessageBlock *pxMessage = m_pxMessageBlocks;
        for (unsigned int i = 0; i < m_uNumberOfMessageBlocks; i++, pxMessage++) {
            if (pxMessage->m_bActive && iOldCounter < pxMessage->m_iTriggerCount && iNewCounter >= pxMessage->m_iTriggerCount) {
                if (!pxMessage->m_bRetriggerable)
                    pxMessage->m_bActive = false;
                if (pxMessage->m_usMessageBlock != 0xffff)
                    Asura_StaticMessage_System::s_xHandler.SendMessages(pxMessage->m_usMessageBlock, Guid, 0.0f);
            }
        }
    }
}

int Asura_ServerEntity_CountedTrigger::GetChunkBufferSize()
{
    int iChunkSize = Asura_ServerEntity_Trigger::GetChunkBufferSize();
    return iChunkSize + m_uNumberOfMessageBlocks * sizeof(Asura_CountedTrigger_MessageBlock) + 16;
}

void Asura_ServerEntity_CountedTrigger::FillInChunkBuffer(char *&pcChunkBuffer)
{
    Asura_ServerEntity_Trigger::FillInChunkBuffer(pcChunkBuffer);
    *(int *)pcChunkBuffer = 2;
    pcChunkBuffer += sizeof(int);
    *(int *)pcChunkBuffer = m_iCounter;
    pcChunkBuffer += sizeof(int);
    *(unsigned int *)pcChunkBuffer = m_uNumberOfMessageBlocks;
    pcChunkBuffer += sizeof(unsigned int);
    for (unsigned int i = 0; i < m_uNumberOfMessageBlocks; i++) {
        *(unsigned int *)pcChunkBuffer = m_pxMessageBlocks[i].m_uHashID;
        pcChunkBuffer += sizeof(unsigned int);
        *(int *)pcChunkBuffer = m_pxMessageBlocks[i].m_iTriggerCount;
        pcChunkBuffer += sizeof(int);
        *(unsigned short *)pcChunkBuffer = m_pxMessageBlocks[i].m_usMessageBlock;
        pcChunkBuffer += sizeof(unsigned short);
        *(unsigned short *)pcChunkBuffer = m_pxMessageBlocks[i].m_usFlags;
        pcChunkBuffer += sizeof(unsigned short);
    }
    *(int *)pcChunkBuffer = 0;
    pcChunkBuffer += sizeof(int);
}
