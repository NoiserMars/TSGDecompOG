#ifndef SIMP_PHYSICALOBJECT_MESSAGE_H
#define SIMP_PHYSICALOBJECT_MESSAGE_H
#include "Asura_Vector_3.h"

// Impulse message payload: impulse (or force) for a physical object, optionally killing its momentum first.
// Damage request payload (turned into a damage message by the physical object): damage, type, kills flag.
struct Simp_Msg_ApplyDamage {
    float m_fDamage;                                        // 0x00
    int m_iType;                                            // 0x04 a SIMP_DAMAGETYPE
    union {
        unsigned int m_uFlags;                              // 0x08
        struct {
            unsigned int m_bKill : 1;
        };
    };
};

struct Simp_Msg_Impulse {
    Asura_Vector_3 m_xVector;                               // 0x00
    union {
        unsigned int m_uImpulseFlags;                       // 0x0C
        struct {
            unsigned int m_bKillMomentum : 1;
            unsigned int m_bIsForce : 1;
            unsigned int m_bLimitedImpulse : 1;
            unsigned int m_uUnusedImpulseFlags : 29;
        };
    };
};
typedef char SimpMsgImpulseSize[sizeof(Simp_Msg_Impulse) == 16 ? 1 : -1];

// Play-sound-event message payload. The event plus an optional position.
class Simp_MsgData_PlaySoundEvent {
public:
    unsigned int m_uSoundEventHash;                         // 0x00
    Asura_Vector_3 m_xPosition;                             // 0x04
    unsigned int m_bUsePosition:1;                          // 0x10
};

// Play-PFX message payload. The effect, the marker to attach it to, and an optional position and direction.
class Simp_MsgData_PlayPFX {
public:
    unsigned int m_uPFXEffectHash;                          // 0x00
    unsigned int m_uMarkerHash;                             // 0x04
    Asura_Vector_3 m_xPosition;                             // 0x08
    Asura_Vector_3 m_xDirection;                            // 0x14
    unsigned int m_bAttach:1, m_bUsePosition:1, m_bUseDirection:1;   // 0x20
};

// Play-PFX payload plus the ID the new attachment takes.
class Simp_MsgData_PlayPFXWithID : public Simp_MsgData_PlayPFX {
public:
    int m_iID;                                              // 0x24
};

typedef char SimpMsgDataPlaySoundEventSize[sizeof(Simp_MsgData_PlaySoundEvent) == 20 ? 1 : -1];
typedef char SimpMsgDataPlayPFXSize[sizeof(Simp_MsgData_PlayPFX) == 36 ? 1 : -1];
typedef char SimpMsgDataPlayPFXWithIDSize[sizeof(Simp_MsgData_PlayPFXWithID) == 40 ? 1 : -1];

#endif
