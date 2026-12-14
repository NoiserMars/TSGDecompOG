// Clock trigger (classification 36). Polls the platform clock every s_fUpdatePeriod seconds. Sends its message blocks
// on the quarter, half and three-quarter hour, on the hour (optionally followed by one chime per hour, m_fRepeatDelay
// apart, on the hour-count block), and when the clock passes a specified time. Hour and minute hand objects (physical
// objects looked up by GUID) are turned to the current time by replacing the roll of their orientation (30 degrees
// per hour, 6 per minute).
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ServerEntity_ClockTrigger.h"
#include "Asura_Time_System.h"
#include "Asura_Timers.h"
#include "Asura_StaticMessage_System.h"
#include "Asura_StreamValueViews.h"         // Asura_Euler_3 FromMatrix / ToMatrix, Asura_Matrix_3x3
#include "Asura_Euler_3_FromMatrix.h"      // Asura_Euler_3::FromMatrix
#include "Asura_Attractor_EntityViews.h"    // Asura_ServerEntity_PhysicalObject::FindEntity
#include "Asura_Guid.h"
#include "Asura_Entity_Classification.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// How often the clock is polled, in seconds.
float Asura_ServerEntity_ClockTrigger::s_fUpdatePeriod = 1.0f;

// Sends one message block, skipped when unset (0xffff).
inline void Asura_ServerEntity_ClockTrigger::SendMessagesInMessageBlock(const int iMessageType)
{
    if (m_ausTriggerMessageBlocks[iMessageType] != 0xffff)
    {
        Asura_StaticMessage_System::s_xHandler.SendMessages(m_ausTriggerMessageBlocks[iMessageType], Guid, 0.0f);
    }
}

// Turn a hand to the current hour or minute. Hour taken modulo 12. Keeps the current orientation's Euler angles except
// the roll (z), which becomes the hand angle; sets the rebuilt matrix and asks the server entity for a client update.
inline void Asura_ServerEntity_ClockTrigger::UpdateHourHandOrientation(const unsigned char ucHour)
{
    if (m_uHourHandObjectGuid != ASURA_GUID_UNREGISTERED)
    {
        Asura_ServerEntity_PhysicalObject *pxHourHand = Asura_ServerEntity_PhysicalObject::FindEntity(m_uHourHandObjectGuid);
        if (pxHourHand)
        {
            const unsigned char ucDialHour = ucHour % 12;
            const float fAngle = ucDialHour * (6.2831855f * (1.0f / 12.0f));
            Asura_Euler_3 xEuler;
            xEuler.FromMatrix(*pxHourHand->GetOrientation());
            xEuler.z = fAngle;
            Asura_Matrix_3x3 xNewOrient;
            xEuler.ToMatrix(xNewOrient);
            pxHourHand->SetOrientation(xNewOrient);
            pxHourHand->RequestClientUpdate();
        }
    }
}

inline void Asura_ServerEntity_ClockTrigger::UpdateMinuteHandOrientation(const unsigned char ucMinute)
{
    if (m_uMinuteHandObjectGuid != ASURA_GUID_UNREGISTERED)
    {
        Asura_ServerEntity_PhysicalObject *pxMinuteHand =
            Asura_ServerEntity_PhysicalObject::FindEntity(m_uMinuteHandObjectGuid);
        if (pxMinuteHand)
        {
            const float fAngle = ucMinute * (6.2831855f * (1.0f / 60.0f));
            Asura_Euler_3 xEuler;
            xEuler.FromMatrix(*pxMinuteHand->GetOrientation());
            xEuler.z = fAngle;
            Asura_Matrix_3x3 xNewOrient;
            xEuler.ToMatrix(xNewOrient);
            pxMinuteHand->SetOrientation(xNewOrient);
            pxMinuteHand->RequestClientUpdate();
        }
    }
}

