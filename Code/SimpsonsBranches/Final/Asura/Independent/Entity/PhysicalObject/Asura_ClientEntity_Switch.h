#ifndef ASURA_CLIENTENTITY_SWITCH_H
#define ASURA_CLIENTENTITY_SWITCH_H

// Client switch: a physics object the player presses. One sound for a press, one for a press while inactive.
#include "Asura_ClientEntity_PhysicsObject.h"
#include "Asura_Sound_System.h"

class Asura_Message;
class Asura_Message_Switch_Create;

// The switch's two sounds.
enum ASURA_SWITCH_SOUND_TYPES {
    ASST_PRESSED = 0,
    ASST_PRESSED_BUT_INACTIVE = 1,
    NUM_ASURA_SWITCH_SOUND_TYPES = 2
};

// Client half of a switch. Plays the pressed sounds and remembers when it was last triggered.
class Asura_ClientEntity_Switch : public virtual Asura_ClientEntity_PhysicsObject {
public:
    virtual bool HandleMessage(const Asura_Message *pxMsg);
    static void Create(const Asura_Message *pxMsg);

protected:
    Asura_ClientEntity_Switch();
    virtual ~Asura_ClientEntity_Switch() {}
    void PlaySwitchSound(ASURA_SWITCH_SOUND_TYPES eSoundType);
    virtual void ProcessCreateMessage(const Asura_Message_Switch_Create *pxMsg, float fTimeSinceTriggered);

    Asura_Sound_ID m_eSoundIDs[NUM_ASURA_SWITCH_SOUND_TYPES];
    float m_fTimeSinceLastTriggered;
};

#endif
