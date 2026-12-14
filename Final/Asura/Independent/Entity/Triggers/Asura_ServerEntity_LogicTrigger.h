#ifndef ASURA_SERVERENTITY_LOGICTRIGGER_H
#define ASURA_SERVERENTITY_LOGICTRIGGER_H

#include "Asura_ServerEntity_Activatable.h"
#include "Asura_HashedList.h"
#include "Asura_Entity_Classification.h"

// Logic trigger input: hash + on flag.
class Asura_LogicTriggerInput {
public:
    unsigned int m_uHashID;                     // 0x0
    union {                                     // 0x4
        unsigned int m_uFlags;
        struct {
            unsigned int m_bActive : 1;
            unsigned int m_uSpareBits : 31;
        };
    };
};
typedef char AsuraLogicTriggerInputSize[sizeof(Asura_LogicTriggerInput) == 8 ? 1 : -1];

// Logic trigger. Messages switch inputs on/off; inputs combine (type 0 and, 1 or, 2 exclusive or) into an on/off
// result that sends the matching message block. Logic flag bit 0 = send only on a change. Kept in one hashed list.
// How the inputs combine.
enum Asura_LogicTriggerType {
    ASURA_LOGICTRIGGER_AND = 0,
    ASURA_LOGICTRIGGER_OR = 1,
    ASURA_LOGICTRIGGER_XOR = 2
};
class Asura_ServerEntity_LogicTrigger : public Asura_ServerEntity_Activatable {
public:
    // The logic flags.
    enum {
        ASURA_LOGICTRIGGER_FLAG_SEND_ON_CHANGE = 0x01
    };
    inline Asura_ServerEntity_LogicTrigger(unsigned int uGuid);
    virtual ~Asura_ServerEntity_LogicTrigger();
protected:
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
public:
    static void CreateFromChunkBuffer(unsigned int uGuid, const char *&pcChunkBuffer);
protected:
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
public:
    virtual bool HandleMessage(const Asura_Message *pxMessage);
protected:
    bool EvaluateState();
    virtual bool IsFilledFromChunkBuffer() const { return false; }

    unsigned int m_uNumberOfInputs;             // 0x18
    Asura_LogicTriggerInput *m_pxInputs;        // 0x1C
    unsigned int m_uType;                       // 0x20
    unsigned short m_usMessageBlockOn;          // 0x24
    unsigned short m_usMessageBlockOff;         // 0x26
    unsigned int m_uLogicFlags;                 // 0x28
private:
    static Asura_Hashed_List<Asura_ServerEntity_LogicTrigger> s_xList;
};
typedef char AsuraServerEntityLogicTriggerSize[sizeof(Asura_ServerEntity_LogicTrigger) == 44 ? 1 : -1];

// Starts with no inputs, no message blocks (0xffff) and logic flag bit 0 set.
inline Asura_ServerEntity_LogicTrigger::Asura_ServerEntity_LogicTrigger(unsigned int uGuid)
    : Asura_ServerEntity_Activatable(uGuid)
{
    s_xList.AddToList(this);
    Classification = AsuraEntityClass_LogicTrigger;
    m_usMessageBlockOn = 0xffff;
    m_usMessageBlockOff = 0xffff;
    m_uLogicFlags = ASURA_LOGICTRIGGER_FLAG_SEND_ON_CHANGE;
    m_uNumberOfInputs = 0;
    m_pxInputs = 0;
    m_uType = ASURA_LOGICTRIGGER_AND;
}

#endif
