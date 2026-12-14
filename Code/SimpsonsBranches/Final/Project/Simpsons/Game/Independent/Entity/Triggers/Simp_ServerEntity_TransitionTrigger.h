#ifndef SIMP_SERVERENTITY_TRANSITIONTRIGGER_H
#define SIMP_SERVERENTITY_TRANSITIONTRIGGER_H

// Transition trigger. Moves the game on to another level.
#include "Asura_ServerEntity_Trigger.h"
#include "Asura_Chunk_Stream.h"
#include "Simp_Entity_Classification.h"

// Holds the name of the level to go to. Starts out empty.
class Simp_ServerEntity_TransitionTrigger : public Asura_ServerEntity_Trigger {
public:
    Simp_ServerEntity_TransitionTrigger(unsigned int uGUID);
    virtual ~Simp_ServerEntity_TransitionTrigger() {}
    virtual bool HandleMessage(const Asura_Message *pxMsg);
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual bool IsTriggered() { return false; }
    virtual bool IsFilledFromChunkBuffer() const { return false; }

    static void CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr);

    Asura_String m_xLevelName;                                                       // 0x20 the level to go to
};

typedef char SimpServerTransitionTriggerSize[sizeof(Simp_ServerEntity_TransitionTrigger) == 0x2c ? 1 : -1];

#endif
