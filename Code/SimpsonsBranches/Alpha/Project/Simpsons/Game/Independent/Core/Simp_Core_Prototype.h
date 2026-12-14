#ifndef SIMP_CORE_PROTOTYPE_H
#define SIMP_CORE_PROTOTYPE_H

// Prototype view of Simp_Core. Adds the started-from-the-development-menu flag next to RequestState, and the
// game states. The development front end requests state 2.
// NOTE: never included together with the retail Simp_Core.h.
enum SIMP_GAMESTATE_ID {
    SIMP_GAMESTATE_VOID,
    SIMP_GAMESTATE_IN_GAME,
    SIMP_GAMESTATE_SHUTTING_DOWN,
    SIMP_GAMESTATE_MENU_LOAD_LEVEL_REQUEST,
    SIMP_GAMESTATE_TRANSITION,
    SIMP_GAMESTATE_FRONT_END_DEVELOPMENT
};

// Game core state requests.
class Simp_Core {
public:
    static void RequestState(SIMP_GAMESTATE_ID eState);
    static bool s_bStartedFromDevMenu;
};

#endif
