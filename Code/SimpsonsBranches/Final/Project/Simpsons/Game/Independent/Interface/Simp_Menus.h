#ifndef SIMP_MENUS_H
#define SIMP_MENUS_H
// Game menus. Front end, pause, options, profiles, episode select, trophies, cliches, movies, the MoH flag map,
// the Wii moments and the credits.
class Asura_Message_GUIMenu_Notify;
class Asura_Vector_3;
class Asura_ServerEntity_CutsceneController;
// A player character, in the form the trophy room takes it.
enum Simp_Menu_Character { MENU_CHARACTER_0, MENU_CHARACTER_1, MENU_CHARACTER_2, MENU_CHARACTER_3 };
// Quit box kinds. The game also uses a fifth kind, passed as a number.
enum Simp_QuitBox_Type {
    SIMP_QUITBOX_GAME, SIMP_QUITBOX_QUITNOSAVE,
    SIMP_QUITBOX_EPISODE, SIMP_QUITBOX_DROPOUT
};
class Asura_String;
class Asura_Vector_2;
class Asura_Vector_3;
class Asura_GUIMenu_Root;
// Time format for GetLocalisedTime. 1 and 2 pick shorter forms, anything else prints the full time.
enum Simp_Menu_Localised_Time_Format {};
// Wii-moment level for GetWiiMomentLevelName, 0..10 for the eleven Wii-moment levels.
enum Simp_WiiMoment_Level {};
// Title shown on the front-end menus.
enum Simp_Menu_Title {
    SIMP_MENU_TITLE_NONE, SIMP_MENU_TITLE_MAIN, SIMP_MENU_TITLE_EPISODESELECT, SIMP_MENU_TITLE_OPTIONS,
    SIMP_MENU_TITLE_CONTROLS, SIMP_MENU_TITLE_AUDIO, SIMP_MENU_TITLE_DISPLAY, SIMP_MENU_TITLE_EXTRAS,
    SIMP_MENU_TITLE_INTERIORS, SIMP_MENU_TITLE_MAX
};
// The sixteen episodes in order. ENDOFLIST also means no episode matched.
enum Simp_Menu_Episode {
    SIMP_MENU_EPISODE_LOC, SIMP_MENU_EPISODE_BMB, SIMP_MENU_EPISODE_80B, SIMP_MENU_EPISODE_TREE, SIMP_MENU_EPISODE_MOB,
    SIMP_MENU_EPISODE_CHEATER, SIMP_MENU_EPISODE_DOD, SIMP_MENU_EPISODE_SHADOW, SIMP_MENU_EPISODE_DSSS,
    SIMP_MENU_EPISODE_BBIN, SIMP_MENU_EPISODE_NQUEST, SIMP_MENU_EPISODE_GTS, SIMP_MENU_EPISODE_MOH,
    SIMP_MENU_EPISODE_BSHFF, SIMP_MENU_EPISODE_RHYMES, SIMP_MENU_EPISODE_MEETPLAYER, SIMP_MENU_EPISODE_ENDOFLIST
};
// Profile editing states, kinds of profile screen, and the platforms the menus know about.
enum Simp_Menu_Profile_Edit_State {
    SIMP_PROFILE_EDIT_NONE,
    SIMP_PROFILE_EDIT_START,
    SIMP_PROFILE_EDIT_UPDATE,
    SIMP_PROFILE_EDIT_FINISH
};
enum Simp_Menu_Profile_GUI_Type {
    SIMP_PROFILE_GUI_TYPE_LOAD,
    SIMP_PROFILE_GUI_TYPE_SAVE,
    SIMP_PROFILE_GUI_TYPE_DELETE
};
enum Simp_Menu_Platform {
    SIMP_MENU_PLATFORM_PC,
    SIMP_MENU_PLATFORM_PS2,
    SIMP_MENU_PLATFORM_PSP,
    SIMP_MENU_PLATFORM_WII,
    SIMP_MENU_PLATFORM_ENDOFLIST
};
// One save profile: name (nine wide characters) and file name.
struct Simp_Menu_Profile_Details {
    wchar_t wszProfileName[9];
    char szFileName[32];
};
typedef char SimpMenuProfileDetailsSize[sizeof(Simp_Menu_Profile_Details) == 50 ? 1 : -1];
// Flag on the MoH map: world position, map position, and whether it's shown. Defined in Simp_Menus.cpp.
struct Simp_Menu_MoH_FlagInfo;
// A movie on the movies screen.
struct Simp_Movie_Item;
class Asura_GUIMenu_Root;
class Asura_GUIMenu_Element_Image;
// Trophy on the trophy room screen. The cliche screen uses the same record. Last word not named yet.
struct Simp_Trophy_Item {
    unsigned int uID;
    unsigned int uLockID;
    unsigned int uUnlockID;
    Asura_GUIMenu_Root *pxGroup;
    Asura_GUIMenu_Element_Image *pxLocked;
    Asura_GUIMenu_Element_Image *pxUnlocked;
    float fPosX;
    float fWidth;
    float fHeight;
    int iLevelIndex;
    unsigned int uUnused;
};
typedef char SimpTrophyItemSize[sizeof(Simp_Trophy_Item) == 44 ? 1 : -1];
class Asura_GUIMenu_Dims;
// Menu background character state as it slides on and off.
enum Simp_Menu_BGChar_State {
    SIMP_BGCHAR_OFF,
    SIMP_BGCHAR_MOVING_ON,
    SIMP_BGCHAR_ON,
    SIMP_BGCHAR_MOVING_OFF
};
// One cheat code: up to six input keys plus the sequence length.
struct Simp_CheatKeySequence {
    short asKeys[6];
    unsigned int uLength;
};
typedef char SimpCheatKeySequenceSize[sizeof(Simp_CheatKeySequence) == 16 ? 1 : -1];
// Name format of the menu scan-line elements, defined in Simp_Platform_Menus.cpp.
extern char *g_pcScanLineID;
//-----------------------------------------------------------------------------
// Purpose: Runs every game menu through the GUI menu system and its console commands.
// Front end and episode select, pause and quit boxes, options, save profiles, the trophy room, cliches and
// movies, the MoH flag map, the objectives and episode complete screens, the Wii moment menus, credits and cheats.
//-----------------------------------------------------------------------------
class Simp_Menus {
public:
    static void UpdateInteriorUnlockedFlags();
    static bool ConsoleCmd_PlayFMV(bool help);
    static bool s_bInteriorUnlocked[5];
    static int s_iMoviesCurrent;
    static bool ConsoleCmd_DeInitClicheScreen(bool help);
    static bool ConsoleCmd_DeInitMoviesScreen(bool help);
    static int GetNumberOfCollectiblesFoundInLevel(int character,int level);
    static int GetNumberOfCollectiblesInLevel(int character,int level);
    static bool ConsoleCmd_LoadSelectedEpisode(bool help);
    static bool ConsoleCmd_LoadNamedEpisode(const char *name,bool query,bool help);
    static bool ConsoleCmd_ChooseEpisode(bool help);
    static bool ConsoleCmd_ChooseInterior(bool help);
    static bool ConsoleCmd_ContinueGame(bool help);
    static const char *Platform_GetLevelExtension();
    static void GetLevelFilenameFromNumber(int iNumber, Asura_String &xFilename);
    static const char *GetHubToReturnTo(const char *pszLevelName);
    // Level that comes after the given one.
    static const char *GetLevelToGotoNext(const char *pszLevelName);
    static Asura_ServerEntity_CutsceneController *s_pxPlayingCutscene;
    static char s_acSelectedEpisodeName[64];
    static bool s_bReplayingEpisode, s_bInteriorSelected;
    static float s_fEpSelCountdown, s_fIntSelCountdown;
    static int s_iActiveProfileIndex;
    static int GetLevelNumberFromFileName(const char *pszLevelName);
    static int FindEpisodeIndexFromName(const char *pcName);
    static void OpenTrophyRoomMenu(Simp_Menu_Character character,unsigned int controlMap);
    static bool ConsoleCmd_DivertToMainMenu(bool help);
    static bool ConsoleCmd_WiiMomentSetNumPlayers(unsigned int players,bool query,bool help);
    static bool ConsoleCmd_WiiMomentOpenMenu(unsigned int menu,bool query,bool help);
    static bool ConsoleCmd_WiiMomentCloseMenu(unsigned int menu,bool query,bool help);
    static const char *GetWiiMomentLevelName(Simp_WiiMoment_Level eLevel);
    static bool ConsoleCmd_ResetToLastCheckpoint(bool help);
    static bool ConsoleCmd_InitMoHMapScreen(bool help);
    static void ClearPlayerPreferences();
    static void Movies_PosTween(Asura_Vector_3 *pxOut,Asura_Vector_3 *pxTo,Asura_Vector_3 *pxFrom,float fT);
    static int s_eTrophyCharacter, s_eWiiMomentMenu, s_iWiiMomentSelection, s_eWiiMomentLevel;
    static bool s_bWiiMomentQuickDraw;
    static float s_fWorldTop, s_fWorldLeft, s_fWorldBottom, s_fWorldRight, s_fWorldWidth, s_fWorldHeight;
    static float s_fMapTop, s_fMapLeft, s_fMapBottom, s_fMapRight, s_fMapWidth, s_fMapHeight;
    static bool OpenObjectivesMenu(unsigned int controlMap);
    static bool BeginPauseSequence(unsigned int uController);
    static bool OpenEpisodeCompleteMenu();
    static void Platform_LoadMenusOnLevelLoad();
    static bool IsPauseMenuOn();
    static bool ConsoleCmd_OpenEpisodeReplay(bool help);
    static bool ConsoleCmd_DeInitStartMenu(bool help);
    static bool ConsoleCmd_InitMainMenu(bool help);
    static bool ConsoleCmd_InitPauseMenu(bool help);
    static bool ConsoleCmd_OpenPauseMenu(bool help);
    static bool ConsoleCmd_ClosePauseMenu(bool help);
    static bool ConsoleCmd_SaveFromPauseMenu(bool help);
    static bool ConsoleCmd_DeInitClosePauseSequence(bool help);
    static bool ConsoleCmd_WiiMomentGameOverQuit(bool help);
    static void UpdateEpisodeSelect();
    static bool s_bEpisodeFinished, s_bForceOptionsAutosave;
    static int s_iControlMapIndexEnteringPause;
    static Simp_Menu_Episode s_eEpisodeType;
    static unsigned int s_uEpisodeDisplayIndex, s_uLastEpisodeDisplayIndex;
    static void LoadLevel();
    static void SetStartLevelName(const char *name);
    static void StartQuitDialog(unsigned int text,Simp_QuitBox_Type type,unsigned int pageHash);
    static void StartWiiMomentDialog();
    static void UpdateMoHMapAvailable();
    static void EnableMoHFlagMap() { s_bMoHMapAllowed = true; UpdateMoHMapAvailable(); }
    static void StartProfileEditing(bool bOSKOnStartup);
    static bool ConsoleCmd_OpenMoHMapMenu(bool help);
    static bool ConsoleCmd_SetMenuTitle(unsigned int title,bool query,bool help);
    static bool ConsoleCmd_SetCalloutDisplay(unsigned int display,bool query,bool help);
    static bool ConsoleCmd_SetupEpisodeSelectMenu(unsigned int title,bool query,bool help);
    static bool ConsoleCmd_SetupInteriorMenu(unsigned int title,bool query,bool help);
    static bool ConsoleCmd_CloseBackground(bool help);
    static bool ConsoleCmd_OpenMainMenu(bool help);
    static bool ConsoleCmd_OpenInteriorsMenu(bool help);
    static bool ConsoleCmd_OpenMoviesMenu(bool help);
    static bool ConsoleCmd_OpenClicheMenu(bool help);
    static bool ConsoleCmd_Start2MainTransition(bool help);
    static bool ConsoleCmd_StartPSPNameEntry(bool help);
    static bool ConsoleCmd_SetQuitResult(const char *value,bool query,bool help);
    static char s_acStartLevelName[64];
    static unsigned int s_uQuitBoxVal, s_uLastFocusedMenu;
    static bool s_bQuitBoxActive, s_bEpisodeSelected;
    static int s_eInteriorType;
    static void Initialise();
    static void Shutdown();
    static void Update();
    static void Platform_Update();
    static void UpdateBackgrounds();
    static void Profile_UpdateMemCardOps();
    static void Profile_UpdateEditing();
    static void Profile_UpdateInfo();
    static void Platform_Profile_ProcessStartupCheck_Early();
    static void Platform_Profile_ProcessStartupCheck_Late();
    static void Profile_WaitForStartupProfileFinishSave();
    static void UpdateQuitBox();
    static void Trophy_Update();
    static void UpdateWiiMomentSelect();
    static void MOH_MapUpdate();
    static void MOH_UpdateFlagInfo();
    static void Options_UpdateVideo();
    static void Cliche_Update();
    static void Cliche_UpdateTextDetails(unsigned int uIndex);
    static void Movies_Update();
    static void Movies_UpdateTextDetails(unsigned int);
    static void UpdateCheatSequences();
    static void AddLevelFile(Asura_String *pxFile);
    // Cheat code table.
    static const Simp_CheatKeySequence *Platform_GetCheatKeySequenceInfo();
    static void PositionLinearInterpolate(Asura_Vector_3 *pxOut, Asura_Vector_2 *pxStart, Asura_Vector_2 *pxEnd, float fT);
    static void Quit(bool bSave, bool bReturnToHub);
    static bool s_bEpisodeLocked;
    static bool s_bIsExitEnabled;
    // Worked out by ConsoleCmd_InitCollectibleTotals.
    static unsigned int s_uCollectibleTotalLeftPlayer, s_uCollectibleTotalRightPlayer;
    static bool s_bLeftPlayerCollectibleTrophy, s_bRightPlayerCollectibleTrophy, s_bDeathsTrophy, s_bClicheTrophy;
    static bool s_bLeastDeathsIsSet;
    static bool ConsoleCmd_InitCollectibleTotals(bool);
    // Prints a time in the given format into a wide-character buffer.
    static unsigned int GetLocalisedTime(wchar_t *pwszBuffer, unsigned int uSize, float fSeconds,
                                         Simp_Menu_Localised_Time_Format eFormat, bool bClamp);
    static bool s_bDisplayHomer, s_bDisplayMarge, s_bDisplayBart, s_bDisplayLisa;
    static bool s_bTimeTrophy;
    // Background layout set up by InitBackgroundInfo.
    static Asura_Vector_2 s_xCharFinalPos, s_xCharOrgPos;
    static unsigned int s_uScanLineCount, s_uScanLineWrapY;
    static Asura_GUIMenu_Root *s_apxScanLines[12];
    // Background character animated by UpdateBackgrounds.
    static bool s_bCharEyeBlink;
    static float s_fCharEyeBlinkDelay, s_fCharMoveVal, s_fCharCountdown;
    static Simp_Menu_BGChar_State s_eCharState;
    // Menu state reset by ClearLocalVariables.
    static bool s_bHasActiveProfile;
    static float s_fVideoBrightness;
    static wchar_t s_wszProfileEditName[9];
    static Simp_Menu_Profile_Details s_axProfileInfo[5];
    static Simp_Menu_Profile_Edit_State s_eEditProfileState;
    static unsigned int s_uNumAvailableProfiles;
    static bool s_bTrophyUnlocked[11];
    static bool s_bHilightedProfileEmpty, s_bProfileMenuActive;
    static unsigned int s_uLastKnownProfileHash;
    static Simp_Menu_Profile_GUI_Type s_eProfileMenuType;
    static bool s_bLoadSaveProcessing, s_bLastLoadSaveBusyFlag, s_bStartupProfileFinishSave;
    static bool s_bMemCardStartup_Late, s_bMemCardStartup_Early;
    static bool s_bIsHubPause, s_bIsPlayer2Pause;
    static bool s_bEpisodeFinishGood, s_bEpisodeFinishBad, s_bEpisodeNoDeaths, s_bEpisodeTimeBelowPar;
    static bool s_bDevMode, s_bQuitEpisode;
    static Simp_Menu_Platform s_ePlatform;
    static bool s_abClicheUnlocked[31];
    static Asura_Vector_3 s_axTrophyPos[5], s_axTrophyScrollPos[5];
    static Simp_Trophy_Item *s_apxTrophyItems[5];
    static Asura_GUIMenu_Dims s_xOrgInDims, s_xOrgOutDims;
    static int s_iTrophyCurrent, s_iTrophyForwardTo, s_iTrophyDisplayCurrent;
    static float s_fTrophyOffsetX, s_fTrophyTargetX, s_fTrophyIncommingScaleAdd, s_fTrophyOutgoingScaleAdd;
    static float s_fTrophyScaleMax;
    static Asura_Vector_3 s_axClichePos[5], s_axClicheScrollPos[5];
    static Simp_Trophy_Item *s_apxClicheItems[5];
    static int s_iClicheCurrent, s_iClicheDisplayCurrent;
    static float s_fClicheIncommingScaleAdd, s_fClicheOutgoingScaleAdd, s_fClicheScaleMax;
    static bool s_bMovieDisplayButton;
    static int s_iMoviesDisplayCurrent;
    static float s_fMoviesIncommingScaleAdd, s_fMoviesOutgoingScaleAdd, s_fScroll, s_fScrollDir, s_fMovieScaleMax;
    static Asura_Vector_3 s_axMoviePos[5], s_axMovieScrollPos[5];
    static Simp_Movie_Item *s_apxMovieItems[5];
    static Simp_Menu_MoH_FlagInfo s_axMohFlagData[20];
    static int s_iCollectedFlagCount;
    static bool s_bCheatProfileNameEntered, s_bUpdateVideoOptions, s_bHilightedProfileInUse;
    static bool s_bInteriorLocked;
    static int s_iCurCheatSequence;
    static int s_iCurCheatSequenceStage;
    static float s_fLastSequenceStageTimestamp;
    static void Start();
    static bool OpenMainMenu();
    static void ShutdownPauseMenu();
    static bool IsPauseMenuOpen();
    static void Menu_Callback(const Asura_Message_GUIMenu_Notify *);
    static bool ConsoleCmd_DeInitCollectibleTotals(bool);
    static void SyncOptionSettings();
    static void SafeResetGameMenuVars();
    static bool IsCheatEnabled(unsigned int cheat);
    static void Credits_Render();
    static bool OpenWiiMomentNextPlayerMenu();
    static bool OpenWiiMomentGameOverMenu();
    static bool IsWiiMomentMenuOpen();
    static void SetVibrateOn(unsigned int player, bool enabled);
    static bool IsVibrateOn(unsigned int player);
    static void SetInvertXOn(unsigned int player, bool enabled);
    static bool IsInvertXOn(unsigned int player);
    static void SetInvertYOn(unsigned int player, bool enabled);
    static bool IsInvertYOn(unsigned int player);
    static void SetControlSensiX(unsigned int player, float sensitivity);
    static void SetControlSensiY(unsigned int player, float sensitivity);
    static float GetControlSensiX(unsigned int player);
    static float GetControlSensiY(unsigned int player);
    static float GetCameraHorzMultiplier(unsigned int player);
    static float GetCameraVertMultiplier(unsigned int player);
    static void ClearLocalVariables();
    static void RegisterConsoleVars();
    static void Profile_RegisterConsoleVars();
    static void Trophy_RegisterConsoleVars();
    static bool ConsoleCmd_InitTrophyScreen(bool help);
    static bool ConsoleCmd_DeInitTrophyScreen(bool help);
    static void Options_RegisterConsoleVars();
    static bool ConsoleCmd_PopulateLevelList(unsigned int index, bool query, bool help);
    static void Platform_ConvertCharToUnicode(unsigned short *puOut, char cIn);
    static bool ConsoleCmd_SelectEpisode(unsigned int index, bool query, bool help);
    static bool ConsoleCmd_ExitEpisode(bool help);
    static bool ConsoleCmd_ExitOrDropOutFromPauseMenu(bool help);
    static bool ConsoleCmd_InitClicheScreen(bool help);
    static bool ConsoleCmd_InitMoviesScreen(bool help);
    static bool ConsoleCmd_InitTTDScreen(bool help);
    static bool ConsoleCmd_OpenTTDScreen2(bool help);
    static bool s_bCanDropOut;
    // s_eProfTitleBackup keeps a copy of s_eTitleType.
    static bool s_bControlsCurrentControllerVibrateOn;
    static bool s_bControlsCurrentControllerInvertX;
    static bool s_bControlsCurrentControllerInvertY;
    static float s_fControlsCurrentControllerSensiX;
    static float s_fControlsCurrentControllerSensiY;
    static Simp_Menu_Title s_eProfTitleBackup;
    static bool s_bHilightedProfileInUseBackup;
    static bool s_bProfileOSKOnStartup;
    static bool s_bSaveAllowed;
    static int s_iActiveProfileIndexBackup;
    static int s_iProfileSlotIndexToUseBackup;
    static void Platform_Initialise();
    static void Platform_GetLevelFiles();
    static void Options_UpdateCameraMultipliers(unsigned int player);
    // Options menu commands.
    static bool ConsoleCmd_OpenOptionsMenu(bool help);
    static bool ConsoleCmd_InitAudioOptions(bool help);
    static bool ConsoleCmd_DeInitAudioOptions(bool help);
    static bool ConsoleCmd_AcceptAudioOptions(bool help);
    static bool ConsoleCmd_CancelAudioOptions(bool help);
    static bool ConsoleCmd_InitVideoOptions(bool help);
    static bool ConsoleCmd_DeInitVideoOptions(bool help);
    static bool ConsoleCmd_AcceptVideoOptions(bool help);
    static bool ConsoleCmd_CancelVideoOptions(bool help);
    static bool ConsoleCmd_InitControlsOptions(bool help);
    static bool ConsoleCmd_DeInitControlsOptions(bool help);
    static bool ConsoleCmd_AcceptControlsOptions(bool help);
    static bool ConsoleCmd_CancelControlsOptions(bool help);
    static void Platform_Options_SetScreenOffsets(float fOffsetX, float fOffsetY);
    static bool ConsoleCmd_SetupProfileSelectionData(bool help);
    static bool ConsoleCmd_ShutdownProfileSelectionData(bool);
    static bool ConsoleCmd_SetProfileNameText(bool help);
    static bool ConsoleCmd_CreateOrLoadProfile(unsigned int, bool, bool);
    static bool ConsoleCmd_LoadProfile(unsigned int, bool, bool);
    static bool ConsoleCmd_DeleteProfile(unsigned int, bool, bool);
    static bool ConsoleCmd_CancelCreateProfile(bool);
    static bool ConsoleCmd_DeInitSimpOSK(bool);
    static bool ConsoleCmd_RestartOSK(bool);
    static bool ConsoleCmd_OpenPSPQueryMenu(bool);
    static void FindFiles(const char *szDir, const char *szFileWildcard, void (*pfnAddFileCallback)(Asura_String *));
    static bool Platform_ConsoleCmd_ProfileStartupCheck_Early(bool bHelp);
    static bool Platform_ConsoleCmd_ProfileStartupCheck_Late(bool bHelp);
    static bool ConsoleCmd_ExitEpisodeComplete(bool help);
    static bool ConsoleCmd_ExitEpisodeCompleteSeq(bool help);
    static bool ConsoleCmd_ExitEpisodeFailed(bool help);
    static bool ConsoleCmd_WiiMomentReplay(bool help);
    static bool ConsoleCmd_WiiMomentNextPlayer(bool help);
    static bool ConsoleCmd_DeInitMoHMapScreen(bool help);
    static bool ConsoleCmd_RollCredits(bool help);
    static bool ConsoleCmd_RollCreditsFrontend(bool help);
    static bool ConsoleCmd_ExitAllStatMenus(bool help);
    static bool ConsoleCmd_InitCreditsScreen(bool help);
    static void LoadWiiMomentMenus();
    static void LoadEpisodeCompleteMenus();
    static void LoadPauseMenu();
    static void LoadCreditsMenus();
    static void LoadBackgroundLayouts();
    static void InitBackgroundInfo();
    static void ApplyAudioVolumes();
    static void SetAudioVolumes(float sfx,float music,float voice);
    static bool ConsoleCmd_DeInitCreditsScreen(bool help);
    static Simp_Menu_Title s_eTitleType;
    static int s_eCalloutDisplay;
    static bool s_bCreditsFrontend, s_bLevelComplete;
    static bool s_bIsBootSequence;
    static bool s_bPauseMenuOn;
    static bool s_bPausedWhileCheckpointScreenOn;
    static bool s_bPausedWhileTrophyScreenOn;
    static bool m_bOptionMenuCancelled;
    static bool s_bTrophyRoomActive;
    static bool s_bMohMapActive;
    static bool s_bClicheUpdate;
    static bool s_bMoviesUpdate;
    static bool s_bCreditsRolling;
    static bool s_bMoHMapAvailable;
    static bool s_bMoHMapAllowed;
    static bool s_bAutosaveOn;
    static bool s_bAutosaveOnBackup;
    static bool s_bSubtitlesOn;
    static bool s_bSubtitlesOnBackup;
    static bool s_bControlsP1VibrateOn;
    static bool s_bControlsP2VibrateOn;
    static bool s_bControlsP1InvertX;
    static bool s_bControlsP2InvertX;
    static bool s_bControlsP1InvertY;
    static bool s_bControlsP2InvertY;
    static float s_fVideoOffsetX;
    static float s_fVideoOffsetY;
    static float s_fVideoOffsetXBackup;
    static float s_fVideoOffsetYBackup;
    static float s_fAudioSfxVolume;
    static float s_fAudioMusicVolume;
    static float s_fAudioVoiceVolume;
    static float s_fAudioSfxVolumeBackup;
    static float s_fAudioMusicVolumeBackup;
    static float s_fAudioVoiceVolumeBackup;
    static float s_fControlsP1SensiX;
    static float s_fControlsP2SensiX;
    static float s_fControlsP1SensiY;
    static float s_fControlsP2SensiY;
    static float s_fCameraP1HorzMultiplier;
    static float s_fCameraP2HorzMultiplier;
    static float s_fCameraP1VertMultiplier;
    static float s_fCameraP2VertMultiplier;
    static int s_eQuitType;
    static bool s_abCheatActive[4];
};
inline bool Simp_Menus::IsPauseMenuOn() { return s_bPauseMenuOn; }
#endif
