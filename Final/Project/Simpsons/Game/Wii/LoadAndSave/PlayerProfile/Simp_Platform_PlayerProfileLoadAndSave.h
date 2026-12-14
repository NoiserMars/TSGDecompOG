#ifndef SIMP_PLATFORM_PLAYERPROFILELOADANDSAVE_H
#define SIMP_PLATFORM_PLAYERPROFILELOADANDSAVE_H

// Wii half of player-profile saving and loading.
#include "Simp_PlayerProfileLoadAndSave.h"   // the class, Asura_Time, SIMP_LOADSAVE_RESULT

// Wii save layer. Starts manual saves, autosaves, loads and the start-up save block check; updates whichever is
// in progress; checks whether a profile name is taken.
class Simp_Wii_LoadAndSave {
public:
    static void Initialise();
    static void Shutdown();
    static void BeginManualSave(const Asura_StaticSaveBlock &xSaveBlock);
    static void BeginStartup(Asura_StaticSaveBlock &xSaveBlock);
    static void BeginAutoSave(const Asura_StaticSaveBlock &xSaveBlock);
    static void BeginLoad(Asura_StaticSaveBlock &xSaveBlock);
    static bool Update();
    static bool IsProfileNameDuplicate(const wchar_t *pwcName);
};

#endif
