#ifndef ASURA_SERVERENTITY_SOUNDCONTROLLER_H
#define ASURA_SERVERENTITY_SOUNDCONTROLLER_H

#include "Asura_ServerEntity_Activatable.h"
#include "Asura_HashedList.h"

// Drives a sound entity (its phonon) from triggers and messages: activate, deactivate, trigger. Kept in a list
// keyed by guid.
class Asura_ServerEntity_SoundController : public Asura_ServerEntity_Activatable {
public:
    Asura_ServerEntity_SoundController(unsigned int uGuid, const char *&pcChunkBuffer);
    virtual ~Asura_ServerEntity_SoundController();
    virtual int GetChunkBufferSize();
    virtual void FillInChunkBuffer(char *&pcChunkBuffer);
    virtual bool HandleMessage(const Asura_Message *pxMessage);
protected:
    virtual void OnActivation();
    virtual void OnDeactivation();
    virtual void OnTrigger();

    unsigned int m_uPhononGuid;                 // 0x18 controlled sound entity
private:
    static Asura_Hashed_List<Asura_ServerEntity_SoundController> s_xList;
};
typedef char AsuraServerEntitySoundControllerSize[sizeof(Asura_ServerEntity_SoundController) == 28 ? 1 : -1];

#endif
