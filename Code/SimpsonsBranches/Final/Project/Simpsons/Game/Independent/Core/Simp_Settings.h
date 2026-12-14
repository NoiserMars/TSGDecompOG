#ifndef SIMP_SETTINGS_H
#define SIMP_SETTINGS_H

// Game settings: current and pending level, game type, network settings, the local players' profiles, and the
// data carried across a level transition.
#include "Simp_PlayerProfile.h"
#include "Simp_TransitionData.h"

// What kind of game is being played: normal story game, challenges, Wii moments, free-for-all.
enum SIMP_GAMETYPES {
    SIMP_GAMETYPE_NORMAL = 0,
    SIMP_GAMETYPE_CHALLENGE_TIME = 1,
    SIMP_GAMETYPE_CHALLENGE_COLLECTABLE = 2,
    SIMP_GAMETYPE_CHALLENGE_NODEATH = 3,
    SIMP_GAMETYPE_CHALLENGE_SPECIAL = 4,
    SIMP_GAMETYPE_WIIMOMENT_SUPERFOOD = 5,
    SIMP_GAMETYPE_WIIMOMENT_CATAPULT = 6,
    SIMP_GAMETYPE_WIIMOMENT_BARTWINGS = 7,
    SIMP_GAMETYPE_WIIMOMENT_HOMERBOWLING = 8,
    SIMP_GAMETYPE_FREEFORALL = 9,
    SIMP_NUM_GAMETYPES = 10
};

typedef char SettingsTransitionDataSize[sizeof(Simp_TransitionData) == 220 ? 1 : -1];

// Number of local player profiles.
#define SIMP_SETTINGS_MAX_PLAYER_PROFILES 2

//-----------------------------------------------------------------------------
// Purpose: Game-wide settings. All static.
//-----------------------------------------------------------------------------
class Simp_Settings {
public:
    static void SetLevelName(const char *szLevelName);
    static void SetPendingLevelName(const char *szLevelName);
    static void Initialise();
    static void SetNumberOfLocalPlayers(unsigned int uNumberOfLocalPlayers);
    static Simp_PlayerProfile *GetPlayerProfile(unsigned int uPlayer);
    // True for the four Wii moment game types.
    static bool IsWiiMoment()
    {
        return (unsigned int)s_eGameType - SIMP_GAMETYPE_WIIMOMENT_SUPERFOOD <=
            SIMP_GAMETYPE_WIIMOMENT_HOMERBOWLING - SIMP_GAMETYPE_WIIMOMENT_SUPERFOOD;
    }

    static char s_acLevelName[64];
    static char s_szPendingLevelName[64];
    static SIMP_GAMETYPES s_eGameType;
    static bool s_bIsServer;
    static bool s_bExternalNetwork;
    static bool s_bOnline;
    static unsigned int s_uNumberOfLocalPlayers;
    static Simp_PlayerProfile s_axPlayerProfile[SIMP_SETTINGS_MAX_PLAYER_PROFILES];
    static Simp_TransitionData s_xTransitionData;
};

#include "Asura_String.h"

#endif