// Init list copies the current time and sets defaults (both hand GUIDs 999). Version 1 reads the full record and the
// six message blocks; version 0 has no hand GUIDs and sets them to 999 again. After that the server never pushes
// client updates by itself, and the hands are set from the current time.
Asura_ServerEntity_ClockTrigger::Asura_ServerEntity_ClockTrigger(unsigned int uGuid, const char *&pcChunkBuffer)
    : Asura_ServerEntity_Trigger(uGuid, pcChunkBuffer),
      m_fUpdateTimer(0.0f),
      m_xPrevTime(*Asura_Time_System::GetCurrentDateAndTime()),
      m_eHourRepeatState(UNSET),
      m_ucNumHourRepeats(0),
      m_fHourRepeatTimer(0.0f),
      m_iTriggerType(TRIGGER_TYPE_UNSET),
      m_bIncludeHourCount(false),
      m_fRepeatDelay(0.0f),
      m_fTimeBetweenRepeats(0.0f),
      m_iSpecifiedTimeHour(0),
      m_iSpecifiedTimeMinute(0),
      m_iSpecifiedTimeSecond(0),
      m_uHourHandObjectGuid(ASURA_GUID_UNREGISTERED),
      m_uMinuteHandObjectGuid(ASURA_GUID_UNREGISTERED)
{
    Classification = AsuraEntityClass_ClockTrigger;

    int iVersion;
    iVersion = *(const int *)pcChunkBuffer; pcChunkBuffer += sizeof(int);

    if (iVersion == ChunkData::CURRENT_VERSION)
    {
        ChunkData xChunkData;
        xChunkData = *(const ChunkData *)pcChunkBuffer; pcChunkBuffer += sizeof(ChunkData);

        m_iTriggerType = xChunkData.m_iTriggerType;
        m_bIncludeHourCount = xChunkData.m_bIncludeHourCount;
        m_fRepeatDelay = xChunkData.m_fRepeatDelay;
        m_fTimeBetweenRepeats = xChunkData.m_fTimeBetweenRepeats;
        m_iSpecifiedTimeHour = xChunkData.m_iSpecifiedTimeHour;
        m_iSpecifiedTimeMinute = xChunkData.m_iSpecifiedTimeMinute;
        m_iSpecifiedTimeSecond = xChunkData.m_iSpecifiedTimeSecond;
        m_uHourHandObjectGuid = xChunkData.m_uHourHandObjectGuid;
        m_uMinuteHandObjectGuid = xChunkData.m_uMinuteHandObjectGuid;

        for (int i = 0; i < NUM_TRIGGER_TYPES; i++)
        {
            m_ausTriggerMessageBlocks[i] = *(const unsigned short *)pcChunkBuffer; pcChunkBuffer += sizeof(unsigned short);
        }
    }
    else if (iVersion == 0)
    {
        ChunkData_V0 xChunkData;
        xChunkData = *(const ChunkData_V0 *)pcChunkBuffer; pcChunkBuffer += sizeof(ChunkData_V0);

        m_iTriggerType = xChunkData.m_iTriggerType;
        m_bIncludeHourCount = xChunkData.m_bIncludeHourCount;
        m_fRepeatDelay = xChunkData.m_fRepeatDelay;
        m_fTimeBetweenRepeats = xChunkData.m_fTimeBetweenRepeats;
        m_iSpecifiedTimeHour = xChunkData.m_iSpecifiedTimeHour;
        m_iSpecifiedTimeMinute = xChunkData.m_iSpecifiedTimeMinute;
        m_iSpecifiedTimeSecond = xChunkData.m_iSpecifiedTimeSecond;
        m_uHourHandObjectGuid = ASURA_GUID_UNREGISTERED;
        m_uMinuteHandObjectGuid = ASURA_GUID_UNREGISTERED;

        for (int i = 0; i < NUM_TRIGGER_TYPES; i++)
        {
            m_ausTriggerMessageBlocks[i] = *(const unsigned short *)pcChunkBuffer; pcChunkBuffer += sizeof(unsigned short);
        }
    }

    SetNeverUpdateClient();

    Asura_Time *xCurrentTime = Asura_Time_System::GetCurrentDateAndTime();
    UpdateHourHandOrientation(xCurrentTime->m_ucHour);
    UpdateMinuteHandOrientation(xCurrentTime->m_ucMinute);
}

// Nothing once destroyed. The clock is polled when the update timer runs out. Each enabled trigger type sends its block
// when the clock has just crossed its moment (previous poll's minute one less, hour changed, or the clock reached the
// specified time from another time). Hands follow hour and minute changes; the poll's time is kept. Hour chimes run
// every frame.
void Asura_ServerEntity_ClockTrigger::Update()
{
    if (IsDestroyed())
        return;

    m_fUpdateTimer -= Asura_Timers::GetGameTimeSlice();
    if (m_fUpdateTimer <= 0.0f)
    {
        m_fUpdateTimer += s_fUpdatePeriod;

        Asura_Time *xCurrentTime = Asura_Time_System::GetCurrentDateAndTime();

        if (m_iTriggerType & TRIGGER_ON_THE_QUARTER_HOUR)
        {
            if (xCurrentTime->m_ucMinute == 15 && m_xPrevTime.m_ucMinute == 14)
            {
                SendMessagesInMessageBlock(QUARTER_HOUR_MESSAGES);
            }
        }

        if (m_iTriggerType & TRIGGER_ON_THE_HALF_HOUR)
        {
            if (xCurrentTime->m_ucMinute == 30 && m_xPrevTime.m_ucMinute == 29)
            {
                SendMessagesInMessageBlock(HALF_HOUR_MESSAGES);
            }
        }

        if (m_iTriggerType & TRIGGER_ON_THE_THREE_QUARTER_HOUR)
        {
            if (xCurrentTime->m_ucMinute == 45 && m_xPrevTime.m_ucMinute == 44)
            {
                SendMessagesInMessageBlock(THREE_QUARTER_HOUR_MESSAGES);
            }
        }

        if (m_iTriggerType & TRIGGER_ON_THE_HOUR)
        {
            if (xCurrentTime->m_ucHour != m_xPrevTime.m_ucHour)
            {
                SendMessagesInMessageBlock(HOUR_MESSAGES);

                if (m_bIncludeHourCount)
                {
                    m_eHourRepeatState = INITIAL_PAUSE;
                    m_ucNumHourRepeats = xCurrentTime->m_ucHour % 12;
                    if (m_ucNumHourRepeats == 0)
                    {
                        m_ucNumHourRepeats = 12;
                    }
                    m_fHourRepeatTimer = m_fRepeatDelay;
                }
            }
        }

        if (m_iTriggerType & TRIGGER_AT_SPECIFIED_TIME)
        {
            bool bWasNotSpecifiedTime = m_xPrevTime.m_ucHour != m_iSpecifiedTimeHour ||
                                        m_xPrevTime.m_ucMinute != m_iSpecifiedTimeMinute ||
                                        m_xPrevTime.m_ucSecond != m_iSpecifiedTimeSecond;
            bool bIsSpecifiedTime = xCurrentTime->m_ucHour == m_iSpecifiedTimeHour &&
                                    xCurrentTime->m_ucMinute == m_iSpecifiedTimeMinute &&
                                    xCurrentTime->m_ucSecond == m_iSpecifiedTimeSecond;

            if (bWasNotSpecifiedTime && bIsSpecifiedTime)
            {
                SendMessagesInMessageBlock(SPECIFIED_TIME_MESSAGES);
            }
        }

        if (xCurrentTime->m_ucHour != m_xPrevTime.m_ucHour)
        {
            UpdateHourHandOrientation(xCurrentTime->m_ucHour);
        }

        if (xCurrentTime->m_ucMinute != m_xPrevTime.m_ucMinute)
        {
            UpdateMinuteHandOrientation(xCurrentTime->m_ucMinute);
        }

        m_xPrevTime = *xCurrentTime;
    }

    UpdateHourRepeat();
}

