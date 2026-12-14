#ifndef SIMP_LOADANDSAVE_H
#define SIMP_LOADANDSAVE_H

#include "Simp_PlayerProfileLoadAndSave.h"   // LOAD_SAVE_OPERATION_STATE

class Asura_ProtoSaveBlock;
class Asura_StaticSaveBlock;
class Asura_Time;

//-----------------------------------------------------------------------------
// Purpose: Memory card save/load. Start-up checks, saves, autosaves, loads and deletes. Also the main and
// mid-level save blocks, checkpoint saves and restores, and the save profiles' names and dates.
//-----------------------------------------------------------------------------
class Simp_LoadAndSave {
public:
    static void Initialise();
    static void Shutdown();
    static void DoMemCardStartup();
    static void DoMemCardSave();
    static void DoMemCardAutosave();
    static void DoMemCardLoad();
    static void DoMemCardDelete();
    static void DoMemCardGetDirectory();
    static void DoSave(bool bCheckpoint, bool bAutosave, bool bForce);
    static void DoLoad(bool bCheckpoint);
    static void DoRestoreCheckpoint();
    static bool GameLoadedCallback(Asura_StaticSaveBlock &xSaveBlock);
    // Reads the header chunk of a save block. False if it can't be read.
    static bool RestoreHeader(Asura_StaticSaveBlock &xSaveBlock);
    static void DoCheckpointLoad(const Asura_ProtoSaveBlock &xSaveBlock);
    static void DoNonCheckpointLoad(const Asura_ProtoSaveBlock &xSaveBlock);
    static bool LoadDataValidationFunction(const void *pData, unsigned int uSize, unsigned int uVersion);
    static void SetLevelFileName(const char *pcFileName);
    static bool IsBusy();
    static void InvalidateCheckpointSave();
    // Reads the header chunk of the current save. False if it can't be read.
    static bool RestoreCurrentHeader();
    static void SetProfileName(unsigned int uProfile, wchar_t *pwcName);
    static void SetProfileDescription(unsigned int uProfile, wchar_t *pwcDescription);
    static void SetProfileDateTime(unsigned int uProfile, Asura_Time xTime);
    // Save profile text, and the state of the save operation in progress.
    static wchar_t *GetProfileDateTimeText(unsigned int uProfile);
    static wchar_t *GetProfileName(unsigned int uProfile);
    static wchar_t *GetProfileDescription(unsigned int uProfile);
    static LOAD_SAVE_OPERATION_STATE GetLoadSaveOperationState();

    static Asura_StaticSaveBlock *s_pxMainSaveBlock;
    static Asura_StaticSaveBlock *s_pxMidLevelSaveBlock;
    static bool s_bDoneSave, s_bGameInProgress, s_bHasMidLevelSave, s_bSaveReturnsToCheckpoint,
                s_bIsLoadingSavedCheckpoint, s_bIsGameLoadedCallback;
    static char s_szLevelFileName[64];
};

#endif
