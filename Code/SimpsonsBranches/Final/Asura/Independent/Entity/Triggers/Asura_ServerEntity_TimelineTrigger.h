#ifndef ASURA_SERVERENTITY_TIMELINETRIGGER_H
#define ASURA_SERVERENTITY_TIMELINETRIGGER_H

#include "Asura_ServerEntity_Activatable.h"
// Timeline entry: message block sent at a given time on the timeline.
class Asura_TimelineTrigger_MessageBlock {
public:
    unsigned int m_uHashID;                     // 0x00
    float m_fTime;                              // 0x04
    unsigned short m_usMessageBlock;            // 0x08
    union {                                     // 0x0A
        unsigned short m_usFlags;
        struct {
            unsigned short m_bActive : 1;
            unsigned short m_usSpareBits : 15;
        };
    };
};
typedef char AsuraTimelineTriggerMessageBlockSize[sizeof(Asura_TimelineTrigger_MessageBlock) == 12 ? 1 : -1];

// Timeline trigger. Runs a timer, sends each block as the timer passes its time; can loop.
class Asura_ServerEntity_TimelineTrigger : public Asura_ServerEntity_Activatable {
public:
    // The timeline flags.
    enum {
        ASURA_TIMELINETRIGGER_FLAG_LOOPED = 0x01
    };
    virtual ~Asura_ServerEntity_TimelineTrigger();
    Asura_ServerEntity_TimelineTrigger(unsigned int uGuid, const char *&pcChunkBuffer);
protected:
    virtual int GetChunkBufferSize();
    virtual void FillInChunkBuffer(char *&pcChunkBuffer);
public:
    virtual void Update();
protected:
    void SetTimer(float fTimer);
    // Cached latest time of any message block.
    // NOTE: defined before the ctor so the file's float constants come out in the original order.
    float GetMaxTriggerTime();
public:
    virtual bool HandleMessage(const Asura_Message *pxMessage);

    unsigned int m_uNumberOfMessageBlocks;                  // 0x18
    Asura_TimelineTrigger_MessageBlock *m_pxMessageBlocks;  // 0x1C
protected:
    float m_fTimer;                                         // 0x20
    unsigned int m_uTimelineTriggerFlags;                   // 0x24 bit 0: looping
    float m_fMaxTriggerTime;                                // 0x28
};
typedef char AsuraServerEntityTimelineTriggerSize[sizeof(Asura_ServerEntity_TimelineTrigger) == 44 ? 1 : -1];

#endif