// Trigger record, version word, record, six message blocks (52 bytes).
int Asura_ServerEntity_ClockTrigger::GetChunkBufferSize()
{
    return Asura_ServerEntity_Trigger::GetChunkBufferSize() + sizeof(int) + sizeof(ChunkData) +
           sizeof(m_ausTriggerMessageBlocks);
}

// Trigger record, version 1, the record built member by member and stored whole, then the message blocks.
void Asura_ServerEntity_ClockTrigger::FillInChunkBuffer(char *&pcChunkBuffer)
{
    Asura_ServerEntity_Trigger::FillInChunkBuffer(pcChunkBuffer);

    *(int *)pcChunkBuffer = ChunkData::CURRENT_VERSION; pcChunkBuffer += sizeof(int);

    ChunkData xChunkData;

    xChunkData.m_iTriggerType = m_iTriggerType;

    xChunkData.m_bIncludeHourCount = m_bIncludeHourCount;

    xChunkData.m_fRepeatDelay = m_fRepeatDelay;

    xChunkData.m_fTimeBetweenRepeats = m_fTimeBetweenRepeats;

    xChunkData.m_iSpecifiedTimeHour = m_iSpecifiedTimeHour;

    xChunkData.m_iSpecifiedTimeMinute = m_iSpecifiedTimeMinute;

    xChunkData.m_iSpecifiedTimeSecond = m_iSpecifiedTimeSecond;

    xChunkData.m_uHourHandObjectGuid = m_uHourHandObjectGuid;

    xChunkData.m_uMinuteHandObjectGuid = m_uMinuteHandObjectGuid;

    *(ChunkData *)pcChunkBuffer = xChunkData; pcChunkBuffer += sizeof(ChunkData);

    for (int i = 0; i < NUM_TRIGGER_TYPES; i++)
    {
        *(unsigned short *)pcChunkBuffer = m_ausTriggerMessageBlocks[i]; pcChunkBuffer += sizeof(unsigned short);
    }
}

// Hour chimes. First chime waits m_fRepeatDelay after the hour's messages; each chime sends the hour-count block and,
// while chimes remain, waits m_fRepeatDelay again. m_fTimeBetweenRepeats is only stored and saved.
void Asura_ServerEntity_ClockTrigger::UpdateHourRepeat()
{
    switch (m_eHourRepeatState)
    {
    case INITIAL_PAUSE:
        m_fHourRepeatTimer -= Asura_Timers::GetGameTimeSlice();
        if (m_fHourRepeatTimer <= 0.0f)
        {
            SendMessagesInMessageBlock(HOUR_COUNT_MESSAGES);

            if (--m_ucNumHourRepeats)
            {
                m_eHourRepeatState = MID_DONG_PAUSE;
                m_fHourRepeatTimer += m_fRepeatDelay;
            }
            else
            {
                m_eHourRepeatState = UNSET;
            }
        }
        break;

    case MID_DONG_PAUSE:
        m_fHourRepeatTimer -= Asura_Timers::GetGameTimeSlice();
        if (m_fHourRepeatTimer <= 0.0f)
        {
            SendMessagesInMessageBlock(HOUR_COUNT_MESSAGES);

            if (--m_ucNumHourRepeats)
            {
                m_fHourRepeatTimer += m_fRepeatDelay;
            }
            else
            {
                m_eHourRepeatState = UNSET;
            }
        }
        break;
    }
}
