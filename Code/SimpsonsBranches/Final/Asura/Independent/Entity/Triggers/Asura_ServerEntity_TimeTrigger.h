#ifndef ASURA_SERVERENTITY_TIMETRIGGER_H
#define ASURA_SERVERENTITY_TIMETRIGGER_H

#include "Asura_ServerEntity_Trigger.h"

class Asura_Chunk_Stream;

// Fires after a set time. Optional repeat; optional pause during cutscenes.
class Asura_ServerEntity_TimeTrigger : public Asura_ServerEntity_Trigger {
public:
    // The timer flags.
    enum {
        ASURA_TIMETRIGGER_FLAG_LOOPED = 0x01,
        ASURA_TIMETRIGGER_FLAG_PAUSE_DURING_CUTSCENES = 0x02
    };
    Asura_ServerEntity_TimeTrigger(unsigned int guid, const char *&chunkBuffer);
    virtual ~Asura_ServerEntity_TimeTrigger();
    virtual void Update();
protected:
    virtual bool IsTriggered();
    virtual void Reset();
    virtual int GetChunkBufferSize();
    virtual void FillInChunkBuffer(char *&chunkBuffer);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual bool IsFilledFromChunkBuffer() const { return false; }

public:
    float Time;                                 // 0x20
    float m_fTimeRemaining;                     // 0x24
protected:
    unsigned int m_uTimeTriggerFlags;           // 0x28 bit 0: repeat, bit 1: pause during cutscenes
};
typedef char AsuraServerEntityTimeTriggerSize[sizeof(Asura_ServerEntity_TimeTrigger) == 44 ? 1 : -1];

#endif
