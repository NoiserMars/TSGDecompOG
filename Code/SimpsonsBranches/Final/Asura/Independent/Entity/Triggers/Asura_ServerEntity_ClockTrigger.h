#ifndef ASURA_SERVERENTITY_CLOCKTRIGGER_H
#define ASURA_SERVERENTITY_CLOCKTRIGGER_H
#include "Asura_ServerEntity_Trigger.h"
#include "Asura_Time_System.h"   // Asura_Time

// Clock trigger, follows game time. Sends its message blocks on the quarter / half / three-quarter / full hour or
// at a set time, optionally repeating the hour count with a pause between repeats. Turns the hour and minute hand
// objects.
class Asura_ServerEntity_ClockTrigger : public Asura_ServerEntity_Trigger {
public:
    // Trigger times, bits of m_iTriggerType.
    enum TriggerType {
        TRIGGER_TYPE_UNSET = 0,
        TRIGGER_ON_THE_QUARTER_HOUR = 1,
        TRIGGER_ON_THE_HALF_HOUR = 2,
        TRIGGER_ON_THE_THREE_QUARTER_HOUR = 4,
        TRIGGER_ON_THE_HOUR = 8,
        TRIGGER_AT_SPECIFIED_TIME = 16
    };
    // Message block per trigger kind.
    enum MessageTypeIndexHelper {
        QUARTER_HOUR_MESSAGES = 0,
        HALF_HOUR_MESSAGES = 1,
        THREE_QUARTER_HOUR_MESSAGES = 2,
        HOUR_MESSAGES = 3,
        HOUR_COUNT_MESSAGES = 4,
        SPECIFIED_TIME_MESSAGES = 5,
        NUM_TRIGGER_TYPES = 6
    };
    // Hour count state: pause before it starts, or between strikes.
    enum HourRepeatState {
        UNSET = 0,
        INITIAL_PAUSE = 1,
        MID_DONG_PAUSE = 2
    };
    // Saved settings, current + older version.
    struct ChunkData {
        enum { CURRENT_VERSION = 1 };
        int m_iTriggerType;                          // 0x0
        bool m_bIncludeHourCount;                    // 0x4
        float m_fRepeatDelay;                        // 0x8
        float m_fTimeBetweenRepeats;                 // 0xC
        int m_iSpecifiedTimeHour;                    // 0x10
        int m_iSpecifiedTimeMinute;                  // 0x14
        int m_iSpecifiedTimeSecond;                  // 0x18
        unsigned int m_uHourHandObjectGuid;          // 0x1C
        unsigned int m_uMinuteHandObjectGuid;        // 0x20
    };
    struct ChunkData_V0 {
        int m_iTriggerType;                          // 0x0
        bool m_bIncludeHourCount;                    // 0x4
        float m_fRepeatDelay;                        // 0x8
        float m_fTimeBetweenRepeats;                 // 0xC
        int m_iSpecifiedTimeHour;                    // 0x10
        int m_iSpecifiedTimeMinute;                  // 0x14
        int m_iSpecifiedTimeSecond;                  // 0x18
    };

    Asura_ServerEntity_ClockTrigger(unsigned int uGuid, const char *&pcChunkBuffer);
    virtual ~Asura_ServerEntity_ClockTrigger() {}
    virtual void Update();
protected:
    virtual bool IsTriggered() { return false; }
    virtual void OnTrigger() {}
    virtual void OnUnTrigger() {}
    virtual int GetChunkBufferSize();
    virtual void FillInChunkBuffer(char *&pcChunkBuffer);
    void UpdateHourRepeat();
    // Helpers the game always inlines; defined in the .cpp.
    void SendMessagesInMessageBlock(const int iMessageType);
    void UpdateHourHandOrientation(const unsigned char ucHour);
    void UpdateMinuteHandOrientation(const unsigned char ucMinute);

    static float s_fUpdatePeriod;                    // how often the clock is checked (1 second)

    float m_fUpdateTimer;                            // 0x20
    Asura_Time m_xPrevTime;                          // 0x24
    HourRepeatState m_eHourRepeatState;              // 0x2C
    unsigned char m_ucNumHourRepeats;                // 0x30
    float m_fHourRepeatTimer;                        // 0x34
    int m_iTriggerType;                              // 0x38
    bool m_bIncludeHourCount;                        // 0x3C
    float m_fRepeatDelay;                            // 0x40
    float m_fTimeBetweenRepeats;                     // 0x44
    int m_iSpecifiedTimeHour;                        // 0x48
    int m_iSpecifiedTimeMinute;                      // 0x4C
    int m_iSpecifiedTimeSecond;                      // 0x50
    unsigned int m_uHourHandObjectGuid;              // 0x54
    unsigned int m_uMinuteHandObjectGuid;            // 0x58
    unsigned short m_ausTriggerMessageBlocks[NUM_TRIGGER_TYPES];   // 0x5C
};
typedef char AsuraServerClockTriggerSize[sizeof(Asura_ServerEntity_ClockTrigger) == 104 ? 1 : -1];
typedef char AsuraServerClockTriggerChunkSize[sizeof(Asura_ServerEntity_ClockTrigger::ChunkData) == 36 ? 1 : -1];
typedef char AsuraServerClockTriggerChunkV0Size[sizeof(Asura_ServerEntity_ClockTrigger::ChunkData_V0) == 28 ? 1 : -1];

#endif
