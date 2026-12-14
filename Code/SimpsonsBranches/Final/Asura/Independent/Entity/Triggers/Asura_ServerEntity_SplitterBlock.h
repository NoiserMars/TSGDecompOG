#ifndef ASURA_SERVERENTITY_SPLITTERBLOCK_H
#define ASURA_SERVERENTITY_SPLITTERBLOCK_H

#include "Asura_ServerEntity_Activatable.h"
// Splitter block output: message block, active flag, weight for weighted random picks.
class Asura_SplitterBlockOutput {
public:
    unsigned short m_usMessageBlock;                                                // 0x00
    union {
        unsigned short m_usFlags;                                                   // 0x02
        struct {
            unsigned short m_bActive:1, m_usSpareBits:15;
        };
    };
    unsigned int m_uWeight;                                                         // 0x04
};
typedef char AsuraSplitterBlockOutputSize[sizeof(Asura_SplitterBlockOutput) == 8 ? 1 : -1];
// Message firing one splitter output.
class Asura_Message_SplitterBlock_ActivateOutput {
public:
    unsigned int m_uOutputIndex;
};
// Splitter block. On trigger fires one or more outputs, picked at random (optionally weighted) or in sequence,
// optionally after a random delay between a min and a max.
class Asura_ServerEntity_SplitterBlock : public Asura_ServerEntity_Activatable {
public:
    // The splitter flags.
    enum {
        ASURA_SPLITTERBLOCK_FLAG_WEIGHTED_RANDOM = 0x01,
        ASURA_SPLITTERBLOCK_FLAG_ONE_SHOT_OUTPUTS = 0x02,
        ASURA_SPLITTERBLOCK_FLAG_DELAYED_OUTPUTS = 0x04,
        ASURA_SPLITTERBLOCK_FLAG_SEQUENTIAL = 0x08,
        ASURA_SPLITTERBLOCK_FLAG_NO_DELAY = 0x100
    };
    Asura_ServerEntity_SplitterBlock(unsigned int uGuid, const char *&pcChunkBuffer);
    virtual ~Asura_ServerEntity_SplitterBlock();
    virtual void Update();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    bool HasTimerArray() const { return m_pfOutputTimers != 0; }
    bool NeedsTimerArray() const
    {
        return m_uNumberOfOutputs && (m_uSplitterFlags & ASURA_SPLITTERBLOCK_FLAG_DELAYED_OUTPUTS) && !(m_uSplitterFlags & ASURA_SPLITTERBLOCK_FLAG_NO_DELAY);
    }
protected:
    virtual void OnTrigger();
    virtual void OnDeactivation();
    void TriggerOutput(int iIndex, bool bDelayOutput);
    virtual int GetChunkBufferSize();
    virtual void FillInChunkBuffer(char *&pcChunkBuffer);

    float m_fOutputMinDelayTime;                                                    // 0x18
    float m_fOutputMaxDelayTime;                                                    // 0x1C
    unsigned int m_uSplitterFlags;                                                  // 0x20 0x01 weighted random, 0x02 one-shot outputs, 0x04 delayed outputs, 0x08 sequential, 0x100 no delay
    unsigned int m_uNumberOfOutputs;                                                // 0x24
    Asura_SplitterBlockOutput *m_pxOutputs;                                         // 0x28
    float *m_pfOutputTimers;                                                        // 0x2C per-output delay timers
    unsigned int m_uNextOutputToTrigger;                                            // 0x30
};
typedef char AsuraServerEntitySplitterBlockSize[sizeof(Asura_ServerEntity_SplitterBlock) == 52 ? 1 : -1];

#endif
