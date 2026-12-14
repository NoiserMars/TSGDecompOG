#ifndef SIMP_MSG_DAMAGE_H
#define SIMP_MSG_DAMAGE_H
#include "Asura_Vector_3.h"
#include "Simp_Message_Actor_BeginMeleeAttack.h"   // SIMP_DAMAGETYPE

// Damage message payload, sent by the damage system. Hit direction, flags, damage, type, source entity, hit
// location and attachment, and position.
class Simp_Msg_Damage {
public:
    Asura_Vector_3 m_xDirection;        // 0x00
    unsigned int m_uFlags;              // 0x0C
    float m_fDamage;                    // 0x10
    SIMP_DAMAGETYPE m_eType;            // 0x14
    unsigned int m_uSourceEntity;       // 0x18 the entity that dealt the damage
    int m_iHitLocation;                 // 0x1C
    unsigned int m_uHitAttachment;      // 0x20
    Asura_Vector_3 m_xPosition;         // 0x24
};
// Layout checks
typedef char SimpMsgDamageSize[sizeof(Simp_Msg_Damage) == 48 ? 1 : -1];
typedef char SimpMsgDamageTypeOffset[(unsigned)&((Simp_Msg_Damage *)0)->m_eType == 20 ? 1 : -1];

#endif
