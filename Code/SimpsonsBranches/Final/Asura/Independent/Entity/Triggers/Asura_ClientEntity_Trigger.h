#ifndef ASURA_CLIENTENTITY_TRIGGER_H
#define ASURA_CLIENTENTITY_TRIGGER_H

// Base of the client triggers.
#include "Asura_ClientEntity_Activatable.h"

// Activatable client entity; each update tests whether it is triggered / untriggered and sends the messages in its
// message block. Derived triggers supply the tests.
class Asura_ClientEntity_Trigger : public Asura_ClientEntity_Activatable {
public:
    Asura_ClientEntity_Trigger(unsigned int uGuid);
    Asura_ClientEntity_Trigger(unsigned int uGuid, const char *&pcChunkBuffer);
    virtual ~Asura_ClientEntity_Trigger();
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
protected:
    virtual void OnActivation();
    virtual void OnDeactivation();
    virtual void OnTrigger();
    virtual void OnUnTrigger();
    virtual void OnDestruction();
public:
    virtual void Update();
protected:
    virtual bool IsTriggered() = 0;
    virtual bool IsUnTriggered() { return false; }
    virtual void Reset() {}
    virtual bool SendMessagesOnClient() { return false; }

public:
    // NOTE: the message block sits in the base's tail padding.
    unsigned short MessageBlock[5];                                                  // 0x0A
};

typedef char AsuraTriggerMessageBlockOffset[(unsigned int)&((Asura_ClientEntity_Trigger *)0)->MessageBlock == 10 ? 1 : -1];

#endif
