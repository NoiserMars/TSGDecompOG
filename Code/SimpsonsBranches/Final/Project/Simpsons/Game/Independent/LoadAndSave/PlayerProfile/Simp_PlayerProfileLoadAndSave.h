#ifndef SIMP_PLAYERPROFILELOADANDSAVE_H
#define SIMP_PLAYERPROFILELOADANDSAVE_H

class Asura_StaticSaveBlock;

#include "Asura_Time_System.h"   // Asura_Time, Asura_Time_System

// Save operation in progress.
// NOTE: the game stores 1..6 for the operation started (load, manual save, autosave, start-up, directory, delete),
// not what these names suggest. The sources store the numbers.
enum LOAD_SAVE_OPERATION_STATE {
    LSOS_NONE = 0, LSOS_BUSY = 1, LSOS_LOAD_COMPLETE = 2, LSOS_SAVE_COMPLETE = 3,
    LSOS_DIRECTORY_COMPLETE = 4, LSOS_DELETE_COMPLETE = 5, LSOS_FAILED = 6
};

// Result of the last save operation.
enum SIMP_LOADSAVE_RESULT {
    SIMP_LOADSAVE_INACTIVE = 0,
    SIMP_LOADSAVE_IN_PROGRESS = 1,
    SIMP_LOADSAVE_COMPLETE = 2,
    SIMP_LOADSAVE_FAILED = 3,
    SIMP_LOADSAVE_CANCELLED = 4,
    SIMP_LOADSAVE_NOTNEEDED = 5
};

// Memory card save/load for player profiles: start-up check, manual saves, autosaves, loads, directory,
// deletes, plus each profile's name, description and date. Platform_ functions are the Wii half.
class Simp_PlayerProfileLoadAndSave {
public:
    static void Initialise();
    static void Shutdown();
    static void Startup(Asura_StaticSaveBlock &xSaveBlock);
    static void ManualSave(Asura_StaticSaveBlock &xSaveBlock);
    static void Autosave(Asura_StaticSaveBlock &xSaveBlock);
    static void Load(Asura_StaticSaveBlock &xSaveBlock);
    static void GetDirectory(Asura_StaticSaveBlock &xSaveBlock);
    static void Delete();
    static wchar_t *GetProfileDateTimeText(unsigned int uProfile);
    static wchar_t *GetProfileName(unsigned int uProfile);
    static wchar_t *GetProfileDescription(unsigned int uProfile);
    static void SetProfileDateTime(unsigned int uProfile, Asura_Time xTime);
    static void SetProfileName(unsigned int uProfile, wchar_t *pwcName);
    static void SetProfileDescription(unsigned int uProfile, wchar_t *pwcDescription);
    static void Update() { Platform_Update(); }

    static void Platform_Initialise();
    static void Platform_Shutdown();
    static void Platform_BeginManualSave(const Asura_StaticSaveBlock &xSaveBlock);
    static void Platform_BeginStartup(Asura_StaticSaveBlock &xSaveBlock);
    static void Platform_BeginAutosave(const Asura_StaticSaveBlock &xSaveBlock);
    static void Platform_BeginLoad(Asura_StaticSaveBlock &xSaveBlock);
    static void Platform_BeginDelete();
    static void Platform_Update();
    static void Platform_BeginGetDirectory(Asura_StaticSaveBlock &xSaveBlock);
    static wchar_t *Platform_GetProfileDateTimeText(unsigned int uProfile);
    static wchar_t *Platform_GetProfileName(unsigned int uProfile);
    static wchar_t *Platform_GetProfileDescription(unsigned int uProfile);
    static void Platform_SetProfileDateTime(unsigned int uProfile, Asura_Time xTime);
    static void Platform_SetProfileName(unsigned int uProfile, wchar_t *pwcName);
    static void Platform_SetProfileDescription(unsigned int uProfile, wchar_t *pwcDescription);
    static bool Platform_IsProfileNameDuplicate(const wchar_t *pwcName);

    static SIMP_LOADSAVE_RESULT s_eResult;
    static bool s_bNeedAutosavePrompt;
    static int s_iProfileSlotIndex;
    static unsigned int s_uReadingProfileNumber;
    static bool s_bRetryOperation;
    static LOAD_SAVE_OPERATION_STATE s_bLoadSaveOperationState;
};

#endif
