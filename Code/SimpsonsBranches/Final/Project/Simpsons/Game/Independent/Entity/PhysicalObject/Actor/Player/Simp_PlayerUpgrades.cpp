// Player upgrades: the ability flags, plus the Marge mob, Bart slingshot, Bart glide and Lisa saxophone stun levels.
#include "Asura_MemoryManagement_System.h"
#include "Simp_PlayerUpgrades.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
#if defined(__MWERKS__)
#endif
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
#if defined(__MWERKS__)
#endif

PlayerUpgradeFlagsUnion Simp_PlayerUpgrades::m_xFlags;
unsigned int Simp_PlayerUpgrades::m_uMargeMobLevel;
unsigned int Simp_PlayerUpgrades::m_uBartSlingshotLevel;
unsigned int Simp_PlayerUpgrades::m_uBartGlideLevel;
unsigned int Simp_PlayerUpgrades::m_uLisaSaxaphoneStunLevel;

// Starts with the Homerball, Marge mob, Maggie, Bartman, saxophone stun and Hand of Buddha abilities allowed, and
// every upgrade at level 1.
void Simp_PlayerUpgrades::Initialise()
{
    m_xFlags.m_uAllFlags = 0;
    m_xFlags.m_bHomerballPermitted = true;
    m_xFlags.m_bMargMobPermitted = true;
    m_xFlags.m_bDeployMaggiePermitted = true;
    m_xFlags.m_bBartmanPermitted = true;
    m_xFlags.m_bSaxaphoneStunPermitted = true;
    m_xFlags.m_bHandOfBuddhaPermitted = true;
    m_uMargeMobLevel = 1;
    m_uBartSlingshotLevel = 1;
    m_uBartGlideLevel = 1;
    m_uLisaSaxaphoneStunLevel = 1;
}
