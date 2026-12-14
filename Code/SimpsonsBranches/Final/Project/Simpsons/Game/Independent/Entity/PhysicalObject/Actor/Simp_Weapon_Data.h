#ifndef SIMP_WEAPON_DATA_H
#define SIMP_WEAPON_DATA_H
// Weapon data from the blueprints: damage, fire delays, the distances it's used at, and whether it knocks the
// target down (28 bytes).
class Simp_Weapon_Data {
public:
    float m_fDamageDone, m_fFireDelay, m_fMaxDistance, m_fMinDistance;
    float m_fAttackDistance, m_fStrafeFireDelay;
    union {
        unsigned int m_uWeaponFlags;
        struct { unsigned int m_bWillKnockdown:1; };
    };
};
typedef char SimpWeaponDataSize[sizeof(Simp_Weapon_Data)==28?1:-1];
// Layout checks
#define SIMP_WEAPON_OFFSET(member, offset) \
    typedef char SimpWeapon_##member##_offset[(unsigned)&((Simp_Weapon_Data *)0)->member == offset ? 1 : -1]
SIMP_WEAPON_OFFSET(m_fDamageDone, 0);
SIMP_WEAPON_OFFSET(m_fFireDelay, 4);
SIMP_WEAPON_OFFSET(m_fMaxDistance, 8);
SIMP_WEAPON_OFFSET(m_fMinDistance, 12);
SIMP_WEAPON_OFFSET(m_fAttackDistance, 16);
SIMP_WEAPON_OFFSET(m_fStrafeFireDelay, 20);
SIMP_WEAPON_OFFSET(m_uWeaponFlags, 24);
#undef SIMP_WEAPON_OFFSET
#endif
