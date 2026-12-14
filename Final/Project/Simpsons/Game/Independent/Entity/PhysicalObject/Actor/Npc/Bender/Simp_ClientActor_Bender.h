#ifndef SIMP_CLIENTACTOR_BENDER_H
#define SIMP_CLIENTACTOR_BENDER_H

#include "Simp_ClientActor_NPC.h"

// Client half of the Bender enemy. One looping sound at his pos while one particular anim plays; stopped otherwise
// and on destroy.
class Simp_ClientActor_Bender : public Simp_ClientActor_NPC {
public:
    Simp_ClientActor_Bender();
    virtual ~Simp_ClientActor_Bender();
    virtual void Update();

    int m_iSoundHandle;     // 0x11C looping sound event, -1 when none is playing
};

// Layout check
typedef char Simp_ClientActor_Bender_SoundHandleOffset[
    (unsigned)&((Simp_ClientActor_Bender *)0)->m_iSoundHandle == 284 ? 1 : -1];

#endif
