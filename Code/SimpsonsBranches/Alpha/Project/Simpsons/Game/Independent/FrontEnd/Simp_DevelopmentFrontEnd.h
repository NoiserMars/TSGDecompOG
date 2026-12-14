#ifndef SIMP_DEVELOPMENTFRONTEND_H
#define SIMP_DEVELOPMENTFRONTEND_H

// Development front end. Text menu for picking the level, game type and FMV.
#include "Simp_Settings.h"   // SIMP_GAMETYPES
class Asura_Bounding_Rectangle;
class Asura_String;

// Front end menu modes, options and game modes.
enum SIMP_DFE_MENUMODE {
    SIMP_DFE_MENUMODE_GAMESETUP = 0,
    SIMP_DFE_MENUMODE_STARTING_NETWORK = 1,
    SIMP_DFE_MENUMODE_BUILD_FMV_LIST = 2,
    SIMP_DFE_MENUMODE_ASKABOUTPROPERFLOW = 3,
    SIMP_DFE_NUM_MENUMODES = 4
};
enum SIMP_DFE_OPTIONS {
    SIMP_DFE_OPTION_GAME_MODE = 0,
    SIMP_DFE_OPTION_GAME_TYPE = 1,
    SIMP_DFE_OPTION_LEVEL_SELECTION = 2,
    SIMP_DFE_OPTION_NUM_PLAYERS = 3,
    SIMP_DFE_OPTION_SERVER_TO_JOIN = 4,
    SIMP_DFE_OPTION_FMV_TO_PLAY = 5,
    SIMP_DFE_OPTION_FMV_AUDIO_TRACK = 6,
    SIMP_DFE_OPTION_ACCEPT = 7,
    SIMP_DFE_OPTION_QUIT = 8,
    SIMP_DFE_NUM_OPTIONS = 9
};
enum SIMP_DFE_GAMEMODES {
    SIMP_DFE_GAMEMODE_LOAD_SINGLE_ZONE = 0,
    SIMP_DFE_NUM_GAMEMODES = 1
};

// Development front end: text menu for game mode, game type, level, player count and FMV. The platform half
// does the level files, FMV list and network play.
class Simp_DevelopmentFrontEnd {
public:
    static void Initialise();
    static bool Update();
    static void Shutdown();
    static void Update_KeyControls();
    static void Render();
    static void OnAccept();
    static void AlterGameType(bool bForward);
    static void AlterLevelSelection(bool bForward);
    static void PrintInRectangle(const Asura_Bounding_Rectangle &xRect, unsigned int uColour, float fFontSize,
                                 unsigned int uFlags, const char *szText);
    static void AddLevelFile(Asura_String *pxFile);

    // Simp_Platform_DevelopmentFrontEnd.cpp
    static bool Platform_NeedToStartNetworkMode();
    static void Platform_RenderStartingNetworkMode();
    static bool Platform_UpdateStartingNetworkMode();
    static void Platform_ShutdownNetworkMode();
    static bool Platform_NeedToBuildFMVList();
    static void Platform_RenderBuildFMVList();
    static bool Platform_UpdateBuildFMVList();
    static void Platform_ClearFMVList();
    static char *Platform_GetShortPlatformName();
    static char *Platform_GetShortBuildName();
    static void Platform_GetLevelFiles();

    static int s_aiDFEControls[8];   // the menu's controls

    // Menu state and choices.
    static bool s_bSetupComplete;
    static float s_fIgnoreInputTimer;
    static SIMP_DFE_MENUMODE s_eMenuMode;
    static SIMP_DFE_OPTIONS s_eCurrentlyHighlitOption;
    static SIMP_DFE_GAMEMODES s_eCurrentGameMode;
    static SIMP_GAMETYPES s_eCurrentGameType;
    static int s_iNumberOfPlayers;
    static int s_iFMVIndex;
    static int s_iFMVAudioTrack;
    static bool s_bQuitRequested;
    static bool s_bUsingDevFE;
    static int s_aaiMinMaxPlayers[SIMP_DFE_NUM_GAMEMODES][2];
    static const char *s_aszGameModeNames[SIMP_DFE_NUM_GAMEMODES];
    static const bool s_abGameModesAvailable[SIMP_DFE_NUM_GAMEMODES];
    static const char *s_aszGameTypeNames[SIMP_NUM_GAMETYPES];
    static bool s_abGameTypeAvailableSP[SIMP_NUM_GAMETYPES];
    static bool s_abGameTypeAvailableMP[SIMP_NUM_GAMETYPES];
};

#endif
