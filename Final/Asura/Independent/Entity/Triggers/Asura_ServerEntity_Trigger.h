#ifndef ASURA_SERVERENTITY_TRIGGER_H
#define ASURA_SERVERENTITY_TRIGGER_H

#include "Asura_ServerEntity_Activatable.h"

//-----------------------------------------------------------------------------
// Purpose: Trigger base. Checks its condition each update; sends its message block on trigger / untrigger.
//-----------------------------------------------------------------------------
class Asura_ServerEntity_Trigger : public Asura_ServerEntity_Activatable {
public:
    Asura_ServerEntity_Trigger(unsigned int uGuid);
    Asura_ServerEntity_Trigger(unsigned int guid, const char *&pcChunkBuffer);
    virtual ~Asura_ServerEntity_Trigger() {}
    virtual void Update();
protected:
    virtual int GetChunkBufferSize();
    virtual void FillInChunkBuffer(char *&chunkBuffer);
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual void OnActivation();
    virtual void OnDeactivation();
    virtual void OnTrigger();
    virtual void OnUnTrigger();
    virtual void OnDestruction();
    virtual bool IsTriggered() = 0;
    virtual bool IsUnTriggered() { return false; }
    virtual void Reset() {}

    unsigned short MessageBlock[5];                                                  // 0x16
};

typedef char AsuraServerTriggerSize[sizeof(Asura_ServerEntity_Trigger) == 0x20 ? 1 : -1];

#endif
