// Splitter block. When triggered fires the message blocks of its outputs: all active ones, the next active one in
// sequence, or one picked at random by weight. Delayed outputs wait on a timer (Update counts it down by the game time
// slice). 6 / 7 activate / deactivate one output.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ServerEntity_SplitterBlock.h"
#include "Asura_StaticMessage_System.h"
#include "Asura_Message.h"
#include "Asura_Random.h"
#include "Asura_Timers.h"
#include "Asura_Maths.h"
#include "Asura_Entity_Classification.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_ServerEntity_SplitterBlock::~Asura_ServerEntity_SplitterBlock()
{
    delete[] m_pxOutputs;
    delete[] m_pfOutputTimers;
}

Asura_ServerEntity_SplitterBlock::Asura_ServerEntity_SplitterBlock(unsigned int uGuid, const char *&pcChunkBuffer)
    : Asura_ServerEntity_Activatable(uGuid, pcChunkBuffer)
{
    Classification = AsuraEntityClass_SplitterBlock;
    int iVersion = *(const int *)pcChunkBuffer;
    pcChunkBuffer += sizeof(int);
    m_uSplitterFlags = *(const unsigned int *)pcChunkBuffer;
    pcChunkBuffer += sizeof(unsigned int);
    if (iVersion <= 2)
        m_uSplitterFlags &= ~(ASURA_SPLITTERBLOCK_FLAG_WEIGHTED_RANDOM | ASURA_SPLITTERBLOCK_FLAG_ONE_SHOT_OUTPUTS);
    m_uNumberOfOutputs = *(const unsigned int *)pcChunkBuffer;
    pcChunkBuffer += sizeof(unsigned int);
    m_pxOutputs = 0;
    m_pfOutputTimers = 0;
    if (m_uNumberOfOutputs) {
        m_pxOutputs = new Asura_SplitterBlockOutput[m_uNumberOfOutputs];
        if (NeedsTimerArray())
            m_pfOutputTimers = new float[m_uNumberOfOutputs];
        else
            SetNeverUpdates(true);
        for (unsigned int i = 0; i < m_uNumberOfOutputs; i++) {
            m_pxOutputs[i] = *(const Asura_SplitterBlockOutput *)pcChunkBuffer;
            pcChunkBuffer += sizeof(Asura_SplitterBlockOutput);
            if (iVersion < 2)
                m_pxOutputs[i].m_usSpareBits = 0;
            if (HasTimerArray()) {
                m_pfOutputTimers[i] = *(const float *)pcChunkBuffer;
                pcChunkBuffer += sizeof(float);
            }
        }
    }
    if (iVersion > 2) {
        m_fOutputMinDelayTime = *(const float *)pcChunkBuffer;
        pcChunkBuffer += sizeof(float);
        m_fOutputMaxDelayTime = *(const float *)pcChunkBuffer;
        pcChunkBuffer += sizeof(float);
    } else {
        m_fOutputMinDelayTime = 0.0f;
        m_fOutputMaxDelayTime = 0.0f;
    }
    if (iVersion >= 4) {
        m_uNextOutputToTrigger = *(const unsigned int *)pcChunkBuffer;
        pcChunkBuffer += sizeof(unsigned int);
    } else {
        m_uNextOutputToTrigger = 0;
    }
    if (iVersion >= 5) {
        int iToolsDataSize = *(const int *)pcChunkBuffer;
        pcChunkBuffer += sizeof(int);
        pcChunkBuffer += iToolsDataSize;
    }
}

int Asura_ServerEntity_SplitterBlock::GetChunkBufferSize()
{
    int iChunkSize = Asura_ServerEntity_Activatable::GetChunkBufferSize();
    if (NeedsTimerArray())
        iChunkSize += m_uNumberOfOutputs * sizeof(float);
    iChunkSize += m_uNumberOfOutputs * sizeof(Asura_SplitterBlockOutput);
    iChunkSize += 7 * sizeof(int);
    return iChunkSize;
}

void Asura_ServerEntity_SplitterBlock::FillInChunkBuffer(char *&pcChunkBuffer)
{
    Asura_ServerEntity_Activatable::FillInChunkBuffer(pcChunkBuffer);
    *(int *)pcChunkBuffer = 6;
    pcChunkBuffer += sizeof(int);
    *(unsigned int *)pcChunkBuffer = m_uSplitterFlags;
    pcChunkBuffer += sizeof(unsigned int);
    *(unsigned int *)pcChunkBuffer = m_uNumberOfOutputs;
    pcChunkBuffer += sizeof(unsigned int);
    for (unsigned int i = 0; i < m_uNumberOfOutputs; i++) {
        *(unsigned short *)pcChunkBuffer = m_pxOutputs[i].m_usMessageBlock;
        pcChunkBuffer += sizeof(unsigned short);
        *(unsigned short *)pcChunkBuffer = m_pxOutputs[i].m_usFlags;
        pcChunkBuffer += sizeof(unsigned short);
        *(unsigned int *)pcChunkBuffer = m_pxOutputs[i].m_uWeight;
        pcChunkBuffer += sizeof(unsigned int);
        if (NeedsTimerArray()) {
            *(float *)pcChunkBuffer = m_pfOutputTimers[i];
            pcChunkBuffer += sizeof(float);
        }
    }
    *(float *)pcChunkBuffer = m_fOutputMinDelayTime;
    pcChunkBuffer += sizeof(float);
    *(float *)pcChunkBuffer = m_fOutputMaxDelayTime;
    pcChunkBuffer += sizeof(float);
    *(unsigned int *)pcChunkBuffer = m_uNextOutputToTrigger;
    pcChunkBuffer += sizeof(unsigned int);
    *(int *)pcChunkBuffer = 0;
    pcChunkBuffer += sizeof(int);
}

