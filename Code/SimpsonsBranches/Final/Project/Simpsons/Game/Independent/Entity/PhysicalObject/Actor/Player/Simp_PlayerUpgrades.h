#ifndef SIMP_PLAYERUPGRADES_H
#define SIMP_PLAYERUPGRADES_H

// Abilities the players have unlocked, and their health level.
union PlayerUpgradeFlagsUnion {
    unsigned int m_uAllFlags;
    struct {
        unsigned int m_bHomerballPermitted : 1;
        unsigned int m_bHeliumHomerPermitted : 1;
        unsigned int m_bGummiHomerPermitted : 1;
        unsigned int m_bMargMobPermitted : 1;
        unsigned int m_bDeployMaggiePermitted : 1;
        unsigned int m_bBartmanPermitted : 1;
        unsigned int m_bGrapplePermitted : 1;
        unsigned int m_bSaxaphoneStunPermitted : 1;
        unsigned int m_bHandOfBuddhaPermitted : 1;
        unsigned int m_bHandOfBuddhaFlickPermitted : 1;
        unsigned int m_bHandOfBuddhaLightningPermitted : 1;
        unsigned int m_uHealthLevel : 2;
        unsigned int m_uUnusedBits : 19;
    };
};
typedef char PlayerUpgradeFlagsUnionSize[sizeof(PlayerUpgradeFlagsUnion) == 4 ? 1 : -1];

// Player upgrades. Which abilities are unlocked, and the levels of Marge's mob, Bart's slingshot and glide, and
// Lisa's saxophone stun. The level setters ignore anything other than 1 or 2.
class Simp_PlayerUpgrades {
public:
    static void Initialise();
    static void SetAllFlags(unsigned int uFlags) { m_xFlags.m_uAllFlags = uFlags; }
    static void SetMargeMobLevel(unsigned int uLevel)
    {
        bool bValid = uLevel >= 1 && uLevel <= 2;
        m_uMargeMobLevel = bValid ? uLevel : m_uMargeMobLevel;
    }
    static void SetBartSlingshotLevel(unsigned int uLevel)
    {
        bool bValid = uLevel >= 1 && uLevel <= 2;
        m_uBartSlingshotLevel = bValid ? uLevel : m_uBartSlingshotLevel;
    }
    static void SetBartGlideLevel(unsigned int uLevel)
    {
        bool bValid = uLevel >= 1 && uLevel <= 2;
        m_uBartGlideLevel = bValid ? uLevel : m_uBartGlideLevel;
    }
    static void SetLisaSaxaphoneStunLevel(unsigned int uLevel)
    {
        bool bValid = uLevel >= 1 && uLevel <= 2;
        m_uLisaSaxaphoneStunLevel = bValid ? uLevel : m_uLisaSaxaphoneStunLevel;
    }
    static bool IsHomerballPermitted() { return m_xFlags.m_bHomerballPermitted; }
    static unsigned int GetMargeMobLevel() { return m_uMargeMobLevel; }

    static PlayerUpgradeFlagsUnion m_xFlags;
    static unsigned int m_uMargeMobLevel;
    static unsigned int m_uBartSlingshotLevel;
    static unsigned int m_uBartGlideLevel;
    static unsigned int m_uLisaSaxaphoneStunLevel;
};

#endif
