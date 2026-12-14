#ifndef SIMP_GAME_CORE_H
#define SIMP_GAME_CORE_H

class Asura_ProtoSaveBlock;

//-----------------------------------------------------------------------------
// Purpose: Runs a level in game: init, update, render, shutdown, per-camera fades. Level requests (win, fail,
// death fail, pause, objectives, restart, checkpoint save/load, player 2 drop-in/out), level timer, death
// count, and save/load of its state.
//-----------------------------------------------------------------------------
class Simp_Game_Core {
public:
    static void Initialise();
    static void Update();
    static void Shutdown();
    static void Render();
    static void RenderFade();
    static void FadeOut(unsigned int camera, float duration);
    static void FadeIn(unsigned int camera, float duration);
    static bool FadeFinished(unsigned int camera);
    static bool FadingOut(unsigned int camera);
    static unsigned int GetCameraIDFromGuid(unsigned int guid);
    static void SetFadeAvailable(bool available);
    static bool IsInitialising();
    static bool IsLoadingCheckpointData();
    static void SetLoadingCheckpointData(bool loading);
    static void RequestPause(unsigned int player);
    static void RequestObjectives(unsigned int player);
    static bool IsPaused();
    static bool SaveToBlock(Asura_ProtoSaveBlock *pxBlock);
    static bool LoadFromBlock(const Asura_ProtoSaveBlock *pxBlock);
    static bool IsForcingEnableControls();
    static void ResetForceEnableControls();
    static void UpdateLevelTimer();
    static void IncrementDeaths();
    static void RequestDropIn();
    static void RequestDropOut();
    static bool CanPlayer2DropIn();
    static bool CanPlayer2DropOut();
    static void RequestCheckpointLoad();
    static void RequestDeathFail();
    static void ShutdownLoadingThread();
    static bool IsCheckpointSaveRequested();
    static bool IsCheckpointLoadRequested();
    static bool IsDeathFailRequested();
    static float GetLevelTimer();
    static void RequestWin() { s_bRequestWin = true; }
    static void RequestFail() { s_bRequestFail = true; }
    static void RequestCheckpointSave() { s_bRequestCheckpointSave = true; }
    static void SetLevelTimer(float fTime) { s_fLevelTimer = fTime; }

private:
    // Load screen shown while the level loads.
    static unsigned int GetLoadScreenHash();
    static const char *GetLoadScreenFile();
    static void Platform_InitialiseBeforeLoad();
    static void Platform_InitialiseAfterLoad();
    static unsigned int Platform_GetLoadScreenOverrideHash(bool firstLoad);
    static const char *Platform_GetLoadScreenOverrideFile(bool firstLoad);
    static bool Platform_DoLoad(void (*)(const void *), const void *);
    static void Platform_Shutdown();

public:
    // The menus read and write several of these flags directly.
    static bool s_bRequestExit, s_bRequestContinue, s_bRequestWin, s_bRequestFail;
    static bool s_bRequestDeathFail, s_bRequestPause, s_bRequestInterrupt;
    static bool s_bRequestCheckpointLoad, s_bRequestCheckpointSave, s_bRequestRestart;
    static bool s_bRequestObjectives, s_bIsLevelFailed, s_bIsLevelWon;
    static bool s_bRumblesStoppedForCutscene;
    static unsigned int s_uDevPauseItem, s_uDevPausePlayerIdx;
    static float s_fLevelTimer;
    static unsigned int s_uNumDeaths;
    static bool s_abFadingOut[2];
    static float s_afFade[2], s_afFadeTime[2];
    static bool s_bFadeAvailable;
    static float s_fDeathFailTimer;
};
#endif
