// Logic trigger (classification 38). Combines the active flags of its named inputs (20 / 21 set / clear one, by hash);
// sends its on / off message block when the combination changes (if bit 0 of m_uLogicFlags is set) or when triggered
// (message 5).
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ServerEntity_LogicTrigger.h"
#include "Asura_StaticMessage_System.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Message.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

template <> inline Asura_Hashed_List<Asura_ServerEntity_LogicTrigger>::Asura_Hashed_List(
    const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Asura_ServerEntity_LogicTrigger> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Asura_ServerEntity_LogicTrigger>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

// The logic-trigger list has 32 buckets.
Asura_Hashed_List<Asura_ServerEntity_LogicTrigger> Asura_ServerEntity_LogicTrigger::s_xList(5);

Asura_ServerEntity_LogicTrigger::~Asura_ServerEntity_LogicTrigger()
{
    s_xList.RemoveFromList(this);
    delete[] m_pxInputs;
}

void Asura_ServerEntity_LogicTrigger::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    Asura_ServerEntity_Activatable::ReadFromChunkStream(xStream);
    int iVersion;
    xStream >> iVersion;
    xStream >> m_uType;
    xStream >> m_uNumberOfInputs;
    xStream >> m_usMessageBlockOn;
    xStream >> m_usMessageBlockOff;
    if (iVersion >= 2)
        xStream >> m_uLogicFlags;
    m_pxInputs = 0;
    if (m_uNumberOfInputs) {
        m_pxInputs = new Asura_LogicTriggerInput[m_uNumberOfInputs];
        for (unsigned int i = 0; i < m_uNumberOfInputs; i++) {
            xStream >> m_pxInputs[i].m_uHashID;
            xStream >> m_pxInputs[i].m_uFlags;
        }
    }
    int iToolsDataSize;
    xStream >> iToolsDataSize;
    if (iToolsDataSize)
        xStream.Skip(iToolsDataSize);
}

void Asura_ServerEntity_LogicTrigger::CreateFromChunkBuffer(unsigned int uGuid, const char *&pcChunkBuffer)
{
    Asura_ServerEntity_LogicTrigger *pxTrigger = new Asura_ServerEntity_LogicTrigger(uGuid);
    Asura_Chunk_ChunkBuffer_Stream xStream(pcChunkBuffer);
    pxTrigger->ReadFromChunkStream(xStream);
}

void Asura_ServerEntity_LogicTrigger::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    Asura_ServerEntity_Activatable::WriteToChunkStream(xStream);
    xStream << 2;
    xStream << m_uType;
    xStream << m_uNumberOfInputs;
    xStream << m_usMessageBlockOn;
    xStream << m_usMessageBlockOff;
    xStream << m_uLogicFlags;
    for (unsigned int i = 0; i < m_uNumberOfInputs; i++) {
        xStream << m_pxInputs[i].m_uHashID;
        xStream << m_pxInputs[i].m_uFlags;
    }
    xStream << 0;
}

bool Asura_ServerEntity_LogicTrigger::HandleMessage(const Asura_Message *pxMessage)
{
    if (!pxMessage)
        return false;
    switch (pxMessage->m_usMsgID) {
    case ASURA_MSG_LOGICTRIGGER_INPUTON:
    case ASURA_MSG_LOGICTRIGGER_INPUTOFF: {
        const unsigned int *puHashID = (const unsigned int *)pxMessage->m_pData;
        for (unsigned int i = 0; i < m_uNumberOfInputs; i++) {
            if (*puHashID == m_pxInputs[i].m_uHashID) {
                bool bOldState = EvaluateState();
                m_pxInputs[i].m_bActive = pxMessage->m_usMsgID == ASURA_MSG_LOGICTRIGGER_INPUTON;
                bool bNewState = EvaluateState();
                if ((m_uLogicFlags & ASURA_LOGICTRIGGER_FLAG_SEND_ON_CHANGE) && bNewState != bOldState && IsActive()) {
                    if (bNewState) {
                        if (m_usMessageBlockOn != 0xffff)
                            Asura_StaticMessage_System::s_xHandler.SendMessages(m_usMessageBlockOn, Guid, 0.0f);
                    } else {
                        if (m_usMessageBlockOff != 0xffff)
                            Asura_StaticMessage_System::s_xHandler.SendMessages(m_usMessageBlockOff, Guid, 0.0f);
                    }
                }
                break;
            }
        }
        return true;
    }
    case ASURA_MSG_TRIGGER:
        if (IsActive()) {
            if (EvaluateState()) {
                if (m_usMessageBlockOn != 0xffff)
                    Asura_StaticMessage_System::s_xHandler.SendMessages(m_usMessageBlockOn, Guid, 0.0f);
            } else {
                if (m_usMessageBlockOff != 0xffff)
                    Asura_StaticMessage_System::s_xHandler.SendMessages(m_usMessageBlockOff, Guid, 0.0f);
            }
        }
        return true;
    }
    return Asura_ServerEntity_Activatable::HandleMessage(pxMessage);
}

bool Asura_ServerEntity_LogicTrigger::EvaluateState()
{
    if (m_uNumberOfInputs == 0)
        return false;
    bool m_bResult = false;
    switch (m_uType) {
    case ASURA_LOGICTRIGGER_AND:
        m_bResult = m_pxInputs[0].m_bActive;
        for (unsigned int u = 1; u < m_uNumberOfInputs; u++)
            m_bResult = m_bResult && m_pxInputs[u].m_bActive;
        break;
    case ASURA_LOGICTRIGGER_OR:
        m_bResult = m_pxInputs[0].m_bActive;
        for (unsigned int u = 1; u < m_uNumberOfInputs; u++)
            m_bResult = m_bResult || m_pxInputs[u].m_bActive;
        break;
    case ASURA_LOGICTRIGGER_XOR:
        m_bResult = m_pxInputs[0].m_bActive;
        for (unsigned int u = 1; u < m_uNumberOfInputs; u++)
            if (m_pxInputs[u].m_bActive)
                m_bResult = !m_bResult;
        break;
    }
    return m_bResult;
}
