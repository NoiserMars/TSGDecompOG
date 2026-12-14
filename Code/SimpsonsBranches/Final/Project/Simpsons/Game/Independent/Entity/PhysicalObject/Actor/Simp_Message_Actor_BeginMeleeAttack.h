#ifndef SIMP_MESSAGE_ACTOR_BEGINMELEEATTACK_H
#define SIMP_MESSAGE_ACTOR_BEGINMELEEATTACK_H

// Damage kinds.
enum SIMP_DAMAGETYPE {
    SIMP_DT_NORMAL, SIMP_DT_HOMERBALL, SIMP_DT_MOB, SIMP_DT_SAXSTUN, SIMP_DT_CRUSH, SIMP_DT_EXPLOSIVE, SIMP_DT_HOB_FLICK,
    SIMP_DT_HOB_LIGHTNING, SIMP_DT_HOB_OBJECT_EXPLOSION, SIMP_DT_PROJECTILE, SIMP_DT_BOSS_FIRE, SIMP_DT_GUMMI,
    SIMP_NUM_DAMAGETYPES
};
// Begin-melee-attack payload: damage, range, height, width, damage flags/type, power cost, ends-at-once flag.
// Damage == fMELEE_DAMAGE_USE_WEAPON_DATA -> use the weapon's own damage.
class Simp_Message_Actor_BeginMeleeAttack {
public:
    static const float fMELEE_DAMAGE_USE_WEAPON_DATA;
    float m_fDamage;                 // 0x00
    float m_fRange;                  // 0x04
    float m_fMinRange;             // 0x08
    float m_fHeight;                 // 0x0C
    float m_fHalfAngleWidth;         // 0x10
    unsigned int m_uDamageFlags;     // 0x14
    SIMP_DAMAGETYPE m_eDamageType;   // 0x18
    float m_fPowerCost;              // 0x1C
    bool m_bEndImmediately;          // 0x20
    unsigned int m_eRumbleEffect;      // 0x24
};
typedef char SimpBeginMeleeAttackSize[sizeof(Simp_Message_Actor_BeginMeleeAttack) == 40 ? 1 : -1];

#endif
