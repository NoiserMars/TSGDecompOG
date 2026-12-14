#ifndef ASURA_CLIENTENTITY_SOUNDCONTROLLER_H
#define ASURA_CLIENTENTITY_SOUNDCONTROLLER_H

// Client sound controller. Level entity that activates, deactivates and moves a phonon (positioned sound source).
#include "Asura_Entity_Renderable.h"
#include "Asura_HashedList.h"
#include "Asura_StreamValueViews.h"   // Asura_Vector_3

// Client entity controlling one phonon by GUID. Activation, deactivation and trigger messages are passed on to it;
// SetPosition moves it.
class Asura_ClientEntity_SoundController : public Asura_Entity_Client {
public:
    Asura_ClientEntity_SoundController(const char *pcChunkBuffer);
    virtual ~Asura_ClientEntity_SoundController();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    void Activate(bool bActivate);
protected:
    inline void ProcessActivationMessage();
    inline void ProcessDeactivationMessage();
    inline void ProcessTriggerMessage();
public:
    void SetPosition(const Asura_Vector_3 &xPos);
    static Asura_ClientEntity_SoundController *FindEntity(unsigned int uGUID) { return s_xList.FindObject(uGUID, false); }

protected:
    unsigned int m_uPhononGuid;                 // 0x08
private:
    static Asura_Hashed_List<Asura_ClientEntity_SoundController> s_xList;
};
typedef char AsuraClientEntitySoundControllerSize[sizeof(Asura_ClientEntity_SoundController) == 28 ? 1 : -1];

#endif
