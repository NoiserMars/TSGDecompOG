// Time trigger (classification 1). Counts down while active (paused while a cutscene has the camera, if its flag says
// so) and triggers at zero, either once (then deactivates) or repeatedly (keeping the overshoot). Messages: 14 restart,
// 43 set elapsed time, 44 change the time keeping elapsed, 87 add time, 46 stop, 47 start. Chunk version 4 stores the
// flags as a word (3: a byte).
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ServerEntity_TimeTrigger.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Message.h"
#include "Asura_Render.h"
#include "Asura_Timers.h"
#include "MSL_math.h"
#include "Asura_Entity_Classification.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_ServerEntity_TimeTrigger::Asura_ServerEntity_TimeTrigger(unsigned int guid, const char *&chunkBuffer)
    : Asura_ServerEntity_Trigger(guid, chunkBuffer)
{
    Classification = AsuraEntityClass_TimeTrigger;
    int version = *(const int *)chunkBuffer;
    chunkBuffer += sizeof(int);
    Time = *(const float *)chunkBuffer;
    chunkBuffer += sizeof(float);
    if (version > 0) {
        m_fTimeRemaining = *(const float *)chunkBuffer;
        chunkBuffer += sizeof(float);
    } else {
        m_fTimeRemaining = Time;
    }
    if (version >= 4) {
        m_uTimeTriggerFlags = *(const unsigned int *)chunkBuffer;
        chunkBuffer += sizeof(unsigned int);
    } else if (version == 3) {
        unsigned char ucTemp = *(const unsigned char *)chunkBuffer;
        chunkBuffer += sizeof(unsigned char);
        m_uTimeTriggerFlags = ucTemp != 0;
    } else {
        m_uTimeTriggerFlags = 0;
    }
}

Asura_ServerEntity_TimeTrigger::~Asura_ServerEntity_TimeTrigger()
{
}

void Asura_ServerEntity_TimeTrigger::Update()
{
    bool bPauseDuringCutscenes = (m_uTimeTriggerFlags >> 1) & 1;
    if (m_bActive) {
        if (!bPauseDuringCutscenes || !Asura_Render::GetCutsceneHasCameraControl())
            m_fTimeRemaining -= Asura_Timers::GetGameTimeSlice();
    }
    Asura_ServerEntity_Trigger::Update();
}

bool Asura_ServerEntity_TimeTrigger::IsTriggered()
{
    if (m_fTimeRemaining <= 0.0f) {
        if (m_uTimeTriggerFlags & ASURA_TIMETRIGGER_FLAG_LOOPED) {
            if (Time > 0.0f)
                m_fTimeRemaining = Time + (float)fmod(m_fTimeRemaining, Time);
            else
                m_fTimeRemaining = 0.0f;
        } else {
            m_bActive = false;
            SetNeverUpdates(true);
            m_fTimeRemaining = Time;
        }
        return true;
    }
    return false;
}

void Asura_ServerEntity_TimeTrigger::Reset()
{
    m_fTimeRemaining = Time;
}

int Asura_ServerEntity_TimeTrigger::GetChunkBufferSize()
{
    return Asura_ServerEntity_Trigger::GetChunkBufferSize() + 16;
}

void Asura_ServerEntity_TimeTrigger::FillInChunkBuffer(char *&chunkBuffer)
{
    Asura_ServerEntity_Trigger::FillInChunkBuffer(chunkBuffer);
    *(int *)chunkBuffer = 4;
    chunkBuffer += sizeof(int);
    *(float *)chunkBuffer = Time;
    chunkBuffer += sizeof(float);
    *(float *)chunkBuffer = m_fTimeRemaining;
    chunkBuffer += sizeof(float);
    *(unsigned int *)chunkBuffer = m_uTimeTriggerFlags;
    chunkBuffer += sizeof(unsigned int);
}

void Asura_ServerEntity_TimeTrigger::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    Asura_ServerEntity_Trigger::WriteToChunkStream(xStream);
    xStream << 4;
    xStream << Time;
    xStream << m_fTimeRemaining;
    xStream << m_uTimeTriggerFlags;
}

bool Asura_ServerEntity_TimeTrigger::HandleMessage(const Asura_Message *pxMessage)
{
    if (IsDestroyed())
        return true;
    if (pxMessage) {
        switch (pxMessage->m_usMsgID) {
        case ASURA_MSG_RESET:
            Reset();
            m_bActive = true;
            SetNeverUpdates(false);
            return true;
        case ASURA_MSG_SETTIMER:
            m_fTimeRemaining = Time - *(const float *)pxMessage->m_pData;
            return true;
        case ASURA_MSG_TIMETRIGGER_SETTRIGGERTIME: {
            float fCurrentTime = Time - m_fTimeRemaining;
            Time = *(const float *)pxMessage->m_pData;
            m_fTimeRemaining = Time - fCurrentTime;
            return true;
        }
        case ASURA_MSG_TIMETRIGGER_ADDTIME:
            m_fTimeRemaining += *(const float *)pxMessage->m_pData;
            if (m_fTimeRemaining < 0.0f)
                m_fTimeRemaining = 0.0f;
            return true;
        case ASURA_MSG_PAUSETIMER:
            m_bActive = false;
            SetNeverUpdates(true);
            return true;
        case ASURA_MSG_UNPAUSETIMER:
            m_bActive = true;
            SetNeverUpdates(false);
            return true;
        }
    }
    return Asura_ServerEntity_Activatable::HandleMessage(pxMessage);
}
