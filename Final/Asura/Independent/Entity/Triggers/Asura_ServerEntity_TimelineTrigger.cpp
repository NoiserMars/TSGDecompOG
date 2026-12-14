// Timeline trigger (classification 42). Runs a timer while active and sends each active message block whose time the
// timer passes. Looping timelines (bit 0 of m_uTimelineTriggerFlags) wrap at the latest block time; others deactivate
// past it. Messages: 14 restart, 24 / 25 switch a block (by hash), 43 set the timer, 45 set a block's time, 46 / 47
// deactivate / activate.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ServerEntity_TimelineTrigger.h"
#include "Asura_StaticMessage_System.h"
#include "Asura_Timers.h"
#include "Asura_Maths.h"
#include "MSL_math.h"
#include "Asura_Message.h"
#include "Asura_Entity_Classification.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

struct TimelineTriggerTimeData {
    unsigned int m_uHashID;
    float m_fTime;
};

// Sends every active block whose time lies in [fFrom, fTo).
static inline void SendMessagesInRange(Asura_ServerEntity_TimelineTrigger *pxTrigger, float fFrom, float fTo)
{
    Asura_TimelineTrigger_MessageBlock *pxBlock = pxTrigger->m_pxMessageBlocks;
    for (unsigned int u = 0; u < pxTrigger->m_uNumberOfMessageBlocks; u++, pxBlock++) {
        if (!(pxBlock->m_fTime < fFrom) && pxBlock->m_fTime < fTo && pxBlock->m_usMessageBlock != 0xffff &&
            pxBlock->m_bActive)
            Asura_StaticMessage_System::s_xHandler.SendMessages(pxBlock->m_usMessageBlock, pxTrigger->Guid, 0.0f);
    }
}

Asura_ServerEntity_TimelineTrigger::~Asura_ServerEntity_TimelineTrigger()
{
    delete[] m_pxMessageBlocks;
}

// The latest block time, cached in m_fMaxTriggerTime (negative = stale).
float Asura_ServerEntity_TimelineTrigger::GetMaxTriggerTime()
{
    if (m_fMaxTriggerTime < 0.0f) {
        m_fMaxTriggerTime = 0.0f;
        Asura_TimelineTrigger_MessageBlock *pxBlock = m_pxMessageBlocks;
        for (unsigned int u = 0; u < m_uNumberOfMessageBlocks; u++, pxBlock++)
            m_fMaxTriggerTime = Asura_Maths::Max(m_fMaxTriggerTime, pxBlock->m_fTime);
    }
    return m_fMaxTriggerTime;
}

Asura_ServerEntity_TimelineTrigger::Asura_ServerEntity_TimelineTrigger(unsigned int uGuid, const char *&pcChunkBuffer)
    : Asura_ServerEntity_Activatable(uGuid, pcChunkBuffer)
{
    Classification = AsuraEntityClass_TimelineTrigger;
    int iVersion = *(const int *)pcChunkBuffer;
    pcChunkBuffer += sizeof(int);
    m_fTimer = *(const float *)pcChunkBuffer;
    pcChunkBuffer += sizeof(float);
    m_uNumberOfMessageBlocks = *(const unsigned int *)pcChunkBuffer;
    pcChunkBuffer += sizeof(unsigned int);
    m_pxMessageBlocks = 0;
    if (m_uNumberOfMessageBlocks) {
        m_pxMessageBlocks = new Asura_TimelineTrigger_MessageBlock[m_uNumberOfMessageBlocks];
        for (unsigned int i = 0; i < m_uNumberOfMessageBlocks; i++) {
            m_pxMessageBlocks[i].m_uHashID = *(const unsigned int *)pcChunkBuffer;
            pcChunkBuffer += sizeof(unsigned int);
            m_pxMessageBlocks[i].m_fTime = *(const float *)pcChunkBuffer;
            pcChunkBuffer += sizeof(float);
            m_pxMessageBlocks[i].m_usMessageBlock = *(const unsigned short *)pcChunkBuffer;
            pcChunkBuffer += sizeof(unsigned short);
            m_pxMessageBlocks[i].m_usFlags = *(const unsigned short *)pcChunkBuffer;
            pcChunkBuffer += sizeof(unsigned short);
        }
    }
    m_fMaxTriggerTime = -1.0f;
    if (iVersion >= 1) {
        m_uTimelineTriggerFlags = *(const unsigned int *)pcChunkBuffer;
        pcChunkBuffer += sizeof(unsigned int);
    } else {
        m_uTimelineTriggerFlags = 0;
    }
    int iToolsDataSize = *(const int *)pcChunkBuffer;
    pcChunkBuffer += sizeof(int);
    pcChunkBuffer += iToolsDataSize;
}

int Asura_ServerEntity_TimelineTrigger::GetChunkBufferSize()
{
    int iChunkSize = Asura_ServerEntity_Activatable::GetChunkBufferSize();
    return iChunkSize + m_uNumberOfMessageBlocks * sizeof(Asura_TimelineTrigger_MessageBlock) + 20;
}

