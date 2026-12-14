#ifndef ASURA_SERVERENTITY_COUNTEDTRIGGER_H
#define ASURA_SERVERENTITY_COUNTEDTRIGGER_H

#include "Asura_ServerEntity_Trigger.h"

// Counted trigger message block. Sent when the counter reaches its trigger count while active; optionally again
// (retriggerable).
class Asura_CountedTrigger_MessageBlock {
public:
    unsigned int m_uHashID;                     // 0x0
    int m_iTriggerCount;                        // 0x4
    unsigned short m_usMessageBlock;            // 0x8
    union {                                     // 0xA
        unsigned short m_usFlags;
        struct {
            unsigned short m_bActive : 1;
            unsigned short m_bRetriggerable : 1;
        };
    };
};
typedef char AsuraCountedTriggerMessageBlockSize[sizeof(Asura_CountedTrigger_MessageBlock) == 12 ? 1 : -1];

// Trigger / untrigger move a counter; blocks whose counts it passes get sent. Messages can set, add to or reset the
// counter, and enable / disable blocks.
class Asura_ServerEntity_CountedTrigger : public Asura_ServerEntity_Trigger {
public:
    Asura_ServerEntity_CountedTrigger(unsigned int uGuid, const char *&pcChunkBuffer);
    virtual ~Asura_ServerEntity_CountedTrigger();
protected:
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual void OnTrigger();
    virtual void OnUnTrigger();
    void TriggerMessages(int iOldCounter, int iNewCounter);
    virtual int GetChunkBufferSize();
    virtual void FillInChunkBuffer(char *&pcChunkBuffer);
    virtual bool IsTriggered() { return false; }

public:
    int m_iCounter;                                         // 0x20
protected:
    unsigned int m_uNumberOfMessageBlocks;                  // 0x24
    Asura_CountedTrigger_MessageBlock *m_pxMessageBlocks;   // 0x28
};
typedef char AsuraServerEntityCountedTriggerSize[sizeof(Asura_ServerEntity_CountedTrigger) == 44 ? 1 : -1];

#endif
