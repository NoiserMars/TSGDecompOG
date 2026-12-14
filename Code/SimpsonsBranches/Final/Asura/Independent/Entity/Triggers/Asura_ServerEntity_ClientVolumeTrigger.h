#ifndef ASURA_SERVERENTITY_CLIENTVOLUMETRIGGER_H
#define ASURA_SERVERENTITY_CLIENTVOLUMETRIGGER_H

#include "Asura_ServerEntity_AdvancedVolumeTrigger.h"

// Advanced volume trigger w/o data of its own. Update and trigger hooks do nothing.
class Asura_ServerEntity_ClientVolumeTrigger : public Asura_ServerEntity_AdvancedVolumeTrigger {
public:
    Asura_ServerEntity_ClientVolumeTrigger(unsigned int uGuid, const char *&pcChunkBuffer);
protected:
    virtual void Update() {}
    virtual void OnActivation();
    virtual void OnDeactivation();
    virtual void OnTrigger() {}
    virtual void OnUnTrigger() {}
    virtual void OnDestruction() {}
    virtual int GetChunkBufferSize();
    virtual void FillInChunkBuffer(char *&pcChunkBuffer);
};

typedef char AsuraServerClientVolumeTriggerSize[sizeof(Asura_ServerEntity_ClientVolumeTrigger) == 52 ? 1 : -1];

#endif