void Asura_ServerEntity_TimelineTrigger::FillInChunkBuffer(char *&pcChunkBuffer)
{
    Asura_ServerEntity_Activatable::FillInChunkBuffer(pcChunkBuffer);
    *(int *)pcChunkBuffer = 1;
    pcChunkBuffer += sizeof(int);
    *(float *)pcChunkBuffer = m_fTimer;
    pcChunkBuffer += sizeof(float);
    *(unsigned int *)pcChunkBuffer = m_uNumberOfMessageBlocks;
    pcChunkBuffer += sizeof(unsigned int);
    for (unsigned int i = 0; i < m_uNumberOfMessageBlocks; i++) {
        *(unsigned int *)pcChunkBuffer = m_pxMessageBlocks[i].m_uHashID;
        pcChunkBuffer += sizeof(unsigned int);
        *(float *)pcChunkBuffer = m_pxMessageBlocks[i].m_fTime;
        pcChunkBuffer += sizeof(float);
        *(unsigned short *)pcChunkBuffer = m_pxMessageBlocks[i].m_usMessageBlock;
        pcChunkBuffer += sizeof(unsigned short);
        *(unsigned short *)pcChunkBuffer = m_pxMessageBlocks[i].m_usFlags;
        pcChunkBuffer += sizeof(unsigned short);
    }
    *(unsigned int *)pcChunkBuffer = m_uTimelineTriggerFlags;
    pcChunkBuffer += sizeof(unsigned int);
    *(int *)pcChunkBuffer = 0;
    pcChunkBuffer += sizeof(int);
}

void Asura_ServerEntity_TimelineTrigger::Update()
{
    if (IsActive() && m_uNumberOfMessageBlocks)
        SetTimer(m_fTimer + Asura_Timers::GetGameTimeSlice());
    Asura_ServerEntity_Activatable::Update();
}

void Asura_ServerEntity_TimelineTrigger::SetTimer(float fTimer)
{
    float fOldTime = m_fTimer;
    m_fTimer = fTimer;
    if (IsActive() && m_uNumberOfMessageBlocks && fTimer > fOldTime) {
        if (!(m_uTimelineTriggerFlags & ASURA_TIMELINETRIGGER_FLAG_LOOPED)) {
            if (m_fTimer > GetMaxTriggerTime()) {
                m_bActive = false;
                SetNeverUpdates(true);
            }
        }
        SendMessagesInRange(this, fOldTime, m_fTimer);
        float fMaxTriggerTime = GetMaxTriggerTime();
        if ((m_uTimelineTriggerFlags & ASURA_TIMELINETRIGGER_FLAG_LOOPED) && IsActive() && m_fTimer > fMaxTriggerTime) {
            if (fMaxTriggerTime > 0.0f) {
                m_fTimer = fmod(m_fTimer, fMaxTriggerTime);
                SendMessagesInRange(this, 0.0f, m_fTimer);
            } else {
                m_fTimer = 0.0f;
            }
        }
    }
}

bool Asura_ServerEntity_TimelineTrigger::HandleMessage(const Asura_Message *pxMessage)
{
    if (!pxMessage)
        return false;
    switch (pxMessage->m_usMsgID) {
    case ASURA_MSG_TIMELINETRIGGER_ENABLEMESSAGE:
    case ASURA_MSG_TIMELINETRIGGER_DISABLEMESSAGE: {
        const unsigned int *puHashID = (const unsigned int *)pxMessage->m_pData;
        for (unsigned int u = 0; u < m_uNumberOfMessageBlocks; u++) {
            if (*puHashID == m_pxMessageBlocks[u].m_uHashID) {
                m_pxMessageBlocks[u].m_bActive = pxMessage->m_usMsgID == ASURA_MSG_TIMELINETRIGGER_ENABLEMESSAGE;
                break;
            }
        }
        return true;
    }
    case ASURA_MSG_SETTIMER:
        SetTimer(*(const float *)pxMessage->m_pData);
        return true;
    case ASURA_MSG_TIMELINETRIGGER_SETTRIGGERTIME: {
        const TimelineTriggerTimeData *pxData = (const TimelineTriggerTimeData *)pxMessage->m_pData;
        for (unsigned int u = 0; u < m_uNumberOfMessageBlocks; u++) {
            if (pxData->m_uHashID == m_pxMessageBlocks[u].m_uHashID) {
                Asura_TimelineTrigger_MessageBlock *pxBlock = &m_pxMessageBlocks[u];
                float fNewTime = pxData->m_fTime;
                float fOldTime = pxBlock->m_fTime;
                pxBlock->m_fTime = fNewTime;
                m_fMaxTriggerTime = -1.0f;
                if (IsActive() && fNewTime < m_fTimer && m_fTimer <= fOldTime &&
                    pxBlock->m_usMessageBlock != 0xffff && pxBlock->m_bActive)
                    Asura_StaticMessage_System::s_xHandler.SendMessages(pxBlock->m_usMessageBlock, Guid, 0.0f);
                break;
            }
        }
        return true;
    }
    case ASURA_MSG_PAUSETIMER:
        m_bActive = false;
        SetNeverUpdates(true);
        return true;
    case ASURA_MSG_UNPAUSETIMER:
        m_bActive = true;
        SetNeverUpdates(false);
        return true;
    case ASURA_MSG_RESET:
        m_fTimer = 0.0f;
        m_bActive = true;
        SetNeverUpdates(false);
        return true;
    }
    return Asura_ServerEntity_Activatable::HandleMessage(pxMessage);
}
