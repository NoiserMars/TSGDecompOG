#ifndef SIMP_CORE_H
#define SIMP_CORE_H

// Game core. Start-up, main loop, game-state machine and shutdown, plus the Wii platform hooks.
#include "Asura_LocalisedText_Language.h"

// Top-level game states.
enum SIMP_GAMESTATE_ID {
    SIMP_GAMESTATE_VOID,
    SIMP_GAMESTATE_IN_GAME,
    SIMP_GAMESTATE_SHUTTING_DOWN,
    SIMP_GAMESTATE_MENU_LOAD_LEVEL_REQUEST,
    SIMP_GAMESTATE_TRANSITION,
    SIMP_GAMESTATE_FRONT_END_DEVELOPMENT
};

//-----------------------------------------------------------------------------
// Purpose: Game start-up/shutdown, main loop, game state switching. A requested state is picked up at the next
//          state check.
//-----------------------------------------------------------------------------
class Simp_Core {
public:
    static void EarlyInitialise();
    static void LateInitialise();
    static void Shutdown();
    static bool MainLoop();
    static void RequestState(SIMP_GAMESTATE_ID eState);
    static void CheckForStateChange();
    static void ExecuteState_InGame();
    static void ExecuteState_Transition();
    static void Platform_EarlyInitialise();
    static void Platform_LateInitialise();
    static const char *Platform_GetLevelExtension();
    static Asura_LocalisedText_Language Platform_GetLanguage();

    static SIMP_GAMESTATE_ID s_eGameState;
    static SIMP_GAMESTATE_ID s_ePendingGameState;
    static bool s_bReadyToQuit;
};

#endif