inline void Asura_ServerEntity_SplitterBlock::TriggerOutput(int iIndex, bool bDelayOutput)
{
    float fDelay = 0.0f;
    if (bDelayOutput && (m_uSplitterFlags & ASURA_SPLITTERBLOCK_FLAG_DELAYED_OUTPUTS))
        fDelay = Asura_Random::GetFloat(m_fOutputMinDelayTime, m_fOutputMaxDelayTime);
    if (fDelay && !(m_uSplitterFlags & ASURA_SPLITTERBLOCK_FLAG_NO_DELAY)) {
        if (m_pfOutputTimers[iIndex] > 0.0f)
            m_pfOutputTimers[iIndex] = Asura_Maths::Min(fDelay, m_pfOutputTimers[iIndex]);
        else
            m_pfOutputTimers[iIndex] = fDelay;
    } else {
        Asura_StaticMessage_System::s_xHandler.SendMessages(m_pxOutputs[iIndex].m_usMessageBlock, Guid, fDelay);
        if (m_uSplitterFlags & ASURA_SPLITTERBLOCK_FLAG_ONE_SHOT_OUTPUTS)
            m_pxOutputs[iIndex].m_bActive = 0;
    }
}

void Asura_ServerEntity_SplitterBlock::Update()
{
    if (HasTimerArray() && IsActive()) {
        for (unsigned int i = 0; i < m_uNumberOfOutputs; i++) {
            if (m_pfOutputTimers[i] > 0.0f) {
                m_pfOutputTimers[i] -= Asura_Timers::GetGameTimeSlice();
                if (m_pfOutputTimers[i] < 0.0f) {
                    m_pfOutputTimers[i] = 0.0f;
                    TriggerOutput(i, false);
                }
            }
        }
    }
}

bool Asura_ServerEntity_SplitterBlock::HandleMessage(const Asura_Message *pxMessage)
{
    if (!pxMessage)
        return false;
    switch (pxMessage->m_usMsgID) {
    case ASURA_MSG_SPLITTER_ACTIVATEOUTPUT:
    case ASURA_MSG_SPLITTER_DEACTIVATEOUTPUT: {
        const Asura_Message_SplitterBlock_ActivateOutput *pxMessageData =
            (const Asura_Message_SplitterBlock_ActivateOutput *)pxMessage->m_pData;
        if (pxMessageData->m_uOutputIndex < m_uNumberOfOutputs) {
            m_pxOutputs[pxMessageData->m_uOutputIndex].m_bActive = pxMessage->m_usMsgID == ASURA_MSG_SPLITTER_ACTIVATEOUTPUT;
            if (m_pfOutputTimers && !m_pxOutputs[pxMessageData->m_uOutputIndex].m_bActive)
                m_pfOutputTimers[pxMessageData->m_uOutputIndex] = 0.0f;
        }
        return true;
    }
    }
    return Asura_ServerEntity_Activatable::HandleMessage(pxMessage);
}

void Asura_ServerEntity_SplitterBlock::OnTrigger()
{
    if (m_uSplitterFlags & ASURA_SPLITTERBLOCK_FLAG_SEQUENTIAL) {
        for (unsigned int uChecked = 0; uChecked < m_uNumberOfOutputs; uChecked++) {
            if (m_uNextOutputToTrigger >= m_uNumberOfOutputs)
                m_uNextOutputToTrigger = 0;
            if (m_pxOutputs[m_uNextOutputToTrigger].m_bActive) {
                TriggerOutput(m_uNextOutputToTrigger, true);
                m_uNextOutputToTrigger++;
                return;
            }
            m_uNextOutputToTrigger++;
        }
    } else if (m_uSplitterFlags & ASURA_SPLITTERBLOCK_FLAG_WEIGHTED_RANDOM) {
        unsigned int uTotalWeight = 0;
        for (unsigned int i = 0; i < m_uNumberOfOutputs; i++) {
            if (m_pxOutputs[i].m_bActive)
                uTotalWeight += m_pxOutputs[i].m_uWeight;
        }
        if (uTotalWeight) {
            unsigned int uRandom = Asura_Random::GetInt(0, uTotalWeight - 1);
            for (unsigned int i = 0; i < m_uNumberOfOutputs; i++) {
                if (m_pxOutputs[i].m_bActive) {
                    if (uRandom < m_pxOutputs[i].m_uWeight) {
                        TriggerOutput(i, true);
                        return;
                    }
                    uRandom -= m_pxOutputs[i].m_uWeight;
                }
            }
        }
    } else {
        for (unsigned int i = 0; i < m_uNumberOfOutputs; i++) {
            if (m_pxOutputs[i].m_bActive)
                TriggerOutput(i, true);
        }
    }
}

void Asura_ServerEntity_SplitterBlock::OnDeactivation()
{
    if (HasTimerArray()) {
        for (unsigned int i = 0; i < m_uNumberOfOutputs; i++)
            m_pfOutputTimers[i] = 0.0f;
    }
    Asura_ServerEntity_Activatable::OnDeactivation();
}
