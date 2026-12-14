#ifndef ASURA_CLIENTENTITY_LIFT_H
#define ASURA_CLIENTENTITY_LIFT_H

// The client lift: a moving physical object with a sound event.
#include "Asura_ClientEntity_PhysicalObject.h"

class Asura_Message;

// Client half of a lift. Message 142 starts / stops its sound event, Render keeps the sound with the lift, the dtor
// stops it.
class Asura_ClientEntity_Lift : public virtual Asura_ClientEntity_PhysicalObject {
public:
    Asura_ClientEntity_Lift();
    virtual void Update();
    virtual void Render();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
protected:
    virtual ~Asura_ClientEntity_Lift();

public:
    int m_iSoundHandle;                         // 0x08 the sound event, -1 when none
};

#endif
