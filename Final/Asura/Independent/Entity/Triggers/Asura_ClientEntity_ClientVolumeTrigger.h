#ifndef ASURA_CLIENTENTITY_CLIENTVOLUMETRIGGER_H
#define ASURA_CLIENTENTITY_CLIENTVOLUMETRIGGER_H

// The client-only volume trigger.
#include "Asura_ClientEntity_AdvancedVolumeTrigger.h"

// Advanced volume trigger that runs entirely on the client and sends its messages there.
class Asura_ClientEntity_ClientVolumeTrigger : public Asura_ClientEntity_AdvancedVolumeTrigger {
public:
    Asura_ClientEntity_ClientVolumeTrigger(unsigned int uGuid, const char *&pcChunkBuffer);
protected:
    virtual bool SendMessagesOnClient() { return true; }
    virtual bool IsVolumeOccupied();
    virtual void Update();
};

#endif
