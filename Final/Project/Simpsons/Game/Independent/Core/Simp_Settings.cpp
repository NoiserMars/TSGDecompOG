// Game settings. Current and pending level names, game type, network role, local player count, player profiles
// and the level transition data.
#include "Asura_MemoryManagement_System.h"
#include "Simp_Settings.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
#if defined(__MWERKS__)
#endif
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
#if defined(__MWERKS__)
#endif

char Simp_Settings::s_acLevelName[64];
char Simp_Settings::s_szPendingLevelName[64];
SIMP_GAMETYPES Simp_Settings::s_eGameType;
bool Simp_Settings::s_bIsServer = true;
bool Simp_Settings::s_bExternalNetwork;
bool Simp_Settings::s_bOnline;
unsigned int Simp_Settings::s_uNumberOfLocalPlayers = 1;
Simp_PlayerProfile Simp_Settings::s_axPlayerProfile[SIMP_SETTINGS_MAX_PLAYER_PROFILES];
Simp_TransitionData Simp_Settings::s_xTransitionData;

void Simp_Settings::SetLevelName(const char *szLevelName)
{
    Asura_PrintfToBfr(s_acLevelName, "%s", sizeof(s_acLevelName), true, szLevelName);
}

void Simp_Settings::SetPendingLevelName(const char *szLevelName)
{
    Asura_PrintfToBfr(s_szPendingLevelName, "%s", sizeof(s_szPendingLevelName), true, szLevelName);
}

void Simp_Settings::Initialise()
{
    for (unsigned int uPlayer = 0; uPlayer < SIMP_SETTINGS_MAX_PLAYER_PROFILES; ++uPlayer) {
        s_axPlayerProfile[uPlayer].SetToDefault(uPlayer, false);
    }
}

void Simp_Settings::SetNumberOfLocalPlayers(unsigned int uNumberOfLocalPlayers)
{
    s_uNumberOfLocalPlayers = uNumberOfLocalPlayers;
}

Simp_PlayerProfile *Simp_Settings::GetPlayerProfile(unsigned int uPlayer)
{
    return &s_axPlayerProfile[uPlayer];
}
