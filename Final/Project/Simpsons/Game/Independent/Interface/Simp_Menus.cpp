// TSG menus: front end, pause and episode-complete pages, episode / Wii moment select, profiles, trophies, cliches,
// movies, Moh map, cheat sequences. Driven by the GUI menu system's callback plus the menus' console commands and
// vars.
#include "Simp_Menus.h"
// NOTE: the memory-management object is defined first, so it is constructed before the HUD ID tables.
#include "Asura_MemoryManagement_System.h"
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
// The initialised menu statics.
int Simp_Menus::s_iActiveProfileIndexBackup = -1;
int Simp_Menus::s_iProfileSlotIndexToUseBackup = -1;
bool Simp_Menus::s_bSaveAllowed = true;
int Simp_Menus::s_iCurCheatSequence = -1;
int Simp_Menus::s_eWiiMomentMenu = -1;
int Simp_Menus::s_iWiiMomentSelection = 1;
int Simp_Menus::s_eWiiMomentLevel = -1;
bool Simp_Menus::s_bWiiMomentQuickDraw = true;
#include "Simp_Platform_HUD_IDs.h"
#include "Simp_Menus_Tables.h"
#include "Asura_GUIMenu_System.h"
#include "Asura_GUIMenu_Element_Text.h"
#include "Asura_GUIMenu_Menu_Page.h"
#include "Simp_Settings.h"            // with Simp_PlayerProfile.h
#include "Asura_CommandConsole.h"
#include "Simp_LoadAndSave.h"
#include "Simp_PlayerProfileLoadAndSave.h"
#include "Simp_Player_HUD.h"
#include "Asura_Sound_System.h"
#include "Asura_StreamValueViews.h"   // Asura_Vector_3
#include "Asura_Input.h"
#include "Asura_Sound_Event_System.h"
#include "Asura_ChunkLoading_System.h"
// True if a character's collectible is found in a profile (Bart 80, Homer 72, Lisa 56, Marge 32 collectibles).
inline bool MenuProfileBartCollected(Simp_PlayerProfile *profile, unsigned int bit) { return Simp_PlayerProfile::IsBitSet(profile->m_aucBart, bit, 80); }
inline bool MenuProfileHomerCollected(Simp_PlayerProfile *profile, unsigned int bit) { return Simp_PlayerProfile::IsBitSet(profile->m_aucHomer, bit, 72); }
inline bool MenuProfileLisaCollected(Simp_PlayerProfile *profile, unsigned int bit) { return Simp_PlayerProfile::IsBitSet(profile->m_aucLisa, bit, 56); }
inline bool MenuProfileMargeCollected(Simp_PlayerProfile *profile, unsigned int bit) { return Simp_PlayerProfile::IsBitSet(profile->m_aucMarge, bit, 32); }

#include "Simp_Bart_HUD.h"
#include "Simp_Homer_HUD.h"
#include "Simp_Lisa_HUD.h"
#include "Simp_Marge_HUD.h"

#include "Simp_Credits_System.h"
#include "Asura_GUIMenu_Audio.h"
#include "Simp_FMV.h"
#include "Simp_Core.h"
#include "Asura_MetaMusic_System.h"
#include "Asura_Phonon_System.h"
#include "Asura_Sound_Mixer_System.h"
extern "C" int atoi(const char *);
extern "C" char *strcpy(char *,const char *);
extern "C" int stricmp(const char *,const char *);
extern "C" void free(void *);
extern "C" void *memset(void *,int,unsigned long);
extern "C" void *malloc(unsigned long);
#include "Simp_Game_Core.h"
#include "Simp_ThoughtBubble.h"
extern bool g_bIsLoadingCheckpointData;
#include "Asura_Message.h"
#include "Asura_ServerEntity_CutsceneController.h"
#include "Simp_ServerEntity_Player.h"   // s_bFullPower (UpdateCheatSequences)
#include "Asura_GUIMenu_MessagePump.h"   // ConsoleCmd_InitCollectibleTotals
#include "Simp_HUD_System.h"
#include "Asura_Random.h"   // UpdateBackgrounds
// A flag on the Moh map: its world and map positions and whether it is shown.
struct Simp_Menu_MoH_FlagInfo {
    Asura_Vector_3 xWorldPos;
    Asura_Vector_2 xMapPos;
    bool bVisible;
};
typedef char SimpMenuMoHFlagInfoSize[sizeof(Simp_Menu_MoH_FlagInfo) == 24 ? 1 : -1];
typedef char CutsceneGuidOffset[(unsigned int)&((Asura_ServerEntity_CutsceneController*)0)->Guid==4?1:-1];
#include "Asura_Network.h"
unsigned int Asura_GetHashID(const char *);
#include "Asura_LocalisedText.h"   // GetLocalisedTime
#include "Simp_Episode_Descriptions.h"   // StartWiiMomentDialog
#include "Asura_StringUtil.h"   // FindEpisodeIndexFromName
#include "Asura_StringView.h"
#include "Asura_Viewport.h"   // InitClicheScreen (Width)
#include "Asura_Maths.h"   // ClampToRange (GetLevelFilenameFromNumber)
// DefaultFileToLoad is defined in Simp_Dialogue_Name_Mappings.cpp.
extern const char *DefaultFileToLoad;
#include "Simp_ClientEntity_Objective.h"   // InitTTDScreen
#include "Simp_Player.h"   // BeginPauseSequence
#include "Axon_PickupViews.h"   // MOH_UpdateFlagInfo (server physics objects)
#include "Simp_ClientEntity_PhysicsObject.h"   // MOH_UpdateFlagInfo
#include "Simp_ClientActor_BuddyViews.h"   // MOH_MapUpdate
#include "Simp_Bart_Message.h"   // MOH_MapUpdate (server Bart list)
#include "Simp_Homer_Message.h"   // MOH_MapUpdate (Homer lists)
#include "Asura_String.h"   // Asura_PrintfToBfr

// The menus' lists and statics.
static Asura_List<Asura_String> g_xLevelNames;
static Asura_List<Simp_Movie_Item> g_xMoviesUnlocked;
char Simp_Menus::s_acStartLevelName[64];
char Simp_Menus::s_acSelectedEpisodeName[64];
wchar_t Simp_Menus::s_wszProfileEditName[9];
Simp_Menu_Profile_Details Simp_Menus::s_axProfileInfo[5];
Asura_GUIMenu_Root *Simp_Menus::s_apxScanLines[12];
bool Simp_Menus::s_bTrophyUnlocked[11];
Asura_Vector_3 Simp_Menus::s_axTrophyPos[5];
Asura_Vector_3 Simp_Menus::s_axTrophyScrollPos[5];
Simp_Trophy_Item *Simp_Menus::s_apxTrophyItems[5];
Simp_Menu_MoH_FlagInfo Simp_Menus::s_axMohFlagData[20];
bool Simp_Menus::s_abClicheUnlocked[31];
Asura_Vector_3 Simp_Menus::s_axClichePos[5];
Asura_Vector_3 Simp_Menus::s_axClicheScrollPos[5];
Simp_Trophy_Item *Simp_Menus::s_apxClicheItems[5];
Asura_Vector_3 Simp_Menus::s_axMoviePos[5];
Asura_Vector_3 Simp_Menus::s_axMovieScrollPos[5];
Simp_Movie_Item *Simp_Menus::s_apxMovieItems[5];
bool Simp_Menus::s_bHasActiveProfile;
bool Simp_Menus::s_bIsHubPause;
bool Simp_Menus::s_bIsPlayer2Pause;
bool Simp_Menus::s_bIsExitEnabled;
bool Simp_Menus::s_bPausedWhileCheckpointScreenOn;
bool Simp_Menus::s_bPausedWhileTrophyScreenOn;
int Simp_Menus::s_iControlMapIndexEnteringPause;
bool Simp_Menus::s_bPauseMenuOn;
bool Simp_Menus::m_bOptionMenuCancelled;
bool Simp_Menus::s_bUpdateVideoOptions;
float Simp_Menus::s_fVideoBrightness;
float Simp_Menus::s_fAudioSfxVolume;
float Simp_Menus::s_fAudioMusicVolume;
float Simp_Menus::s_fAudioVoiceVolume;
float Simp_Menus::s_fAudioSfxVolumeBackup;
float Simp_Menus::s_fAudioMusicVolumeBackup;
float Simp_Menus::s_fAudioVoiceVolumeBackup;
bool Simp_Menus::s_bAutosaveOn;
bool Simp_Menus::s_bAutosaveOnBackup;
bool Simp_Menus::s_bForceOptionsAutosave;
bool Simp_Menus::s_bSubtitlesOn;
bool Simp_Menus::s_bSubtitlesOnBackup;
float Simp_Menus::s_fVideoOffsetX;
float Simp_Menus::s_fVideoOffsetY;
float Simp_Menus::s_fVideoOffsetXBackup;
float Simp_Menus::s_fVideoOffsetYBackup;
bool Simp_Menus::s_bControlsP1VibrateOn;
bool Simp_Menus::s_bControlsP1InvertX;
bool Simp_Menus::s_bControlsP1InvertY;
float Simp_Menus::s_fControlsP1SensiX;
float Simp_Menus::s_fControlsP1SensiY;
bool Simp_Menus::s_bControlsP2VibrateOn;
bool Simp_Menus::s_bControlsP2InvertX;
bool Simp_Menus::s_bControlsP2InvertY;
float Simp_Menus::s_fControlsP2SensiX;
float Simp_Menus::s_fControlsP2SensiY;
bool Simp_Menus::s_bControlsCurrentControllerVibrateOn;
bool Simp_Menus::s_bControlsCurrentControllerInvertX;
bool Simp_Menus::s_bControlsCurrentControllerInvertY;
float Simp_Menus::s_fControlsCurrentControllerSensiX;
float Simp_Menus::s_fControlsCurrentControllerSensiY;
Asura_ServerEntity_CutsceneController *Simp_Menus::s_pxPlayingCutscene;
Simp_Menu_Profile_Edit_State Simp_Menus::s_eEditProfileState;
unsigned int Simp_Menus::s_uNumAvailableProfiles;
Simp_Menu_Title Simp_Menus::s_eProfTitleBackup;
int Simp_Menus::s_iActiveProfileIndex;
bool Simp_Menus::s_bProfileMenuActive;
bool Simp_Menus::s_bHilightedProfileEmpty;
bool Simp_Menus::s_bHilightedProfileInUse;
bool Simp_Menus::s_bHilightedProfileInUseBackup;
unsigned int Simp_Menus::s_uLastKnownProfileHash;
Simp_Menu_Profile_GUI_Type Simp_Menus::s_eProfileMenuType;
bool Simp_Menus::s_bLoadSaveProcessing;
bool Simp_Menus::s_bMemCardStartup_Late;
bool Simp_Menus::s_bMemCardStartup_Early;
bool Simp_Menus::s_bStartupProfileFinishSave;
bool Simp_Menus::s_bProfileOSKOnStartup;
bool Simp_Menus::s_bCheatProfileNameEntered;
bool Simp_Menus::s_bLastLoadSaveBusyFlag;
bool Simp_Menus::s_bCharEyeBlink;
float Simp_Menus::s_fCharEyeBlinkDelay;
Simp_Menu_BGChar_State Simp_Menus::s_eCharState;
float Simp_Menus::s_fCharMoveVal;
Asura_Vector_2 Simp_Menus::s_xCharFinalPos;
Asura_Vector_2 Simp_Menus::s_xCharOrgPos;
float Simp_Menus::s_fCharCountdown;
unsigned int Simp_Menus::s_uScanLineCount;
unsigned int Simp_Menus::s_uScanLineWrapY;
Simp_Menu_Title Simp_Menus::s_eTitleType;
Simp_Menu_Episode Simp_Menus::s_eEpisodeType;
unsigned int Simp_Menus::s_uEpisodeDisplayIndex;
unsigned int Simp_Menus::s_uLastEpisodeDisplayIndex;
bool Simp_Menus::s_bEpisodeSelected;
float Simp_Menus::s_fEpSelCountdown;
bool Simp_Menus::s_bEpisodeLocked;
bool Simp_Menus::s_bEpisodeNoDeaths;
bool Simp_Menus::s_bEpisodeTimeBelowPar;
int Simp_Menus::s_eInteriorType;
bool Simp_Menus::s_bInteriorSelected;
bool Simp_Menus::s_bInteriorLocked;
float Simp_Menus::s_fIntSelCountdown;
bool Simp_Menus::s_bEpisodeFinishGood;
bool Simp_Menus::s_bEpisodeFinishBad;
bool Simp_Menus::s_bDisplayHomer;
bool Simp_Menus::s_bDisplayMarge;
bool Simp_Menus::s_bDisplayBart;
bool Simp_Menus::s_bDisplayLisa;
bool Simp_Menus::s_bIsBootSequence;
bool Simp_Menus::s_bDevMode;
Simp_Menu_Platform Simp_Menus::s_ePlatform;
bool Simp_Menus::s_bCanDropOut;
unsigned int Simp_Menus::s_uLastFocusedMenu;
unsigned int Simp_Menus::s_uQuitBoxVal;
bool Simp_Menus::s_bQuitBoxActive;
int Simp_Menus::s_eQuitType;
bool Simp_Menus::s_bQuitEpisode;
int Simp_Menus::s_eTrophyCharacter;
bool Simp_Menus::s_bTrophyRoomActive;
int Simp_Menus::s_iTrophyCurrent;
int Simp_Menus::s_iTrophyForwardTo;
float Simp_Menus::s_fTrophyOffsetX;
float Simp_Menus::s_fTrophyTargetX;
float Simp_Menus::s_fTrophyIncommingScaleAdd;
float Simp_Menus::s_fTrophyOutgoingScaleAdd;
Asura_GUIMenu_Dims Simp_Menus::s_xOrgInDims;
Asura_GUIMenu_Dims Simp_Menus::s_xOrgOutDims;
int Simp_Menus::s_iTrophyDisplayCurrent;
float Simp_Menus::s_fTrophyScaleMax;
bool Simp_Menus::s_bInteriorUnlocked[5];
bool Simp_Menus::s_bMohMapActive;
int Simp_Menus::s_iCollectedFlagCount;
float Simp_Menus::s_fWorldTop;
float Simp_Menus::s_fWorldLeft;
float Simp_Menus::s_fWorldBottom;
float Simp_Menus::s_fWorldRight;
float Simp_Menus::s_fWorldWidth;
float Simp_Menus::s_fWorldHeight;
float Simp_Menus::s_fMapTop;
float Simp_Menus::s_fMapLeft;
float Simp_Menus::s_fMapBottom;
float Simp_Menus::s_fMapRight;
float Simp_Menus::s_fMapWidth;
float Simp_Menus::s_fMapHeight;
unsigned int Simp_Menus::s_uCollectibleTotalLeftPlayer;
unsigned int Simp_Menus::s_uCollectibleTotalRightPlayer;
bool Simp_Menus::s_bLeftPlayerCollectibleTrophy;
bool Simp_Menus::s_bRightPlayerCollectibleTrophy;
bool Simp_Menus::s_bTimeTrophy;
bool Simp_Menus::s_bDeathsTrophy;
bool Simp_Menus::s_bClicheTrophy;
bool Simp_Menus::s_bLeastDeathsIsSet;
bool Simp_Menus::s_bEpisodeFinished;
bool Simp_Menus::s_bReplayingEpisode;
bool Simp_Menus::s_bMoHMapAvailable;
bool Simp_Menus::s_bMoHMapAllowed;
int Simp_Menus::s_eCalloutDisplay;
float Simp_Menus::s_fCameraP1HorzMultiplier;
float Simp_Menus::s_fCameraP1VertMultiplier;
float Simp_Menus::s_fCameraP2HorzMultiplier;
float Simp_Menus::s_fCameraP2VertMultiplier;
bool Simp_Menus::s_bClicheUpdate;
int Simp_Menus::s_iClicheCurrent;
float Simp_Menus::s_fClicheIncommingScaleAdd;
float Simp_Menus::s_fClicheOutgoingScaleAdd;
float Simp_Menus::s_fClicheScaleMax;
int Simp_Menus::s_iClicheDisplayCurrent;
bool Simp_Menus::s_bMoviesUpdate;
bool Simp_Menus::s_bMovieDisplayButton;
int Simp_Menus::s_iMoviesCurrent;
float Simp_Menus::s_fMoviesIncommingScaleAdd;
float Simp_Menus::s_fMoviesOutgoingScaleAdd;
int Simp_Menus::s_iMoviesDisplayCurrent;
float Simp_Menus::s_fScroll;
float Simp_Menus::s_fScrollDir;
float Simp_Menus::s_fMovieScaleMax;
bool Simp_Menus::s_bCreditsRolling;
bool Simp_Menus::s_bCreditsFrontend;
bool Simp_Menus::s_bLevelComplete;
int Simp_Menus::s_iCurCheatSequenceStage;
float Simp_Menus::s_fLastSequenceStageTimestamp;
bool Simp_Menus::s_abCheatActive[4];
// Cliche screen's level list (31 entries), hashed at startup.
static unsigned int g_auClicheLevelList[31] = {
    Asura_GetHashID("MENU_EPISODE_NAME_LOC"),
    Asura_GetHashID("MENU_EPISODE_NAME_LOC"),
    Asura_GetHashID("SIMP_LOCATION_HOUSE"),
    Asura_GetHashID("MENU_EPISODE_NAME_BMB"),
    Asura_GetHashID("MENU_EPISODE_NAME_BMB"),
    Asura_GetHashID("MENU_EPISODE_NAME_80B"),
    Asura_GetHashID("MENU_EPISODE_NAME_TREE"),
    Asura_GetHashID("MENU_EPISODE_NAME_MOB"),
    Asura_GetHashID("MENU_EPISODE_NAME_MOB"),
    Asura_GetHashID("MENU_EPISODE_NAME_CHEATER"),
    Asura_GetHashID("MENU_EPISODE_NAME_CHEATER"),
    Asura_GetHashID("SIMP_LOCATION_GARDEN"),
    Asura_GetHashID("MENU_EPISODE_NAME_DOD"),
    Asura_GetHashID("MENU_EPISODE_NAME_SHAD"),
    Asura_GetHashID("MENU_EPISODE_NAME_DSSS"),
    Asura_GetHashID("MENU_EPISODE_NAME_BBIN"),
    Asura_GetHashID("SIMP_LOCATION_GAMEHUB"),
    Asura_GetHashID("SIMP_LOCATION_GAMEHUB"),
    Asura_GetHashID("SIMP_LOCATION_HOUSE"),
    Asura_GetHashID("MENU_EPISODE_NAME_NQUEST"),
    Asura_GetHashID("MENU_EPISODE_NAME_NQUEST"),
    Asura_GetHashID("MENU_EPISODE_NAME_GTS"),
    Asura_GetHashID("MENU_EPISODE_NAME_GTS"),
    Asura_GetHashID("MENU_EPISODE_NAME_MOH"),
    Asura_GetHashID("MENU_EPISODE_NAME_MOH"),
    Asura_GetHashID("MENU_EPISODE_NAME_BSHFF"),
    Asura_GetHashID("MENU_EPISODE_NAME_BSHFF"),
    Asura_GetHashID("MENU_EPISODE_NAME_RHYMES"),
    Asura_GetHashID("MENU_EPISODE_NAME_RHYMES"),
    Asura_GetHashID("MENU_EPISODE_NAME_MEETPLAYER"),
    Asura_GetHashID("SIMP_GLOBAL"),
};
static Simp_Movie_Item g_axMoviesList[37] = {
    {0xd6fdc72bu,0,Asura_GetHashID("MENU_MOVIE_1"),{0.0f,0.0f},"loc_01",1},
    {0xd6fdc72cu,0,Asura_GetHashID("MENU_MOVIE_2"),{0.0f,0.0f},"loc_02",1},
    {0xd6fdc72du,0,Asura_GetHashID("MENU_MOVIE_31"),{0.0f,0.0f},"gam_01",2},
    {0xd6fdc72eu,0,Asura_GetHashID("MENU_MOVIE_3"),{0.0f,0.0f},"brt_01",2},
    {0xd6fdc72fu,0,Asura_GetHashID("MENU_MOVIE_4"),{0.0f,0.0f},"brt_02",2},
    {0xd6fdc730u,0,Asura_GetHashID("MENU_MOVIE_5"),{0.0f,0.0f},"80B_01",3},
    {0xd6fdc731u,0,Asura_GetHashID("MENU_MOVIE_6"),{0.0f,0.0f},"80B_03",3},
    {0xd6fdc732u,0,Asura_GetHashID("MENU_MOVIE_7"),{0.0f,0.0f},"hug_01",4},
    {0xd6fdc733u,0,Asura_GetHashID("MENU_MOVIE_8"),{0.0f,0.0f},"hug_05",4},
    {0x08bb1e65u,0,Asura_GetHashID("MENU_MOVIE_9"),{0.0f,0.0f},"mob_01",5},
    {0x08bb1e66u,0,Asura_GetHashID("MENU_MOVIE_10"),{0.0f,0.0f},"mob_03a",5},
    {0x08bb1e67u,0,Asura_GetHashID("MENU_MOVIE_32"),{0.0f,0.0f},"gam_02",5},
    {0x08bb1e68u,0,Asura_GetHashID("MENU_MOVIE_11"),{0.0f,0.0f},"gam_03",6},
    {0x08bb1e69u,0,Asura_GetHashID("MENU_MOVIE_12"),{0.0f,0.0f},"che_01",6},
    {0x08bb1e6au,0,Asura_GetHashID("MENU_MOVIE_33"),{0.0f,0.0f},"che_02",6},
    {0x08bb1e6bu,0,Asura_GetHashID("MENU_MOVIE_13"),{0.0f,0.0f},"dod_01",7},
    {0x08bb1e6cu,0,Asura_GetHashID("MENU_MOVIE_14"),{0.0f,0.0f},"dod_03",7},
    {0x08bb1e6du,0,Asura_GetHashID("MENU_MOVIE_15"),{0.0f,0.0f},"scd_01",8},
    {0x08bb1e6eu,0,Asura_GetHashID("MENU_MOVIE_16"),{0.0f,0.0f},"scd_03",8},
    {0x08bb1e84u,0,Asura_GetHashID("MENU_MOVIE_17"),{0.0f,0.0f},"sss_01",9},
    {0x08bb1e85u,0,Asura_GetHashID("MENU_MOVIE_18"),{0.0f,0.0f},"sss_03",9},
    {0x08bb1e86u,0,Asura_GetHashID("MENU_MOVIE_19"),{0.0f,0.0f},"gam_04",10},
    {0x08bb1e87u,0,Asura_GetHashID("MENU_MOVIE_34"),{0.0f,0.0f},"bin_01",10},
    {0x08bb1e88u,0,Asura_GetHashID("MENU_MOVIE_35"),{0.0f,0.0f},"gam_05",10},
    {0x08bb1e89u,0,Asura_GetHashID("MENU_MOVIE_20"),{0.0f,0.0f},"nvq_01",11},
    {0x08bb1e8au,0,Asura_GetHashID("MENU_MOVIE_21"),{0.0f,0.0f},"nvq_04",11},
    {0x08bb1e8bu,0,Asura_GetHashID("MENU_MOVIE_22"),{0.0f,0.0f},"gts_01",12},
    {0x08bb1e8cu,0,Asura_GetHashID("MENU_MOVIE_23"),{0.0f,0.0f},"gts_03",12},
    {0x08bb1e8du,0,Asura_GetHashID("MENU_MOVIE_24"),{0.0f,0.0f},"moh_01",13},
    {0x08bb1ea3u,0,Asura_GetHashID("MENU_MOVIE_25"),{0.0f,0.0f},"moh_03",13},
    {0x08bb1ea4u,0,Asura_GetHashID("MENU_MOVIE_26"),{0.0f,0.0f},"bsh_01",14},
    {0x08bb1ea5u,0,Asura_GetHashID("MENU_MOVIE_27"),{0.0f,0.0f},"bsh_05",14},
    {0x08bb1ea6u,0,Asura_GetHashID("MENU_MOVIE_36"),{0.0f,0.0f},"gam_06",15},
    {0x08bb1ea7u,0,Asura_GetHashID("MENU_MOVIE_28"),{0.0f,0.0f},"rwc_01",15},
    {0x08bb1ea8u,0,Asura_GetHashID("MENU_MOVIE_29"),{0.0f,0.0f},"rwc_03",15},
    {0x08bb1ea9u,0,Asura_GetHashID("MENU_MOVIE_30"),{0.0f,0.0f},"mtp_01",16},
    {0x08bb1eaau,0,Asura_GetHashID("MENU_MOVIE_37"),{0.0f,0.0f},"gam_07",16},
};

static MenuCharsInLevel g_axCharsInLevel[16] = {
    {"01_LOC",2,0},
    {"02_BMB",2,1},
    {"03_80B",2,1},
    {"04_TREE",1,3},
    {"05_MOB",4,3},
    {"06_CCPE",1,3},
    {"07_DOD",1,3},
    {"08_SHAD",1,2},
    {"09_DSSS",1,2},
    {"10_BARG",1,2},
    {"11_NEVQ",2,4},
    {"12_GTS",3,4},
    {"13_MOH",1,2},
    {"14_BSH",2,3},
    {"15_RWC",1,2},
    {"16_MTP",1,3},
};


// Sets the menu title and the button callouts that go with it.
inline void MenuSetTitleAndCallout(Simp_Menu_Title eTitle)
{
    Simp_Menus::s_eTitleType=eTitle;
    switch(Simp_Menus::s_eTitleType) {
    case SIMP_MENU_TITLE_MAIN: Simp_Menus::s_eCalloutDisplay=9; break;
    case SIMP_MENU_TITLE_EPISODESELECT: case SIMP_MENU_TITLE_OPTIONS: case SIMP_MENU_TITLE_EXTRAS: case SIMP_MENU_TITLE_INTERIORS: case SIMP_MENU_TITLE_MAX: Simp_Menus::s_eCalloutDisplay=1; break;
    case SIMP_MENU_TITLE_CONTROLS: case SIMP_MENU_TITLE_AUDIO: case SIMP_MENU_TITLE_DISPLAY: Simp_Menus::s_eCalloutDisplay=2; break;
    default: Simp_Menus::s_eCalloutDisplay=0; break;
    }
}

inline void MenuSetChannelVolume(const char *name,const float &volume)
{
    Asura_Sound_Mixer_Channel *channel=Asura_Sound_Mixer_System::FindChannelInternal(Asura_GetHashID(name));
    if(channel) {
        float currentVolume=volume;
        channel->m_xSettings.m_fVolume=currentVolume;
        channel->m_fFadeEndVolume=currentVolume;
        channel->m_fVolumeFadeTimer=1.0f;
        Asura_Sound_Mixer_System::SetChanged();
    }
}

// Movie at an index of the list, or 0.
inline Simp_Movie_Item *MenuMovieAt(const Asura_List<Simp_Movie_Item> &list,int index)
{
    if(index<0 || index>=list.m_iNumEntries) return 0;
    Asura_List_Node<Simp_Movie_Item> *node=list.m_pxHead;
    while(index) { node=node->m_pxNext; --index; }
    return node->m_pxObject;
}

// Level name at an index of the list, or 0.
inline Asura_String *MenuLevelNameAt(const Asura_List<Asura_String> &list,int index)
{
    if(index<0 || index>=list.m_iNumEntries) return 0;
    Asura_List_Node<Asura_String> *node=list.m_pxHead;
    while(index) { node=node->m_pxNext; --index; }
    return node->m_pxObject;
}

inline void MenuClearUnlockedMovies()
{
    Asura_List_Node<Simp_Movie_Item> *node=g_xMoviesUnlocked.m_pxHead;
    while(node) {
        Asura_List_Node<Simp_Movie_Item> *old=node;
        node=node->m_pxNext;
        if(!g_xMoviesUnlocked.m_pMemReturnFuncPtr) free(old);
        else g_xMoviesUnlocked.m_pMemReturnFuncPtr(old);
    }
    g_xMoviesUnlocked.m_pxHead=0;
    g_xMoviesUnlocked.m_pxTail=0;
    g_xMoviesUnlocked.m_iNumEntries=0;
}

void Simp_Menus::Initialise()
{
    Asura_GUIMenu_System::RegisterExternalMessageCallback(Menu_Callback);
    ClearLocalVariables();
    RegisterConsoleVars();
    Platform_Initialise();
    Platform_GetLevelFiles();
    Simp_Credits_System::Initialise();
}

// Destroys the menus' page, the credits and the level-name list.
void Simp_Menus::Shutdown()
{
    Simp_Credits_System::Shutdown();
    Asura_GUIMenu_System::DestroyMenuPage(0xa3501935, false);    // "Wii_MenuBackground"
    Asura_List_Node<Asura_String> **ppxHead = &g_xLevelNames.m_pxHead;
    Asura_List_Node<Asura_String> *node = *ppxHead;
    while (node) {
        delete node->m_pxObject;
        node = node ? node->m_pxNext : *ppxHead;
    }
    node = g_xLevelNames.m_pxHead;
    while (node) {
        Asura_List_Node<Asura_String> *old = node;
        node = node->m_pxNext;
        if (!g_xLevelNames.m_pMemReturnFuncPtr) free(old);
        else g_xLevelNames.m_pMemReturnFuncPtr(old);
    }
    g_xLevelNames.m_pxHead = 0;
    g_xLevelNames.m_pxTail = 0;
    g_xLevelNames.m_iNumEntries = 0;
}

// Per-frame update of every menu system: backgrounds, profiles + memory-card ops, episode / Wii moment select,
// interior select, trophies, Moh map, video options, cliches, movies, credits, cheat sequences.
void Simp_Menus::Update()
{
    Platform_Update();
    UpdateBackgrounds();
    Profile_UpdateMemCardOps();
    if (s_pxPlayingCutscene) {
        s_pxPlayingCutscene->UpdatePlayingFlag();
        if (!s_pxPlayingCutscene->m_uPlaying) s_pxPlayingCutscene = 0;
    }
    Profile_UpdateEditing();
    Profile_UpdateInfo();
    Platform_Profile_ProcessStartupCheck_Early();
    Platform_Profile_ProcessStartupCheck_Late();
    Profile_WaitForStartupProfileFinishSave();
    UpdateEpisodeSelect();
    if (Asura_GUIMenu_System::IsMenuPageHashActive(0x5026cf87)) {    // "WII_Int"
        s_bInteriorLocked = !s_bInteriorUnlocked[s_eInteriorType];
        if (s_fIntSelCountdown < 0.0f) {
            if ((Asura_GUIMenu_System::s_uButtonInput & 0x10) && !s_bInteriorLocked) s_bInteriorSelected = true;
        } else {
            s_fIntSelCountdown -= Asura_Timers::s_fFrameTime;
        }
    } else {
        s_fIntSelCountdown = 1.0f;
    }
    UpdateQuitBox();
    Trophy_Update();
    UpdateWiiMomentSelect();
    MOH_MapUpdate();
    Options_UpdateVideo();
    Cliche_Update();
    Movies_Update();
    if (s_bCreditsRolling) Simp_Credits_System::Update();
    if (Asura_GUIMenu_System::IsMenuPageHashActive(0x86d765bb)) {    // "Extras_Menu"
        UpdateCheatSequences();
    } else {
        s_iCurCheatSequence = -1;
        s_iCurCheatSequenceStage = 0;
        s_fLastSequenceStageTimestamp = 0.0f;
    }
}

void Simp_Menus::Start()
{
    if(s_bIsBootSequence) {
        s_bIsBootSequence=false;
        Asura_GUIMenu_System::OpenMenuPage(58743077u,false,false);
    } else if(Asura_GUIMenu_System::OpenMenuPage(3698351616u,true,true)==true) {
        Asura_GUIMenu_System::OpenMenuPage(2739935541u,false,false);
    }
}

bool Simp_Menus::OpenMainMenu()
{
    if(Asura_GUIMenu_System::OpenMenuPage(3698351616u,true,true)==true)
        Asura_GUIMenu_System::OpenMenuPage(2739935541u,false,false);
    return true;
}

// Pause for the controller that pressed it. Player 1 always; player 2 only while mapping 23 is up with two local
// players. Opens the pause pages, takes that controller's map, sets hub pause (level isn't an episode file) and
// whether Exit is offered.
bool Simp_Menus::BeginPauseSequence(unsigned int uController)
{
    bool bResult=false;
    bool bPause=false;
    Asura_Sound_System::PauseAll();
    Asura_Phonon_System::s_bDisablePhonons=true;
    Asura_MetaMusic_System::Pause(true);
    s_bPauseMenuOn=true;
    Asura_GUIMenu_System::CloseMenuPage(0xfb365875u);   // "Gen_TTD"
    Asura_GUIMenu_System::CloseMenuPage(0x7021ae8u);
    s_bPausedWhileCheckpointScreenOn=false;
    if(Asura_GUIMenu_System::IsMenuPageHashActive(0x433ab237u)) {
        Asura_GUIMenu_System::CloseMenuPage(0x433ab237u);
        s_bPausedWhileCheckpointScreenOn=true;
    }
    const Asura_Sound_Event *pxEvent=Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x81a48aeu,false);
    if(pxEvent) Asura_Sound_Event_System::PlayEvent(pxEvent,0,0,1.0f);
    s_bCanDropOut=Simp_Game_Core::CanPlayer2DropOut();
    Simp_Player *pxPlayer=0;
    for(Asura_Hashed_List_ConstIt<Simp_Player> it(&Simp_Player::s_xList);!it.Done();it.Next()) {
        const Simp_Player *pxCurrent=it.GetCurrent();
        if(uController==pxCurrent->GetLocalPlayerIndex()) {
            pxPlayer=(Simp_Player *)pxCurrent;
            break;
        }
    }
    s_bIsPlayer2Pause=pxPlayer->GetLocalPlayerIndex()!=0;
    switch(s_bIsPlayer2Pause) {
    case false:
        bPause=true;
        break;
    case true:
        if(!pxPlayer->IsMappingActive(Simp_Player::MAPPING_DROP_IN) && Simp_Settings::s_uNumberOfLocalPlayers>=2) bPause=true;
        break;
    }
    if(!bPause) return false;
    MenuSetTitleAndCallout(SIMP_MENU_TITLE_MAX);
    Asura_GUIMenu_System::OpenMenuPage(0xa3501935u,false,false);   // "Wii_MenuBackground"
    if(Asura_GUIMenu_System::OpenMenuPage(0x1844a09du,true,true)==true) {   // "Wii_PauseMenu_T2M"
        s_iControlMapIndexEnteringPause=Asura_GUIMenu_System::s_uControlMapIndexInUse;
        Asura_GUIMenu_System::SetControlMapIndexToUse(uController);
        bResult=true;
        Simp_ThoughtBubble::s_bHidden=true;
        if(Simp_Settings::IsWiiMoment()) {
            bool bExit=false;
            s_bIsHubPause=false;
            const char *pcPending=Simp_Settings::s_szPendingLevelName;
            if(pcPending && pcPending[0]) bExit=true;
            s_bIsExitEnabled=bExit;
            if(s_bIsPlayer2Pause) s_bIsExitEnabled=false;
        }
        else {
            s_bIsHubPause=false;
            bool bEpisode=false;
            const char *pcLevel=Simp_Settings::s_acLevelName;
            if(pcLevel && pcLevel[0]) {
                Asura_String xLevel(pcLevel);
                Asura_StringUtil::MakeUppercase(xLevel.Buffer);
                for(unsigned int i=0;i<g_uNumEpFileNames;i++) {
                    if(Asura_StringUtil::Contains(xLevel.Buffer,g_apcEpFileNames[i],0)) {
                        bEpisode=true;
                        break;
                    }
                }
                if(!bEpisode) s_bIsHubPause=true;
            }
            if(s_bIsPlayer2Pause && !s_bCanDropOut) s_bIsExitEnabled=false;
            else s_bIsExitEnabled=true;
        }
    }
    return bResult;
}

void Simp_Menus::ShutdownPauseMenu()
{
    s_bPauseMenuOn=false;
    Asura_GUIMenu_System::CloseMenuPage(407150749u);
    Asura_GUIMenu_System::CloseMenuPage(4247581192u);
    Asura_GUIMenu_System::CloseMenuPage(407144029u);
    Asura_GUIMenu_System::CloseMenuPage(2739935541u);
}

bool Simp_Menus::IsPauseMenuOpen()
{
    return Asura_GUIMenu_System::IsMenuPageHashActive(4247581192u);
}

bool Simp_Menus::OpenObjectivesMenu(unsigned int controlMap)
{
    bool result=false;
    if(Asura_GUIMenu_System::OpenMenuPage(4214642805u,true,true)==true) {
        s_bEpisodeFinished=false;
        Asura_GUIMenu_Menu_Page *first=Asura_GUIMenu_System::FindMenuPageByID(4214642805u);
        Asura_GUIMenu_Menu_Page *second=Asura_GUIMenu_System::FindMenuPageByID(117578472u);
        for(unsigned int i=0;i<10;++i) {
            g_axTDDLineID[i].active=false;
            Asura_GUIMenu_Element_Text *text=0;
            if(i<5 && first) text=(Asura_GUIMenu_Element_Text *)first->FindContainerItemByID(g_axTDDLineID[i].id);
            else if(second) text=(Asura_GUIMenu_Element_Text *)second->FindContainerItemByID(g_axTDDLineID[i].id);
            if(text) {
                text->m_uTextPageHash=0;
                text->SetTextID(0);
            }
        }
        Asura_GUIMenu_System::SetControlMapIndexToUse(controlMap);
        Simp_Player_HUD::ObjectiveScreenOpened();
        first->Update(0.05f);
        second->Update(0.05f);
        result=true;
    }
    return result;
}

bool Simp_Menus::ConsoleCmd_OpenMoHMapMenu(bool help)
{
    if(help) Asura_CommandConsole::Printf("exits this menu and continues the game");
    else if(!Asura_GUIMenu_System::IsMenuPageHashActive(1719908330u))
        Asura_GUIMenu_System::OpenMenuPage(1719908330u,true,true);
    return true;
}

void Simp_Menus::UpdateMoHMapAvailable()
{
    if(Asura_GUIMenu_System::FindMenuPageByID(1719908330u)) {
        if(s_bMoHMapAllowed==true && !s_bMoHMapAvailable)
            Asura_GUIMenu_System::OpenMenuPage(1719908330u,true,false);
        s_bMoHMapAvailable=s_bMoHMapAllowed;
    } else s_bMoHMapAvailable=false;
}

void Simp_Menus::OpenTrophyRoomMenu(Simp_Menu_Character character,unsigned int controlMap)
{
    if(!Asura_GUIMenu_System::IsMenuPageHashActive(3657776243u)) {
        Asura_GUIMenu_System::SetControlMapIndexToUse(controlMap);
        s_eTrophyCharacter=character;
        Asura_GUIMenu_System::OpenMenuPage(3657776243u,true,true);
        Asura_GUIMenu_System::s_bShouldUpdateControls=false;
    }
}

void Simp_Menus::LoadEpisodeCompleteMenus()
{
    char path[256];
    if(!Asura_GUIMenu_System::DoesMenuPageExist(3646893821u)) {
        Asura_PrintfToBfr(path,"GUIMenu\\epi_comp.guiBE",~0u,true);
        Asura_ChunkLoading_System::LoadAsuraFile(path,0);
    }
}

// Opens the episode-complete page. Type 1002 is the text element's type.
bool Simp_Menus::OpenEpisodeCompleteMenu()
{
    wchar_t wszBuffer[16];
    s_bLevelComplete = true;
    s_bPauseMenuOn = false;
    Asura_GUIMenu_System::CloseMenuPage(4247581192u);
    Asura_GUIMenu_System::CloseMenuPage(407150749u);
    Asura_GUIMenu_System::CloseMenuPage(407144029u);
    Asura_GUIMenu_System::CloseMenuPage(2739935541u);
    Asura_GUIMenu_Menu_Page *pxPage = Asura_GUIMenu_System::FindMenuPageByID(0xd95f2efdu);   // "Episode_Complete"
    if (pxPage) {
        Simp_PlayerProfile *xProfile = Simp_Settings::GetPlayerProfile(0);
        Asura_GUIMenu_Root *pxRootItem;
        pxRootItem = pxPage->FindContainerItemByID(0x8b55dc84u);
        if (pxRootItem && pxRootItem->GetType() == Asura_GUIMenu_Root::ASURA_GUIMENU_TYPEID_ELEMENT_TEXT) {
            GetLocalisedTime(wszBuffer, 16, xProfile->GetLevelActualTime(), (Simp_Menu_Localised_Time_Format)0, true);
            static_cast<Asura_GUIMenu_Element_Text *>(pxRootItem)->SetText(wszBuffer);
        }
        pxRootItem = pxPage->FindContainerItemByID(0xb55815c0u);
        if (pxRootItem && pxRootItem->GetType() == Asura_GUIMenu_Root::ASURA_GUIMENU_TYPEID_ELEMENT_TEXT) {
            GetLocalisedTime(wszBuffer, 16, xProfile->GetLevelTargetTime(), (Simp_Menu_Localised_Time_Format)0, true);
            static_cast<Asura_GUIMenu_Element_Text *>(pxRootItem)->SetText(wszBuffer);
        }
        pxRootItem = pxPage->FindContainerItemByID(0xd1e7c18du);
        if (pxRootItem && pxRootItem->GetType() == Asura_GUIMenu_Root::ASURA_GUIMENU_TYPEID_ELEMENT_TEXT) {
            GetLocalisedTime(wszBuffer, 16, xProfile->GetLevelBestTime(), (Simp_Menu_Localised_Time_Format)0, true);
            static_cast<Asura_GUIMenu_Element_Text *>(pxRootItem)->SetText(wszBuffer);
        }
        int iDeaths = Simp_Game_Core::s_uNumDeaths;
        int iLeastDeaths = xProfile->GetLeastDeaths();
        if (iDeaths < iLeastDeaths || iLeastDeaths == -1) xProfile->SetLeastDeaths(iDeaths);
        float fSeconds = xProfile->GetLevelTargetTime();
        s_bTimeTrophy = xProfile->GetLevelBestTime() < fSeconds;
        pxPage->Update(0.01f);
    }
    s_bDisplayHomer = Simp_HUD_System::GetCharacterHUD(0x800a) != 0;
    s_bDisplayMarge = Simp_HUD_System::GetCharacterHUD(0x800d) != 0;
    s_bDisplayBart = Simp_HUD_System::GetCharacterHUD(0x8009) != 0;
    s_bDisplayLisa = Simp_HUD_System::GetCharacterHUD(0x800b) != 0;
    s_bEpisodeFinished = true;
    Asura_GUIMenu_System::SetControlMapIndexToUse(0);
    return Asura_GUIMenu_System::OpenMenuPage(0xd95f2efdu, true, true);   // "Episode_Complete"
}

// Writes a time as minutes, seconds and hundredths with the language's separators.
unsigned int Simp_Menus::GetLocalisedTime(wchar_t *pwszBuffer, unsigned int uSize, float fSeconds,
                                          Simp_Menu_Localised_Time_Format eFormat, bool bClamp)
{
    int iMinutes = (int)fSeconds / 60;
    int iSeconds, iHundredths;
    if (iMinutes >= 60 && bClamp) {
        iMinutes = 59;
        iSeconds = 59;
        iHundredths = 99;
    } else {
        iSeconds = (int)fSeconds % 60;
        iHundredths = (int)(100.0f * fSeconds) % 100;
    }
    const wchar_t *pwszMinutes = L":";
    const wchar_t *pwszSeconds = L".";
    const wchar_t *pwszHundredths = L"";
    switch (Asura_LocalisedText::GetCurrentLanguage()) {
    case ASURA_LT_L_GERMAN:
        pwszSeconds = L",";
        break;
    case ASURA_LT_L_SPANISH:
        pwszSeconds = L":";
        break;
    case ASURA_LT_L_FRENCH:
        pwszHundredths = L"0";
        break;
    case ASURA_LT_L_DANISH:
        pwszMinutes = L".";
        pwszSeconds = L",";
        pwszHundredths = L"0";
        break;
    case ASURA_LT_L_NORWEGIAN:
        pwszMinutes = L".";
        pwszSeconds = L",";
        pwszHundredths = L"0";
        break;
    case ASURA_LT_L_FINNISH:
        pwszMinutes = L".";
        pwszSeconds = L",";
        break;
    }
    unsigned int uResult;
    switch (eFormat) {
    default:
        uResult = Asura_PrintfToBfr(pwszBuffer, L"%.2d%s%.2d%s%.2d%s", uSize, true, iMinutes, pwszMinutes, iSeconds, pwszSeconds,
                                    iHundredths, pwszHundredths);
        break;
    case 1:
        uResult = Asura_PrintfToBfr(pwszBuffer, L"%.2d%s%.2d%s", uSize, true, iSeconds, pwszSeconds, iHundredths, pwszHundredths);
        break;
    case 2:
        uResult = Asura_PrintfToBfr(pwszBuffer, L"%.2d%s%.2d", uSize, true, iMinutes, pwszMinutes, iSeconds);
        break;
    }
    return uResult;
}

bool Simp_Menus::ConsoleCmd_ExitEpisodeComplete(bool help)
{
    if(help) Asura_CommandConsole::Printf("exits this menu and continues the game");
    return true;
}

bool Simp_Menus::ConsoleCmd_ExitEpisodeCompleteSeq(bool help)
{
    if(help) Asura_CommandConsole::Printf("will continue the game to the next stage");
    else if(!Simp_Game_Core::s_bIsLevelFailed) {
        if(!Asura_GUIMenu_System::GetMenuPageByID(2470242648u)) {
            Simp_LoadAndSave::DoSave(true,false,false);
            Simp_LoadAndSave::DoMemCardAutosave();
            if(!s_bCreditsRolling) Simp_Game_Core::s_bRequestContinue=true;
        } else if(s_bLevelComplete) {
            s_bLevelComplete=false;
            s_bCreditsFrontend=false;
            Asura_GUIMenu_System::OpenMenuPage(1028633754u,true,true);
        }
    } else Simp_Game_Core::RequestCheckpointLoad();
    return true;
}

bool Simp_Menus::ConsoleCmd_ExitEpisodeFailed(bool help)
{
    if(help) Asura_CommandConsole::Printf("exits this menu and continues the game");
    else Simp_Game_Core::RequestCheckpointLoad();
    return true;
}

void Simp_Menus::LoadWiiMomentMenus()
{
    if(!Asura_GUIMenu_System::DoesMenuPageExist(3082624694u) ||
       !Asura_GUIMenu_System::DoesMenuPageExist(297181021u) ||
       !Asura_GUIMenu_System::DoesMenuPageExist(580794598u))
        Asura_ChunkLoading_System::LoadAsuraFile("GUIMenu\\WiiMoments.guiBE",0);
}

bool Simp_Menus::OpenWiiMomentGameOverMenu()
{
    unsigned int page=3082624694u;
    if(Simp_Settings::s_eGameType==7) page=297181021u;
    Asura_GUIMenu_System::SetControlMapIndexToUse(0);
    return Asura_GUIMenu_System::OpenMenuPage(page,true,true);
}

bool Simp_Menus::ConsoleCmd_WiiMomentReplay(bool help)
{
    if(help) Asura_CommandConsole::Printf("replay Wii moment game");
    else {
        Asura_GUIMenu_System::CloseMenuPage(3082624694u);
        Simp_Game_Core::s_bRequestRestart=true;
    }
    return true;
}

bool Simp_Menus::ConsoleCmd_WiiMomentGameOverQuit(bool help)
{
    if(help) Asura_CommandConsole::Printf("quit Wii moment game");
    else {
        Asura_GUIMenu_System::CloseMenuPage(3082624694u);
        Simp_Settings::s_eGameType=SIMP_GAMETYPE_NORMAL;
        if(Simp_Settings::s_szPendingLevelName[0])
            Simp_Core::RequestState(SIMP_GAMESTATE_TRANSITION);
        else {
            Simp_PlayerProfileLoadAndSave::s_eResult=SIMP_LOADSAVE_INACTIVE;
            Simp_Game_Core::s_bRequestExit=true;
            Simp_Settings::SetNumberOfLocalPlayers(1);
        }
    }
    return true;
}

bool Simp_Menus::OpenWiiMomentNextPlayerMenu()
{
    Asura_GUIMenu_System::SetControlMapIndexToUse(1);
    return Asura_GUIMenu_System::OpenMenuPage(580794598u,true,true);
}

bool Simp_Menus::ConsoleCmd_WiiMomentNextPlayer(bool help)
{
    if(help) Asura_CommandConsole::Printf("next player");
    else {
        Asura_GUIMenu_System::SetControlMapIndexToUse(0);
        Asura_GUIMenu_System::CloseMenuPage(580794598u);
        Simp_Game_Core::RequestCheckpointLoad();
    }
    return true;
}

bool Simp_Menus::IsWiiMomentMenuOpen()
{
    bool result=false;
    if(Asura_GUIMenu_System::IsMenuPageHashActive(580794598u) ||
       Asura_GUIMenu_System::IsMenuPageHashActive(3082624694u) ||
       Asura_GUIMenu_System::IsMenuPageHashActive(297181021u) ||
       (Asura_GUIMenu_System::IsMenuPageHashActive(1777124687u) && s_eQuitType==4))
        result=true;
    return result;
}

// The pending level name's fourth character picks the Wii moment prompt. The completed level then unlocks its Wii
// moment levels in player 0's profile.
void Simp_Menus::StartWiiMomentDialog()
{
    unsigned int uPrompt = 0;
    const char *pcPending = Simp_Settings::s_szPendingLevelName;
    if (pcPending && strlen(pcPending) >= 4) {
        switch (pcPending[3]) {
        case 'b':
            uPrompt = Asura_GetHashID("wii_MENU_WM_PLAY_BW");
            break;
        case 'h':
            uPrompt = Asura_GetHashID("wii_MENU_WM_PLAY_HB");
            break;
        case 's':
            uPrompt = Asura_GetHashID("wii_MENU_WM_PLAY_BN");
            break;
        }
    }
    if (uPrompt) {
        StartQuitDialog(uPrompt, (Simp_QuitBox_Type)4, 0x1cbd7u);
        const char *pcLevel = Simp_Settings::s_acLevelName;
        if (pcLevel) {
            Simp_PlayerProfile *pxProfile = Simp_Settings::GetPlayerProfile(0);
            switch (Simp_Episode_Descriptions::GetEpisodeNumber(pcLevel)) {
            case 0:
                pxProfile->UnlockWiiMomentLevel(3);
                pxProfile->UnlockWiiMomentLevel(7);
                break;
            case 2:
                pxProfile->UnlockWiiMomentLevel(4);
                pxProfile->UnlockWiiMomentLevel(8);
                break;
            case 7:
            case 8:
                pxProfile->UnlockWiiMomentLevel(5);
                pxProfile->UnlockWiiMomentLevel(9);
                break;
            case 12:
                pxProfile->UnlockWiiMomentLevel(0);
                pxProfile->UnlockWiiMomentLevel(1);
                pxProfile->UnlockWiiMomentLevel(2);
                break;
            case 15:
                pxProfile->UnlockWiiMomentLevel(6);
                pxProfile->UnlockWiiMomentLevel(10);
                break;
            }
        }
    }
}

// Opens a Wii moment menu from the console.
bool Simp_Menus::ConsoleCmd_WiiMomentOpenMenu(unsigned int menu,bool query,bool help)
{
    if(query || help) {
        Asura_CommandConsole::Printf("Initialised the wii moment select menu data and title.");
        return true;
    }
    int previous=s_eWiiMomentMenu;
    s_eTitleType=SIMP_MENU_TITLE_NONE;
    s_eWiiMomentMenu=menu;
    s_bEpisodeSelected=false;
    switch(previous) {
    case 1: s_bWiiMomentQuickDraw=s_iWiiMomentSelection==1; break;
    case 2: {
        s_eWiiMomentLevel=0;
        if((unsigned int)(s_iWiiMomentSelection-1)<=2)
            s_eWiiMomentLevel=s_iWiiMomentSelection-1;
        break;
    }
    case 3: {
        int base=s_bWiiMomentQuickDraw ? 3 : 7;
        s_eWiiMomentLevel=base;
        if((unsigned int)(s_iWiiMomentSelection-1)<=3)
            s_eWiiMomentLevel=s_iWiiMomentSelection+base-1;
        break;
    }
    }
    switch((int)menu) {
    case 0:
        s_iWiiMomentSelection=1;
        if((unsigned int)(Simp_Settings::s_eGameType-5)<=3) Simp_Settings::s_eGameType=SIMP_GAMETYPE_NORMAL;
        if(previous==-1) {
            s_eWiiMomentLevel=-1;
            s_bWiiMomentQuickDraw=true;
        } else if((unsigned int)s_eWiiMomentLevel<=2) s_iWiiMomentSelection=2;
        break;
    case 1: {
        int selection=2;
        if(s_bWiiMomentQuickDraw) selection=1;
        s_iWiiMomentSelection=selection;
        break;
    }
    case 2:
        s_iWiiMomentSelection=1;
        if((unsigned int)s_eWiiMomentLevel<=2) s_iWiiMomentSelection=s_eWiiMomentLevel+1;
        Simp_Settings::s_eGameType=SIMP_GAMETYPE_WIIMOMENT_BARTWINGS;
        break;
    case 3:
        s_iWiiMomentSelection=1;
        if((unsigned int)(s_eWiiMomentLevel-3)<=3)
            s_iWiiMomentSelection=s_eWiiMomentLevel-2;
        else if((unsigned int)(s_eWiiMomentLevel-7)<=3)
            s_iWiiMomentSelection=s_eWiiMomentLevel-6;
        Simp_Settings::s_eGameType=SIMP_GAMETYPE_WIIMOMENT_SUPERFOOD;
        break;
    case 4: s_iWiiMomentSelection=1; break;
    }
    if(Asura_GUIMenu_System::IsMenuPageHashActive(2739935541u)) {
        if(s_eWiiMomentMenu==1) {
            if(Asura_GUIMenu_System::DoesMenuPageExist(1991524384u)) {
                Asura_GUIMenu_System::CloseMenuPage(2739935541u);
                Asura_GUIMenu_System::OpenMenuPage(1991524384u,false,false);
            }
        } else if(s_eWiiMomentMenu==2 && Asura_GUIMenu_System::DoesMenuPageExist(1691684087u)) {
            Asura_GUIMenu_System::CloseMenuPage(2739935541u);
            Asura_GUIMenu_System::OpenMenuPage(1691684087u,false,false);
        }
    } else if(s_eWiiMomentMenu==0) {
        if(previous==1) {
            if(Asura_GUIMenu_System::IsMenuPageHashActive(1991524384u)) {
                Asura_GUIMenu_System::CloseMenuPage(1991524384u);
                Asura_GUIMenu_System::OpenMenuPage(2739935541u,false,false);
            }
        } else if(previous==2 && Asura_GUIMenu_System::IsMenuPageHashActive(1691684087u)) {
            Asura_GUIMenu_System::CloseMenuPage(1691684087u);
            Asura_GUIMenu_System::OpenMenuPage(2739935541u,false,false);
        }
    }
    return true;
}

// Closes a Wii moment menu from the console.
bool Simp_Menus::ConsoleCmd_WiiMomentCloseMenu(unsigned int menu, bool query, bool help)
{
    if (query || help) {
        Asura_CommandConsole::Printf("choose Wii moment selection");
        return true;
    }
    if ((int)menu == 4 && s_bEpisodeSelected) {
        s_eWiiMomentMenu = -1;
        if (s_pxPlayingCutscene) {
            Asura_Message *pxMessage = Asura_Network::CreateMessage(ASURA_MSG_DEACTIVATE, 0, 0, 0);
            if (pxMessage) {
                pxMessage->To = s_pxPlayingCutscene->Guid;
                pxMessage->From = Asura_Network::GetClientID();
                Asura_Network::Send(pxMessage, true, true);
                s_pxPlayingCutscene = 0;
            }
        }
        const char *pcLevel;
        switch (s_eWiiMomentLevel) {
        case 0: pcLevel = "wm_bw1"; break;
        case 1: pcLevel = "wm_bw2"; break;
        case 2: pcLevel = "wm_bw3"; break;
        case 3: pcLevel = "wm_sf_choc_qd"; break;
        case 4: pcLevel = "wm_sf_80b_qd"; break;
        case 5: pcLevel = "wm_sf_shad_qd"; break;
        case 6: pcLevel = "wm_sf_mtp_qd"; break;
        case 7: pcLevel = "wm_sf_choc_sbs"; break;
        case 8: pcLevel = "wm_sf_80b_sbs"; break;
        case 9: pcLevel = "wm_sf_shad_sbs"; break;
        case 10: pcLevel = "wm_sf_mtp_sbs"; break;
        default: pcLevel = 0; break;
        }
        if (pcLevel) {
            char acBuffer[256];
            Asura_PrintfToBfr(acBuffer, "envs\\%s.%s", 256, true, pcLevel, Platform_GetLevelExtension());
            Asura_PrintfToBfr(s_acStartLevelName, "%s", 64, true, acBuffer);
        }
        Simp_Settings::SetLevelName(s_acStartLevelName);
        Simp_Core::RequestState(SIMP_GAMESTATE_MENU_LOAD_LEVEL_REQUEST);
    }
    if (s_eWiiMomentMenu == (int)menu) s_eWiiMomentMenu = -1;
    s_bEpisodeSelected = false;
    return true;
}

// The level file of a Wii moment level.
const char *Simp_Menus::GetWiiMomentLevelName(Simp_WiiMoment_Level eLevel)
{
    switch (eLevel) {
    case 0: return "wm_bw1";
    case 1: return "wm_bw2";
    case 2: return "wm_bw3";
    case 3: return "wm_sf_choc_qd";
    case 4: return "wm_sf_80b_qd";
    case 5: return "wm_sf_shad_qd";
    case 6: return "wm_sf_mtp_qd";
    case 7: return "wm_sf_choc_sbs";
    case 8: return "wm_sf_80b_sbs";
    case 9: return "wm_sf_shad_sbs";
    case 10: return "wm_sf_mtp_sbs";
    default: return 0;
    }
}

bool Simp_Menus::ConsoleCmd_WiiMomentSetNumPlayers(unsigned int players,bool query,bool help)
{
    if(query || help) {
        Asura_CommandConsole::Printf("set Wii moment number of players");
        return true;
    }
    else {
        if(players>2) players=2;
        if(players>Asura_Input::GetNumConnectedControllers())
            Asura_GUIMenu_System::OpenMenuPage(2558867221u,true,true);
        else {
            Simp_Settings::SetNumberOfLocalPlayers(players);
            Asura_GUIMenu_System::CloseMenuPage(Asura_GUIMenu_System::GetFocusedMenuByID());
        }
    }
    return true;
}

int Simp_Menus::GetLevelNumberFromFileName(const char *pszLevelName)
{
    int result=16;
    int index=FindEpisodeIndexFromName(pszLevelName);
    if(index!=-1) result=g_axEpisodes[index].eType;
    return result;
}

// "envs\<episode file>.<platform extension>" for an episode number clamped to 0..16.
void Simp_Menus::GetLevelFilenameFromNumber(int iNumber, Asura_String &xFilename)
{
    int iEpisode=Asura_Maths::ClampToRange<int>(iNumber,0,16);
    xFilename="envs\\";
    xFilename+=g_axEpisodes[iEpisode].pcFileName;
    xFilename+=".";
    xFilename+=Platform_GetLevelExtension();
}

// Finds an episode by name. Short level codes get widened to the episode's file-name form first (02_BMB ->
// 02_BMBA ...), then the episode table is searched by substring.
int Simp_Menus::FindEpisodeIndexFromName(const char *pcName)
{
    Asura_String xName(pcName);
    Asura_StringUtil::MakeUppercase(xName.Buffer);
    if (Asura_StringUtil::Contains(xName.Buffer, "02_BMB", 0)) xName = "02_BMBA";
    else if (Asura_StringUtil::Contains(xName.Buffer, "05_MOB", 0)) xName = "05_MOBA";
    else if (Asura_StringUtil::Contains(xName.Buffer, "06_CCPE", 0)) xName = "06_CCPEA";
    else if (Asura_StringUtil::Contains(xName.Buffer, "07_DOD", 0)) xName = "07_DODA";
    else if (Asura_StringUtil::Contains(xName.Buffer, "09_DSSS", 0)) xName = "09_DSSSA";
    else if (Asura_StringUtil::Contains(xName.Buffer, "11_NEVQ", 0)) xName = "11_NEVQA";
    else if (Asura_StringUtil::Contains(xName.Buffer, "13_MOH", 0)) xName = "13_MOHA";
    else if (Asura_StringUtil::Contains(xName.Buffer, "14_BSH", 0)) xName = "14_BSHA";
    else if (Asura_StringUtil::Contains(xName.Buffer, "15_RWC", 0)) xName = "15_RWCA";
    else if (Asura_StringUtil::Contains(xName.Buffer, "16_MTP", 0)) xName = "16_MTPA";
    for (unsigned int i = 0; i < g_uNumEpisodes; i++) {
        if (Asura_StringUtil::Contains(xName.Buffer, g_axEpisodes[i].pcFileName, 0)) return i;
    }
    return -1;
}

// Registers the menus' console variables.
void Simp_Menus::RegisterConsoleVars()
{
    wchar_t awcLineName[16];
    wchar_t awcFlagName[32];
    wchar_t awcClicheName[32];
    Asura_CommandConsole::AddVar(L"Menu.DevMode", &s_bDevMode, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.Platform", (unsigned int *)&s_ePlatform, 0, 3, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.PopulateLevelList", ConsoleCmd_PopulateLevelList, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.SelectEpisode", ConsoleCmd_SelectEpisode, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.PlayFMV", ConsoleCmd_PlayFMV, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.ContinueGame", ConsoleCmd_ContinueGame, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.LoadSelectedEpisode", ConsoleCmd_LoadSelectedEpisode, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.LoadNamedEpisode", ConsoleCmd_LoadNamedEpisode, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.CalloutType", (unsigned int *)&s_eCalloutDisplay, 0, 10, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.Start.DeInit", ConsoleCmd_DeInitStartMenu, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.Main.Init", ConsoleCmd_InitMainMenu, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.StartMainMenu", ConsoleCmd_DivertToMainMenu, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.CloseBackground", ConsoleCmd_CloseBackground, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.OpenMainMenu", ConsoleCmd_OpenMainMenu, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.StartPSPNameEntry", ConsoleCmd_StartPSPNameEntry, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.OpenIntMenu", ConsoleCmd_OpenInteriorsMenu, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.OpenClicheMenu", ConsoleCmd_OpenClicheMenu, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.OpenMovieMenu", ConsoleCmd_OpenMoviesMenu, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.OpenStart2MainTrans", ConsoleCmd_Start2MainTransition, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.Pause.IsHub", &s_bIsHubPause, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.Pause.IsPlayer2", &s_bIsPlayer2Pause, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.Pause.Init", ConsoleCmd_InitPauseMenu, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.Pause.CloseMenu", ConsoleCmd_ClosePauseMenu, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.Pause.SaveProfile", ConsoleCmd_SaveFromPauseMenu, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.Pause.ExitGameOrDropOut", ConsoleCmd_ExitOrDropOutFromPauseMenu, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.Pause.ExitEpisode", ConsoleCmd_ExitEpisode, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.Pause.IsExitEnabled", &s_bIsExitEnabled, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.Pause.Open", ConsoleCmd_OpenPauseMenu, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.Pause.DeInitOutro", ConsoleCmd_DeInitClosePauseSequence, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.Episode.Type", (unsigned int *)&s_eEpisodeType, 0, 15, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.Episode.Index", &s_uEpisodeDisplayIndex, 1, 16, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.Episode.IsSel", &s_bEpisodeSelected, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.Episode.IsLocked", &s_bEpisodeLocked, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.Episode.DeathsOn", &s_bEpisodeNoDeaths, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.Episode.TimeOn", &s_bEpisodeTimeBelowPar, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.Episode.Setup", ConsoleCmd_SetupEpisodeSelectMenu, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.Episode.Choose", ConsoleCmd_ChooseEpisode, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.Int.Type", (unsigned int *)&s_eInteriorType, 0, 4, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.Int.IsSel", &s_bInteriorSelected, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.Int.IsLocked", &s_bInteriorLocked, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.Int.Setup", ConsoleCmd_SetupInteriorMenu, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.Int.Choose", ConsoleCmd_ChooseInterior, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.Player2CanDropOut", &s_bCanDropOut, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.EpisodeComplete.DisplayHomer", &s_bDisplayHomer, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.EpisodeComplete.DisplayMarge", &s_bDisplayMarge, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.EpisodeComplete.DisplayBart", &s_bDisplayBart, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.EpisodeComplete.DisplayLisa", &s_bDisplayLisa, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.EpisodeComplete.FinishBad", &s_bEpisodeFinishBad, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.EpisodeComplete.FinishGood", &s_bEpisodeFinishGood, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.EpisodeComplete.TimeTrophy", &s_bTimeTrophy, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.EpisodeComplete.ExitEpisodeComplete", ConsoleCmd_ExitEpisodeComplete, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.EpisodeComplete.Continue", ConsoleCmd_ExitEpisodeCompleteSeq, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.EpisodeComplete.ExitEpisodeFailed", ConsoleCmd_ExitEpisodeFailed, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.CollectibleTotal.LeftPlayer", &s_uCollectibleTotalLeftPlayer, 0, 4, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.CollectibleTotal.RightPlayer", &s_uCollectibleTotalRightPlayer, 0, 4, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.CollectibleTotal.LeftPlayerCollectibleTrophy", &s_bLeftPlayerCollectibleTrophy, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.CollectibleTotal.RightPlayerCollectibleTrophy", &s_bRightPlayerCollectibleTrophy, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.CollectibleTotal.TimeTrophy", &s_bTimeTrophy, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.CollectibleTotal.ClicheTrophy", &s_bClicheTrophy, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.CollectibleTotal.DeathTrophy", &s_bDeathsTrophy, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.CollectibleTotal.LeastDeathsIsSet", &s_bLeastDeathsIsSet, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.CollectibleTotal.EpisodeIsFinished", &s_bEpisodeFinished, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.CollectibleTotal.Setup", ConsoleCmd_InitCollectibleTotals, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.CollectibleTotal.Close", ConsoleCmd_DeInitCollectibleTotals, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.WiiMoment.GameOver.Replay", ConsoleCmd_WiiMomentReplay, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.WiiMoment.GameOver.Quit", ConsoleCmd_WiiMomentGameOverQuit, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.WiiMoment.NextPlayer.Play", ConsoleCmd_WiiMomentNextPlayer, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.WiiMoment.OpenMenu", ConsoleCmd_WiiMomentOpenMenu, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.WiiMoment.CloseMenu", ConsoleCmd_WiiMomentCloseMenu, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.WiiMoment.SetNumPlayers", ConsoleCmd_WiiMomentSetNumPlayers, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.WiiMoment.Selection", &s_iWiiMomentSelection, 1, 100, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.WiiMoment.MenuNumber", &s_eWiiMomentMenu, -1, 10, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"QuitBox.SetResult", ConsoleCmd_SetQuitResult, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.MoH.Open", ConsoleCmd_OpenMoHMapMenu, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.MoH.Avail", &s_bMoHMapAvailable, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.SaveAllowed", &s_bSaveAllowed, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.OpenLevelReplay", ConsoleCmd_OpenEpisodeReplay, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    s_bEpisodeSelected = false;
    Asura_CommandConsole::AddVar(L"Menu.Char.EyeBlink", &s_bCharEyeBlink, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.Title.Index", (unsigned int *)&s_eTitleType, 0, 9, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.SetMenuTitle", ConsoleCmd_SetMenuTitle, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.SetCalloutType", ConsoleCmd_SetCalloutDisplay, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Profile_RegisterConsoleVars();
    Trophy_RegisterConsoleVars();
    // NOTE: each set walks its table with an element pointer beside the shared index, as the build needs.
    unsigned int i = 0;
    Simp_Menu_MoH_FlagInfo *pxFlag = s_axMohFlagData;
    for (; i < 20; i++, pxFlag++) {
        Asura_PrintfToBfr(awcFlagName, L"Map.Flag_%d", 32, true, i);
        Asura_CommandConsole::AddVar(awcFlagName, &pxFlag->bVisible, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    }
    Asura_CommandConsole::AddVar(L"Map.FlagsGot", &s_iCollectedFlagCount, 0, 20, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Map.Init", ConsoleCmd_InitMoHMapScreen, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Map.DeInit", ConsoleCmd_DeInitMoHMapScreen, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"TDD.Init", ConsoleCmd_InitTTDScreen, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"TDD.OpenPage2", ConsoleCmd_OpenTTDScreen2, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    i = 0;
    MenuObjectiveLine *pxLine = g_axTDDLineID;
    for (; i < 10; i++, pxLine++) {
        Asura_PrintfToBfr(awcLineName, L"TDD.Line%d", 16, true, i);
        Asura_CommandConsole::AddVar(awcLineName, &pxLine->active, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    }
    Asura_CommandConsole::AddVar(L"Menu.Int.Moe", &s_bInteriorUnlocked[0], Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.Int.Police", &s_bInteriorUnlocked[1], Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.Int.Kwik", &s_bInteriorUnlocked[2], Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.Int.Krusty", &s_bInteriorUnlocked[3], Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.Int.Church", &s_bInteriorUnlocked[4], Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Options_RegisterConsoleVars();
    i = 0;
    bool *pbCliche = s_abClicheUnlocked;
    for (; i < 31; i++, pbCliche++) {
        Asura_PrintfToBfr(awcClicheName, L"Cliche.Got_%d", 32, true, i + 1);
        Asura_CommandConsole::AddVar(awcClicheName, pbCliche, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    }
    Asura_CommandConsole::AddVar(L"Cliche.Index", &s_iClicheDisplayCurrent, 1, 40, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Cliche.Init", ConsoleCmd_InitClicheScreen, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Cliche.DeInit", ConsoleCmd_DeInitClicheScreen, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Mov.Index", &s_iMoviesDisplayCurrent, 0, 40, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Mov.Init", ConsoleCmd_InitMoviesScreen, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Mov.DeInit", ConsoleCmd_DeInitMoviesScreen, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.RollCredits", ConsoleCmd_RollCredits, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.InitCredits", ConsoleCmd_InitCreditsScreen, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.DeInitCredits", ConsoleCmd_DeInitCreditsScreen, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.RollCreditsFromFrontend", ConsoleCmd_RollCreditsFrontend, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.CreditsRunning", &s_bCreditsRolling, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.BackToCheckpoint", ConsoleCmd_ResetToLastCheckpoint, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.ExitAllStatMenus", ConsoleCmd_ExitAllStatMenus, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
}

void Simp_Menus::LoadPauseMenu()
{
    char szFilename[256];
    if(!Asura_GUIMenu_System::DoesMenuPageExist(4247581192u)) {
        Asura_PrintfToBfr(szFilename,"GUIMenu\\gamemenu.guiBE",~0u,true);
        Asura_ChunkLoading_System::LoadAsuraFile(szFilename,0);
    }
}

void Simp_Menus::LoadBackgroundLayouts()
{
    char szFilename[256];
    if(!Asura_GUIMenu_System::DoesMenuPageExist(2739935541u)) {
        Asura_PrintfToBfr(szFilename,"GUIMenu\\FRLayout.guiBE",~0u,true);
        Asura_ChunkLoading_System::LoadAsuraFile(szFilename,0);
    }
    InitBackgroundInfo();
}

// Sets up the menu backgrounds. 0xc4c120e8 is Ralph's root object. Scan-line positions round half away from zero.
void Simp_Menus::InitBackgroundInfo()
{
    unsigned int u;
    Asura_GUIMenu_Root *pxRalph = Asura_GUIMenu_System::FindRootObjectByID(0xc4c120e8u);
    if (pxRalph) {
        Asura_Vector_3 xPos = pxRalph->GetLocalPos();
        s_xCharFinalPos.x = xPos.x;
        s_xCharFinalPos.y = xPos.y;
        s_xCharOrgPos.x = xPos.x;
        s_xCharOrgPos.y = 130.0f + xPos.y;
        xPos.x = s_xCharOrgPos.x;
        xPos.y = s_xCharOrgPos.y;
        pxRalph->SetLocalPos(xPos);
    }
    Asura_Vector_3 xPos, xPos2;
    char acBuffer[256];
    unsigned int uHash;
    s_uScanLineCount = 0;
    for (u = 0; u < 12; u++) {
        s_apxScanLines[u] = 0;
        Asura_PrintfToBfr(acBuffer, g_pcScanLineID, 256, true, u);
        uHash = Asura_GetHashID(acBuffer);
        s_apxScanLines[u] = Asura_GUIMenu_System::FindRootObjectByID(uHash);
        if (s_apxScanLines[u]) {
            xPos = s_apxScanLines[u]->GetLocalPos();
            if ((int)(xPos.y > 0.0f ? 0.5f + xPos.y : xPos.y - 0.5f) >= (int)s_uScanLineWrapY)
                s_uScanLineWrapY = (int)(xPos.y > 0.0f ? 0.5f + xPos.y : xPos.y - 0.5f);
            s_uScanLineCount++;
        }
    }
    if (s_apxScanLines[0] && s_apxScanLines[1]) {
        xPos = s_apxScanLines[0]->GetLocalPos();
        xPos2 = s_apxScanLines[1]->GetLocalPos();
        float fDelta = xPos2.y - xPos.y;
        int iDelta = (int)(fDelta > 0.0f ? 0.5f + fDelta : fDelta - 0.5f);
        s_uScanLineWrapY += iDelta;
    }
}

// Updates the episode-select page (0xb74325c7).
void Simp_Menus::UpdateEpisodeSelect()
{
    if (Asura_GUIMenu_System::IsMenuPageHashActive(0xb74325c7u)) {   // "WII_Levels_Menu"
        unsigned int uEpisode = s_uEpisodeDisplayIndex - 1;
        s_eEpisodeType = (Simp_Menu_Episode)uEpisode;
        s_bEpisodeLocked = !Simp_Settings::GetPlayerProfile(0)->IsLevelComplete(uEpisode);
        if (s_eEpisodeType == SIMP_MENU_EPISODE_LOC && Simp_Settings::s_uNumberOfLocalPlayers > 1) s_bEpisodeLocked = true;
        s_eCalloutDisplay = s_bEpisodeLocked == true ? 7 : 1;
        if (s_fEpSelCountdown < 0.0f) {
            if ((Asura_GUIMenu_System::s_uButtonInput & 0x10) && !s_bEpisodeLocked) s_bEpisodeSelected = true;
        } else {
            s_fEpSelCountdown -= Asura_Timers::s_fFrameTime;
        }
        if (s_uLastEpisodeDisplayIndex != s_uEpisodeDisplayIndex) {
            s_uCollectibleTotalLeftPlayer = 0;
            s_uCollectibleTotalRightPlayer = 0;
            if (!s_bEpisodeLocked) {
                s_uCollectibleTotalLeftPlayer = g_axCharsInLevel[s_uEpisodeDisplayIndex - 1].firstCharacter;
                s_uCollectibleTotalRightPlayer = g_axCharsInLevel[s_uEpisodeDisplayIndex - 1].secondCharacter;
            }
            unsigned int uClichesFound = Simp_Player_HUD::GetNumberOfClichesFound(s_uEpisodeDisplayIndex - 1);
            unsigned int uCliches = Simp_Player_HUD::GetNumberOfCliches(s_uEpisodeDisplayIndex - 1);
            s_bClicheTrophy = uClichesFound == uCliches;
            s_bEpisodeNoDeaths = false;
            int iLeastDeaths = Simp_Settings::GetPlayerProfile(0)->GetLeastDeaths(s_eEpisodeType);
            if (iLeastDeaths != -1) s_bEpisodeNoDeaths = iLeastDeaths == 0;
            float fBestTime = Simp_Settings::GetPlayerProfile(0)->GetLevelBestTime(s_eEpisodeType);
            s_bEpisodeTimeBelowPar = fBestTime < Simp_Settings::GetPlayerProfile(0)->GetLevelTargetTime(s_eEpisodeType);
            if (s_uCollectibleTotalLeftPlayer) {
                int iFound = GetNumberOfCollectiblesFoundInLevel(s_uCollectibleTotalLeftPlayer, s_uEpisodeDisplayIndex - 1);
                s_bLeftPlayerCollectibleTrophy =
                    iFound == GetNumberOfCollectiblesInLevel(s_uCollectibleTotalLeftPlayer, s_uEpisodeDisplayIndex - 1);
            }
            if (s_uCollectibleTotalRightPlayer) {
                int iFound = GetNumberOfCollectiblesFoundInLevel(s_uCollectibleTotalRightPlayer, s_uEpisodeDisplayIndex - 1);
                s_bRightPlayerCollectibleTrophy =
                    iFound == GetNumberOfCollectiblesInLevel(s_uCollectibleTotalRightPlayer, s_uEpisodeDisplayIndex - 1);
            }
        }
        s_uLastEpisodeDisplayIndex = s_uEpisodeDisplayIndex;
    } else {
        s_fEpSelCountdown = 1.0f;
    }
}

// Updates the Wii moment select page.
void Simp_Menus::UpdateWiiMomentSelect()
{
    if (!Asura_GUIMenu_System::IsMenuPageHashActive(0xb74325c7u) && s_eWiiMomentMenu != -1) {   // "WII_Levels_Menu"
        unsigned int uMask = 0;
        switch (s_eWiiMomentMenu) {
        case 0:
            if (s_iWiiMomentSelection == 1) uMask = 0x7f8;
            else if (s_iWiiMomentSelection == 2) uMask = 0x7;
            break;
        case 1:
            if (s_iWiiMomentSelection == 1) uMask = 0x78;
            else if (s_iWiiMomentSelection == 2) uMask = 0x780;
            break;
        case 2:
            uMask = 1 << (s_iWiiMomentSelection - 1);
            break;
        case 3: {
            int iBase = 7;
            if (s_bWiiMomentQuickDraw) iBase = 3;
            uMask = 1 << (iBase + s_iWiiMomentSelection - 1);
            break;
        }
        }
        if (uMask == 0) {
            s_bEpisodeLocked = false;
        } else {
            Simp_PlayerProfile *pxProfile = Simp_Settings::GetPlayerProfile(0);
            s_bEpisodeLocked = (uMask & pxProfile->m_uWiiMomentLevels) == 0;
        }
        if ((Asura_GUIMenu_System::s_uButtonInput & 0x10) && !s_bEpisodeLocked) s_bEpisodeSelected = true;
    }
    if (Simp_Settings::IsWiiMoment() && Asura_GUIMenu_System::IsMenuPageHashActive(0xb7bd1eb6u)) {   // "ReplayQuit"
        const char *pcPending = Simp_Settings::s_szPendingLevelName;
        s_bIsExitEnabled = pcPending && *pcPending;
    }
}

// Updates the menu backgrounds; 0xc4c120e8 is Ralph's root object.
void Simp_Menus::UpdateBackgrounds()
{
    unsigned int u;
    Asura_GUIMenu_Root **ppxScanLine;
    Asura_Vector_3 xPos;
    if (!Asura_GUIMenu_System::IsMenuPageHashActive(2739935541u)) return;
    float fDelta = Asura_Timers::s_fFrameTime;
    s_fCharEyeBlinkDelay -= fDelta;
    if (s_fCharEyeBlinkDelay <= 0.0f) {
        s_bCharEyeBlink ^= true;
        s_fCharEyeBlinkDelay = !s_bCharEyeBlink ? Asura_Random::GetFloat(0.05f, 1.5f) : 0.05f;
    }
    switch (s_eCharState) {
    case SIMP_BGCHAR_OFF:
        s_fCharCountdown -= fDelta;
        if (s_fCharCountdown <= 0.0f) s_eCharState = SIMP_BGCHAR_MOVING_ON;
        break;
    case SIMP_BGCHAR_MOVING_ON:
        s_fCharMoveVal += 5.0f * fDelta;
        {
        Asura_GUIMenu_Root *pxRalph = Asura_GUIMenu_System::FindRootObjectByID(0xc4c120e8u);
        if (pxRalph) {
            PositionLinearInterpolate(&xPos, &s_xCharOrgPos, &s_xCharFinalPos, s_fCharMoveVal);
            pxRalph->SetLocalPos(xPos);
        }
        }
        if (s_fCharMoveVal >= 1.0f) {
            s_fCharMoveVal = 1.0f;
            s_eCharState = SIMP_BGCHAR_ON;
            s_fCharCountdown = 4.0f;
        }
        break;
    case SIMP_BGCHAR_ON:
        s_fCharCountdown -= fDelta;
        if (s_fCharCountdown <= 0.0f) s_eCharState = SIMP_BGCHAR_MOVING_OFF;
        break;
    case SIMP_BGCHAR_MOVING_OFF:
        s_fCharMoveVal -= 5.0f * fDelta;
        {
        Asura_GUIMenu_Root *pxRalph = Asura_GUIMenu_System::FindRootObjectByID(0xc4c120e8u);
        if (pxRalph) {
            PositionLinearInterpolate(&xPos, &s_xCharOrgPos, &s_xCharFinalPos, s_fCharMoveVal);
            pxRalph->SetLocalPos(xPos);
        }
        }
        if (s_fCharMoveVal <= 0.0f) {
            s_fCharMoveVal = 0.0f;
            s_eCharState = SIMP_BGCHAR_OFF;
            s_fCharCountdown = Asura_Random::GetFloat(5.0f, 20.0f);
        }
        break;
    }
    float fFrameTime = Asura_Timers::s_fFrameTime;
    ppxScanLine = s_apxScanLines;
    for (u = 0; u < s_uScanLineCount; ppxScanLine++, u++) {
        if (*ppxScanLine) {
            Asura_Vector_3 xLinePos = (*ppxScanLine)->GetLocalPos();
            Asura_Vector_3 xNewPos = xLinePos;
            xNewPos.y -= 10.0f * fFrameTime;
            if (xNewPos.y < 0.0f) xNewPos.y = xNewPos.y + (float)s_uScanLineWrapY;
            (*ppxScanLine)->SetLocalPos(&xNewPos);
        }
    }
}

bool Simp_Menus::ConsoleCmd_InitPauseMenu(bool help)
{
    if(help) Asura_CommandConsole::Printf("Inits data specific to the pause menu.");
    else MenuSetTitleAndCallout(SIMP_MENU_TITLE_MAX);
    return true;
}

bool Simp_Menus::ConsoleCmd_OpenPauseMenu(bool help)
{
    if(help) Asura_CommandConsole::Printf("opens the pause menu.");
    else if(!Asura_GUIMenu_System::IsMenuPageHashActive(3646893821u)) {
        MenuSetTitleAndCallout(SIMP_MENU_TITLE_MAX);
        if(Asura_GUIMenu_System::OpenMenuPage(4247581192u,true,true)==true)
            Asura_GUIMenu_System::OpenMenuPage(2739935541u,false,false);
    }
    return true;
}

bool Simp_Menus::ConsoleCmd_ClosePauseMenu(bool help)
{
    if(help) Asura_CommandConsole::Printf("Closes the pause menu.");
    else {
        Asura_GUIMenu_System::CloseMenuPage(4247581192u);
        Asura_GUIMenu_System::CloseMenuPage(2739935541u);
        Asura_GUIMenu_System::OpenMenuPage(407144029u,true,true);
        const Asura_Sound_Event *event=Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x7c11c318u,false);   // "hud_un_pause"
        if(event) Asura_Sound_Event_System::PlayEvent(event,0,0,1.0f);
    }
    return true;
}

bool Simp_Menus::ConsoleCmd_DeInitClosePauseSequence(bool help)
{
    if(help) Asura_CommandConsole::Printf("does a deinit on the pause data menus.");
    else {
        Simp_ThoughtBubble::s_bHidden=false;
        if(s_bPausedWhileCheckpointScreenOn) {
            Asura_GUIMenu_System::OpenMenuPage(1127920183u,true,false);
            s_bPausedWhileCheckpointScreenOn=false;
        }
        if(s_bPausedWhileTrophyScreenOn) {
            Asura_GUIMenu_System::OpenMenuPage(3657776243u,true,false);
            s_bPausedWhileTrophyScreenOn=false;
        }
        Asura_GUIMenu_System::SetControlMapIndexToUse(s_iControlMapIndexEnteringPause);
        const Asura_Sound_Event *event=Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x7c11c318u,false);   // "hud_un_pause"
        if(event) Asura_Sound_Event_System::PlayEvent(event,0,0,1.0f);
        Asura_Sound_System::UnpauseAll();
        Asura_Phonon_System::s_bDisablePhonons=false;
        Asura_MetaMusic_System::Unpause();
        s_bPauseMenuOn=false;
    }
    return true;
}

bool Simp_Menus::ConsoleCmd_SaveFromPauseMenu(bool help)
{
    if(help) Asura_CommandConsole::Printf("Saves the current profile from the pause menu.");
    else Simp_LoadAndSave::DoMemCardSave();
    return true;
}

// Exits or drops out from the pause menu. It shares SaveFromPauseMenu's help text.
bool Simp_Menus::ConsoleCmd_ExitOrDropOutFromPauseMenu(bool help)
{
    if(help) Asura_CommandConsole::Printf("Saves the current profile from the pause menu.");
    else if((unsigned int)(Simp_Settings::s_eGameType-5)<=3) {
        if(Asura_GUIMenu_System::IsMenuPageHashActive(3082624694u)) {
            s_bPauseMenuOn=false;
            Asura_GUIMenu_System::CloseMenuPage(407150749u);
            Asura_GUIMenu_System::CloseMenuPage(4247581192u);
            Asura_GUIMenu_System::CloseMenuPage(407144029u);
            Asura_GUIMenu_System::CloseMenuPage(2739935541u);
        }
        else {
            Asura_GUIMenu_System::CloseMenuPage(4247581192u);
            Asura_GUIMenu_System::CloseMenuPage(2739935541u);
            Asura_GUIMenu_System::OpenMenuPage(407144029u,true,true);
            const Asura_Sound_Event *event=Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x7c11c318u,false);   // "hud_un_pause"
            if(event) Asura_Sound_Event_System::PlayEvent(event,0,0,1.0f);
        }
        if(Simp_Settings::s_szPendingLevelName[0])
            StartQuitDialog(Asura_GetHashID("MENU_QUITBOX_QUITGAME"),SIMP_QUITBOX_GAME,0x33155fu);
        else {
            Simp_PlayerProfileLoadAndSave::s_eResult=SIMP_LOADSAVE_INACTIVE;
            Simp_Game_Core::s_bRequestExit=true;
            Simp_Settings::SetNumberOfLocalPlayers(1);
        }
    }
    else if(Simp_Game_Core::s_uDevPausePlayerIdx || s_bSaveAllowed) {
        Simp_QuitBox_Type eType=SIMP_QUITBOX_GAME;
        if(Simp_Game_Core::s_uDevPausePlayerIdx) eType=SIMP_QUITBOX_DROPOUT;
        unsigned int uText;
        if(Simp_Game_Core::s_uDevPausePlayerIdx) uText=Asura_GetHashID("MENU_QUITBOX_PLAYER_DROPOUT");
        else uText=Asura_GetHashID("MENU_QUITBOX_QUITGAME");
        StartQuitDialog(uText,eType,0x33155fu);
    }
    else {
        StartQuitDialog(Asura_GetHashID("MENU_QUITBOX_QUITNOSAVE"),SIMP_QUITBOX_QUITNOSAVE,0x33155fu);
        s_bQuitEpisode=false;
    }
    return true;
}

// Exits the episode. The level name is matched against the episode file names (upper-cased copy).
bool Simp_Menus::ConsoleCmd_ExitEpisode(bool help)
{
    if(help) Asura_CommandConsole::Printf("exits the episode and forces a level load for hubs.");
    else if((unsigned int)(Simp_Settings::s_eGameType-5)<=3) {
        Asura_GUIMenu_System::CloseMenuPage(4247581192u);
        Asura_GUIMenu_System::CloseMenuPage(2739935541u);
        Asura_GUIMenu_System::OpenMenuPage(407144029u,true,true);
        const Asura_Sound_Event *event=Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x7c11c318u,false);   // "hud_un_pause"
        if(event) Asura_Sound_Event_System::PlayEvent(event,0,0,1.0f);
        Simp_Settings::s_eGameType=SIMP_GAMETYPE_NORMAL;
        if(Simp_Settings::s_szPendingLevelName[0]) Simp_Core::RequestState(SIMP_GAMESTATE_TRANSITION);
        else {
            Simp_PlayerProfileLoadAndSave::s_eResult=SIMP_LOADSAVE_INACTIVE;
            Simp_Game_Core::s_bRequestExit=true;
            Simp_Settings::SetNumberOfLocalPlayers(1);
        }
    }
    else {
        bool bHub=s_bIsHubPause;
        bool bEpisode=false;
        const char *pcLevel=Simp_Settings::s_acLevelName;
        if(pcLevel && pcLevel[0]) {
            Asura_String xName(pcLevel);
            Asura_StringUtil::MakeUppercase(xName.Buffer);
            for(unsigned int i=0;i<g_uNumEpFileNames;i++) {
                if(Asura_StringUtil::Contains(xName.Buffer,g_apcEpFileNames[i],0)) {
                    bEpisode=true;
                    Simp_PlayerProfile *pxProfile=Simp_Settings::GetPlayerProfile(0);
                    if(!i && !pxProfile->IsLevelComplete(0)) bHub=true;
                    break;
                }
            }
        }
        if(bHub || !bEpisode) ConsoleCmd_ExitOrDropOutFromPauseMenu(help);
        else if(s_bSaveAllowed) StartQuitDialog(Asura_GetHashID("MENU_QUITBOX_QUITEPISODE"),SIMP_QUITBOX_EPISODE,0x33155fu);
        else {
            StartQuitDialog(Asura_GetHashID("MENU_QUITBOX_QUITNOSAVE"),SIMP_QUITBOX_QUITNOSAVE,0x33155fu);
            s_bQuitEpisode=true;
        }
    }
    return true;
}

// Prints the indexed level's file name (after its last path separator).
bool Simp_Menus::ConsoleCmd_PopulateLevelList(unsigned int index,bool query,bool help)
{
    if(query || help) Asura_CommandConsole::Printf("Outputs text to the test listbox");
    else if(index<(unsigned int)g_xLevelNames.m_iNumEntries) {
        Asura_String *pxName=MenuLevelNameAt(g_xLevelNames,index);
        if(pxName) {
            int iStart=0;
            const char *pcPath=pxName->Buffer;
            for(int i=strlen(pcPath)-1;i>=0;--i) {
                if(pcPath[i]=='/' || pcPath[i]=='\\') { iStart=i+1; break; }
            }
            char apcLevelName[256];
            unsigned short auName[256];
            strcpy(apcLevelName,pcPath+iStart);
            // NOTE: the name is walked as a char base plus a byte offset with the counter declared first, as the
            // build needs.
            unsigned int uChar;
            char *pcBase=(char *)auName;
            int iOffset=0;
            unsigned int uLength=strlen(apcLevelName)+1;
            const char *pcSrc=apcLevelName;
            for(uChar=0;uChar<uLength;++uChar) {
                Platform_ConvertCharToUnicode((unsigned short *)(pcBase+iOffset),*pcSrc);
                iOffset+=2;
                ++pcSrc;
            }
            Asura_CommandConsole::Printf(L"%s",auName);
        }
    }
    return true;
}

// Selects an episode by index. It shares PopulateLevelList's help text.
bool Simp_Menus::ConsoleCmd_SelectEpisode(unsigned int index,bool query,bool help)
{
    if(query || help) Asura_CommandConsole::Printf("Outputs text to the test listbox");
    else {
        Asura_GUIMenu_System::CloseMenuPage(1616549155u);
        Asura_String *pxName=MenuLevelNameAt(g_xLevelNames,index);
        if(pxName) {
            Asura_PrintfToBfr(s_acSelectedEpisodeName,"%s",64,true,pxName->Buffer);
            s_bReplayingEpisode=true;
            char acLevel[256];
            Asura_PrintfToBfr(acLevel,"%s",256,true,s_acSelectedEpisodeName);
            Asura_PrintfToBfr(s_acStartLevelName,"%s",64,true,acLevel);
            if(s_pxPlayingCutscene) {
                Asura_Message *pxMessage=Asura_Network::CreateMessage(ASURA_MSG_DEACTIVATE,0,0,0);
                if(pxMessage) {
                    pxMessage->To=s_pxPlayingCutscene->Guid;
                    pxMessage->From=Asura_Network::GetClientID();
                    Asura_Network::Send(pxMessage,true,true);
                    s_pxPlayingCutscene=0;
                }
            }
            Asura_PrintfToBfr(s_acStartLevelName,"%s",64,true,acLevel);
            Simp_Settings::SetNumberOfLocalPlayers(1);
            Simp_Settings::SetLevelName(s_acStartLevelName);
            Simp_Core::RequestState(SIMP_GAMESTATE_MENU_LOAD_LEVEL_REQUEST);
        }
    }
    return true;
}


// Chooses the selected episode.
bool Simp_Menus::ConsoleCmd_ChooseEpisode(bool help)
{
    if(help) Asura_CommandConsole::Printf("sets the level filename to be loaded based on whats currently selected");
    else if(s_bEpisodeSelected==true) {
        s_bEpisodeSelected=false;
        s_fEpSelCountdown=1.0f;
        for(unsigned int u=0;u<g_uNumEpisodes;u++) {
            if(s_eEpisodeType==g_axEpisodes[u].eType) {
                Asura_PrintfToBfr(s_acSelectedEpisodeName,"envs\\%s.%s",256,true,g_axEpisodes[u].pcFileName,Platform_GetLevelExtension());
                s_bReplayingEpisode=true;
                char acBuffer[256];
                Asura_PrintfToBfr(acBuffer,"%s",256,true,s_acSelectedEpisodeName);
                Asura_PrintfToBfr(s_acStartLevelName,"%s",64,true,acBuffer);
                if(s_pxPlayingCutscene) {
                    Asura_Message *pxMessage=Asura_Network::CreateMessage(ASURA_MSG_DEACTIVATE,0,0,0);
                    if(pxMessage) {
                        pxMessage->To=s_pxPlayingCutscene->Guid;
                        pxMessage->From=Asura_Network::GetClientID();
                        Asura_Network::Send(pxMessage,true,true);
                        s_pxPlayingCutscene=0;
                    }
                }
                Asura_PrintfToBfr(s_acStartLevelName,"%s",64,true,acBuffer);
                Simp_Settings::SetNumberOfLocalPlayers(1);
                Simp_Settings::SetLevelName(s_acStartLevelName);
                Simp_Core::RequestState(SIMP_GAMESTATE_MENU_LOAD_LEVEL_REQUEST);
                break;
            }
        }
    }
    return true;
}

// Chooses the selected interior. It shares ChooseEpisode's help text.
bool Simp_Menus::ConsoleCmd_ChooseInterior(bool help)
{
    if(help) Asura_CommandConsole::Printf("sets the level filename to be loaded based on whats currently selected");
    else if(s_bInteriorSelected==true) {
        s_bInteriorSelected=false;
        s_fIntSelCountdown=1.0f;
        switch(s_eInteriorType) {
        case 0: Asura_PrintfToBfr(s_acSelectedEpisodeName,"envs\\MOES_INT.%s",256,true,Platform_GetLevelExtension()); break;
        case 1: Asura_PrintfToBfr(s_acSelectedEpisodeName,"envs\\POL_INT.%s",256,true,Platform_GetLevelExtension()); break;
        case 2: Asura_PrintfToBfr(s_acSelectedEpisodeName,"envs\\KWIK_INT.%s",256,true,Platform_GetLevelExtension()); break;
        case 3: Asura_PrintfToBfr(s_acSelectedEpisodeName,"envs\\KRUS_INT.%s",256,true,Platform_GetLevelExtension()); break;
        case 4: Asura_PrintfToBfr(s_acSelectedEpisodeName,"envs\\CHUR_INT.%s",256,true,Platform_GetLevelExtension()); break;
        }
        s_bReplayingEpisode=true;
        char acLevel[256];
        Asura_PrintfToBfr(acLevel,"%s",256,true,s_acSelectedEpisodeName);
        Asura_PrintfToBfr(s_acStartLevelName,"%s",64,true,acLevel);
        if(s_pxPlayingCutscene) {
            Asura_Message *pxMessage=Asura_Network::CreateMessage(ASURA_MSG_DEACTIVATE,0,0,0);
            if(pxMessage) {
                pxMessage->To=s_pxPlayingCutscene->Guid;
                pxMessage->From=Asura_Network::GetClientID();
                Asura_Network::Send(pxMessage,true,true);
                s_pxPlayingCutscene=0;
            }
        }
        Asura_PrintfToBfr(s_acStartLevelName,"%s",64,true,acLevel);
        Simp_Settings::SetNumberOfLocalPlayers(1);
        Simp_Settings::SetLevelName(s_acStartLevelName);
        Simp_Core::RequestState(SIMP_GAMESTATE_MENU_LOAD_LEVEL_REQUEST);
    }
    return true;
}

// Sets the menu title from the console.
// NOTE: the stored title is signed and the switch is on it, not on the unsigned input.
bool Simp_Menus::ConsoleCmd_SetMenuTitle(unsigned int title,bool query,bool help)
{
    if(query || help) Asura_CommandConsole::Printf("Sets the menu title index based on Simp_Menu_Title_Type enums.");
    else {
        MenuSetTitleAndCallout((Simp_Menu_Title)title);
    }
    return true;
}

bool Simp_Menus::ConsoleCmd_SetCalloutDisplay(unsigned int display,bool query,bool help)
{
    if(query || help) Asura_CommandConsole::Printf("Sets the callout buttons to display");
    else s_eCalloutDisplay=display;
    return true;
}

bool Simp_Menus::ConsoleCmd_SetupEpisodeSelectMenu(unsigned int title,bool query,bool help)
{
    if(query || help) Asura_CommandConsole::Printf("Initialised the episode select menu data and title.");
    else { s_eTitleType=(Simp_Menu_Title)title; s_bEpisodeSelected=false; }
    return true;
}

bool Simp_Menus::ConsoleCmd_SetupInteriorMenu(unsigned int title,bool query,bool help)
{
    if(query || help) Asura_CommandConsole::Printf("Initialised the episode select menu data and title.");
    else { s_eTitleType=(Simp_Menu_Title)title; s_eInteriorType=0; s_bEpisodeSelected=false; }
    return true;
}

bool Simp_Menus::ConsoleCmd_PlayFMV(bool help)
{
    if(help) {
        Asura_CommandConsole::Printf(L"Menu.PlayFMV");
        Asura_CommandConsole::Printf(L"    Plays a movie selected in the movie frontend menu.");
    } else if(g_xMoviesUnlocked.m_iNumEntries>0) {
        Simp_Movie_Item *item=MenuMovieAt(g_xMoviesUnlocked,s_iMoviesCurrent);
        if(item) {
            Asura_GUIMenu_Audio::Play(ASURA_GUIMENU_AUDIO_TYPE_ON_ACCEPT);
            Simp_FMV::PlayFMV(item->filename,0,true,true);
        }
    }
    return true;
}

// Continues the game for the active profile, stopping a playing cutscene first. A new game starts in envs\01_LOC.
bool Simp_Menus::ConsoleCmd_ContinueGame(bool help)
{
    if(help) {
        Asura_CommandConsole::Printf(L"Menu.ContinueGame");
        Asura_CommandConsole::Printf(L"    Continues the game for the currently active profile.");
    }
    else {
        if(s_bReplayingEpisode) Simp_LoadAndSave::InvalidateCheckpointSave();
        s_bReplayingEpisode=false;
        if(s_pxPlayingCutscene) {
            Asura_Message *pxMessage=Asura_Network::CreateMessage(ASURA_MSG_DEACTIVATE,0,0,0);
            if(pxMessage) {
                pxMessage->To=s_pxPlayingCutscene->Guid;
                pxMessage->From=Asura_Network::GetClientID();
                Asura_Network::Send(pxMessage,true,true);
                s_pxPlayingCutscene=0;
            }
        }
        char acLevel[128];
        if(!Simp_LoadAndSave::s_bGameInProgress) {
            Asura_PrintfToBfr(acLevel,"envs\\01_LOC.%s",128,true,Platform_GetLevelExtension());
            Asura_PrintfToBfr(s_acStartLevelName,"%s",64,true,acLevel);
            Simp_Settings::SetLevelName(acLevel);
            s_iActiveProfileIndex=0;
            Simp_PlayerProfileLoadAndSave::s_iProfileSlotIndex=0;
            Simp_LoadAndSave::SetLevelFileName(acLevel);
            Simp_LoadAndSave::s_bIsLoadingSavedCheckpoint=false;
            Simp_LoadAndSave::s_bGameInProgress=true;
        }
        else {
            Simp_LoadAndSave::RestoreCurrentHeader();
            strcpy(acLevel,Simp_LoadAndSave::s_szLevelFileName);
            if(!Simp_LoadAndSave::s_bSaveReturnsToCheckpoint)
                Asura_PrintfToBfr(acLevel,"%s.%s",128,true,GetHubToReturnTo(acLevel),Platform_GetLevelExtension());
            Asura_PrintfToBfr(s_acStartLevelName,"%s",64,true,acLevel);
            Simp_LoadAndSave::s_bIsLoadingSavedCheckpoint=Simp_LoadAndSave::s_bSaveReturnsToCheckpoint;
        }
        Simp_Settings::SetNumberOfLocalPlayers(1);
        Simp_Settings::SetLevelName(s_acStartLevelName);
        Simp_Core::RequestState(SIMP_GAMESTATE_MENU_LOAD_LEVEL_REQUEST);
    }
    return true;
}

bool Simp_Menus::ConsoleCmd_DivertToMainMenu(bool help)
{
    if(help) {
        Asura_CommandConsole::Printf(L"Menu.StartMainMenu");
        Asura_CommandConsole::Printf(L"    Should be used on a menu deinit to force the main menu open.");
    } else {
        Asura_MetaMusic_System::PlayTrack(0x7cce0ab2u,true);   // "simpmus"
        Asura_GUIMenu_System::OpenMenuPage(3725611750u,true,true);
    }
    return true;
}

bool Simp_Menus::ConsoleCmd_CloseBackground(bool help)
{
    if(help) {
        Asura_CommandConsole::Printf(L"Menu.CloseBackground");
        Asura_CommandConsole::Printf(L"    Closes the Simpsons TV background.");
    } else Asura_GUIMenu_System::CloseMenuPage(2739935541u);
    return true;
}

bool Simp_Menus::ConsoleCmd_OpenEpisodeReplay(bool help)
{
    if(help) {
        Asura_CommandConsole::Printf(L"Menu.OpenEpisodeReplay");
        Asura_CommandConsole::Printf(L"    opens the episode replay screen.");
    } else {
        Asura_GUIMenu_System::OpenMenuPage(3074631111u,true,true);
        Asura_GUIMenu_System::CloseMenuPage(3698351616u);
        s_eEpisodeType=SIMP_MENU_EPISODE_LOC;
        s_uEpisodeDisplayIndex=1;
        s_uLastEpisodeDisplayIndex=0;
        UpdateEpisodeSelect();
        Asura_GUIMenu_Menu_Page *page=Asura_GUIMenu_System::GetMenuPageByID(3074631111u);
        if(page) page->Update(0.05f);
    }
    return true;
}

bool Simp_Menus::ConsoleCmd_OpenMainMenu(bool help)
{
    if(help) {
        Asura_CommandConsole::Printf(L"Menu.OpenMainMenu");
        Asura_CommandConsole::Printf(L"    used to specifically open the menu menu page and it's backdrop.");
    } else if(Asura_GUIMenu_System::OpenMenuPage(3698351616u,true,true)==true)
        Asura_GUIMenu_System::OpenMenuPage(2739935541u,false,false);
    return true;
}

bool Simp_Menus::ConsoleCmd_OpenInteriorsMenu(bool help)
{
    if(help) {
        Asura_CommandConsole::Printf(L"Menu.OpenInteriorsMenu");
        Asura_CommandConsole::Printf(L"    used to specifically open the interiors menu page.");
    } else if(!Asura_GUIMenu_System::IsMenuPageHashActive(1344720775u))
        Asura_GUIMenu_System::OpenMenuPage(1344720775u,true,true);
    return true;
}

bool Simp_Menus::ConsoleCmd_OpenMoviesMenu(bool help)
{
    if(help) {
        Asura_CommandConsole::Printf(L"Menu.OpenMovieMenu");
        Asura_CommandConsole::Printf(L"    used to specifically open the movie menu page.");
    } else if(!Asura_GUIMenu_System::IsMenuPageHashActive(75103028u))
        Asura_GUIMenu_System::OpenMenuPage(75103028u,true,true);
    return true;
}

bool Simp_Menus::ConsoleCmd_OpenClicheMenu(bool help)
{
    if(help) {
        Asura_CommandConsole::Printf(L"Menu.OpenClicheMenu");
        Asura_CommandConsole::Printf(L" used to specifically open the cliche menu page.");
    } else if(!Asura_GUIMenu_System::IsMenuPageHashActive(125161031u))
        Asura_GUIMenu_System::OpenMenuPage(125161031u,true,true);
    return true;
}

bool Simp_Menus::ConsoleCmd_Start2MainTransition(bool help)
{
    if(help) {
        Asura_CommandConsole::Printf(L"Menu.Start2MainTrans");
        Asura_CommandConsole::Printf(L"    opens the start to main menu transition.");
    } else if(!Asura_GUIMenu_System::IsMenuPageHashActive(1344729479u)) {
        Asura_GUIMenu_System::CloseMenuPage(3725611750u);
        Asura_GUIMenu_System::OpenMenuPage(1344729479u,true,true);
    }
    return true;
}

bool Simp_Menus::ConsoleCmd_StartPSPNameEntry(bool help)
{
    if(help) {
        Asura_CommandConsole::Printf(L"Menu.StartNameEntry");
        Asura_CommandConsole::Printf(L"    used to specifically start the simpsons name entry sequence on PSP.");
    } else StartProfileEditing(false);
    return true;
}

// Loads the selected episode.
bool Simp_Menus::ConsoleCmd_LoadSelectedEpisode(bool help)
{
    if(help) {
        Asura_CommandConsole::Printf(L"Menu.LoadSelectedEpisode");
        Asura_CommandConsole::Printf(L"    will load the episode selected from the episode list.");
        Asura_CommandConsole::Printf(L"    it will try to load it using the name stored from that selection.");
    }
    else {
        s_bReplayingEpisode=true;
        char acBuffer[256];
        Asura_PrintfToBfr(acBuffer,"%s",256,true,s_acSelectedEpisodeName);
        Asura_PrintfToBfr(s_acStartLevelName,"%s",64,true,acBuffer);
        if(s_pxPlayingCutscene) {
            Asura_Message *pxMessage=Asura_Network::CreateMessage(ASURA_MSG_DEACTIVATE,0,0,0);
            if(pxMessage) {
                pxMessage->To=s_pxPlayingCutscene->Guid;
                pxMessage->From=Asura_Network::GetClientID();
                Asura_Network::Send(pxMessage,true,true);
                s_pxPlayingCutscene=0;
            }
        }
        Asura_PrintfToBfr(s_acStartLevelName,"%s",64,true,acBuffer);
        Simp_Settings::SetNumberOfLocalPlayers(1);
        Simp_Settings::SetLevelName(s_acStartLevelName);
        Simp_Core::RequestState(SIMP_GAMESTATE_MENU_LOAD_LEVEL_REQUEST);
    }
    return true;
}

// Loads an episode by name.
bool Simp_Menus::ConsoleCmd_LoadNamedEpisode(const char *name,bool query,bool help)
{
    if(help) {
        Asura_CommandConsole::Printf(L"Menu.LoadNamedEpisode");
        Asura_CommandConsole::Printf(L"    will load the episode named passed as a parameter.");
    }
    else {
        char acBuffer[256];
        Asura_PrintfToBfr(acBuffer,"envs\\%s.%s",256,true,name,Platform_GetLevelExtension());
        if(s_pxPlayingCutscene) {
            Asura_Message *pxMessage=Asura_Network::CreateMessage(ASURA_MSG_DEACTIVATE,0,0,0);
            if(pxMessage) {
                pxMessage->To=s_pxPlayingCutscene->Guid;
                pxMessage->From=Asura_Network::GetClientID();
                Asura_Network::Send(pxMessage,true,true);
                s_pxPlayingCutscene=0;
            }
        }
        Asura_PrintfToBfr(s_acStartLevelName,"%s",64,true,acBuffer);
        Simp_Settings::SetLevelName(s_acStartLevelName);
        Simp_Core::RequestState(SIMP_GAMESTATE_MENU_LOAD_LEVEL_REQUEST);
    }
    return true;
}

void Simp_Menus::LoadLevel()
{
    Simp_Settings::SetLevelName(s_acStartLevelName);
    Simp_Core::RequestState(SIMP_GAMESTATE_MENU_LOAD_LEVEL_REQUEST);
}

// Adds a level file to the level list, sorted case-insensitively.
void Simp_Menus::AddLevelFile(Asura_String *pxFile)
{
    Asura_List_Node<Asura_String> *pxNode;
    ++g_xLevelNames.m_iNumEntries;
    pxNode=(!g_xLevelNames.m_pMemSupplyFuncPtr ? (Asura_List_Node<Asura_String> *)malloc(sizeof(Asura_List_Node<Asura_String>)) : (Asura_List_Node<Asura_String> *)g_xLevelNames.m_pMemSupplyFuncPtr());
    pxNode->m_pxObject=pxFile;
    pxNode->m_pxNext=0;
    pxNode->m_pxPrev=0;
    for(Asura_List_Node<Asura_String> *pxAt=g_xLevelNames.m_pxHead;pxAt;pxAt=pxAt->m_pxNext) {
        if(stricmp(pxNode->m_pxObject->Buffer,pxAt->m_pxObject->Buffer)<=0) {
            pxNode->m_pxPrev=pxAt->m_pxPrev;
            pxNode->m_pxNext=pxAt;
            if(pxAt->m_pxPrev) pxAt->m_pxPrev->m_pxNext=pxNode;
            pxAt->m_pxPrev=pxNode;
            if(pxAt==g_xLevelNames.m_pxHead) g_xLevelNames.m_pxHead=pxNode;
            return;
        }
        if(!pxAt->m_pxNext || stricmp(pxNode->m_pxObject->Buffer,pxAt->m_pxNext->m_pxObject->Buffer)<=0) {
            pxNode->m_pxPrev=pxAt;
            pxNode->m_pxNext=pxAt->m_pxNext;
            if(pxAt->m_pxNext) pxAt->m_pxNext->m_pxPrev=pxNode;
            else g_xLevelNames.m_pxTail=pxNode;
            pxAt->m_pxNext=pxNode;
            return;
        }
    }
    g_xLevelNames.m_pxHead=pxNode;
    g_xLevelNames.m_pxTail=pxNode;
}

void Simp_Menus::SetStartLevelName(const char *name)
{
    if(name) Asura_PrintfToBfr(s_acStartLevelName,"%s",64,true,name);
}

// Puts the point fT (clamped to 0..1) of the way from start to end into pxOut, with z 0.
void Simp_Menus::PositionLinearInterpolate(Asura_Vector_3 *pxOut,Asura_Vector_2 *pxStart,Asura_Vector_2 *pxEnd,float fT)
{
    if(pxOut && pxStart && pxEnd) {
        if(fT<0.0f) fT=0.0f;
        if(fT>1.0f) fT=1.0f;
        Asura_Vector_2 xDeltaPos;
        xDeltaPos=*pxEnd-*pxStart;
        float fMagnitude=xDeltaPos.Magnitude();
        xDeltaPos.Normalise();
        xDeltaPos*=fMagnitude*fT;
        pxOut->x=xDeltaPos.x+pxStart->x;
        pxOut->y=xDeltaPos.y+pxStart->y;
        pxOut->z=0.0f;
    }
}
// Resets every menu variable.
void Simp_Menus::ClearLocalVariables()
{
    s_bHasActiveProfile=false;
    s_fVideoBrightness=0.5f;
    s_fVideoOffsetX=0.5f;
    s_fVideoOffsetY=0.5f;
    s_fVideoOffsetXBackup=0.0f;
    s_fVideoOffsetYBackup=0.0f;
    s_fAudioSfxVolume=1.0f;
    s_fAudioMusicVolume=1.0f;
    s_fAudioVoiceVolume=1.0f;
    MenuSetChannelVolume("SFX",s_fAudioSfxVolume);
    MenuSetChannelVolume("Music",s_fAudioMusicVolume);
    MenuSetChannelVolume("Speech",s_fAudioVoiceVolume);
    s_bControlsP1VibrateOn=true;
    s_bControlsP1InvertX=false;
    s_bControlsP1InvertY=false;
    s_fControlsP1SensiX=0.5f;
    s_fControlsP1SensiY=0.5f;
    s_bControlsP2VibrateOn=true;
    s_bControlsP2InvertX=false;
    s_bControlsP2InvertY=false;
    s_fControlsP2SensiX=0.5f;
    s_fControlsP2SensiY=0.5f;
    s_fCameraP1HorzMultiplier=1.0f;
    s_fCameraP1VertMultiplier=1.0f;
    s_fCameraP2HorzMultiplier=1.0f;
    s_fCameraP2VertMultiplier=1.0f;
    s_bSubtitlesOn=false;
    s_bAutosaveOn=true;
    s_bForceOptionsAutosave=false;
    s_pxPlayingCutscene=0;
    for(int i=0;i<64;i++) { s_acStartLevelName[i]=0; s_acSelectedEpisodeName[i]=0; }
    s_eEditProfileState=SIMP_PROFILE_EDIT_NONE;
    for(int i=0;i<9;i++) s_wszProfileEditName[i]=0;
    s_uNumAvailableProfiles=0;
    for(unsigned int i=0;i<5;i++) memset(&s_axProfileInfo[i],0,sizeof(Simp_Menu_Profile_Details));
    s_iActiveProfileIndex=-1;
    s_bProfileMenuActive=false;
    s_bHilightedProfileEmpty=true;
    s_uLastKnownProfileHash=0;
    s_eProfileMenuType=SIMP_PROFILE_GUI_TYPE_LOAD;
    s_bLoadSaveProcessing=false;
    s_bLastLoadSaveBusyFlag=false;
    s_bMemCardStartup_Late=false;
    s_bMemCardStartup_Early=false;
    s_bStartupProfileFinishSave=false;
    s_bIsHubPause=false;
    s_bIsPlayer2Pause=false;
    s_bPauseMenuOn=false;
    s_bPausedWhileTrophyScreenOn=false;
    s_bPausedWhileCheckpointScreenOn=false;
    s_iControlMapIndexEnteringPause=0;
    s_bCharEyeBlink=false;
    s_fCharEyeBlinkDelay=0.0f;
    s_eCharState=SIMP_BGCHAR_OFF;
    s_fCharMoveVal=0.0f;
    s_xCharFinalPos.x=s_xCharFinalPos.y=0.0f;
    s_xCharOrgPos.x=s_xCharOrgPos.y=0.0f;
    s_fCharCountdown=0.0f;
    s_uScanLineCount=0;
    s_uScanLineWrapY=0;
    for(int i=0;i<12;i++) s_apxScanLines[i]=0;
    s_eTitleType=SIMP_MENU_TITLE_NONE;
    s_eEpisodeType=SIMP_MENU_EPISODE_LOC;
    s_uEpisodeDisplayIndex=1;
    s_uLastEpisodeDisplayIndex=1;
    s_bEpisodeSelected=false;
    s_fEpSelCountdown=1.0f;
    s_bEpisodeLocked=false;
    s_bEpisodeFinishGood=false;
    s_bEpisodeFinishBad=false;
    s_bEpisodeNoDeaths=false;
    s_bEpisodeTimeBelowPar=false;
    s_bIsBootSequence=true;
    s_bDevMode=true;
    s_ePlatform=SIMP_MENU_PLATFORM_PC;
    s_uLastFocusedMenu=0;
    s_uQuitBoxVal=0;
    s_bQuitBoxActive=false;
    s_eQuitType=0;
    s_bQuitEpisode=false;
    for(int i=0;i<11;i++) s_bTrophyUnlocked[i]=false;
    s_iTrophyCurrent=0;
    s_iTrophyForwardTo=0;
    s_fTrophyOffsetX=0.0f;
    s_bTrophyRoomActive=false;
    s_fTrophyTargetX=0.0f;
    s_fTrophyIncommingScaleAdd=0.0f;
    s_fTrophyOutgoingScaleAdd=0.0f;
    s_xOrgInDims.width=s_xOrgInDims.height=0.0f;
    s_xOrgOutDims.width=s_xOrgOutDims.height=0.0f;
    s_iTrophyDisplayCurrent=1;
    for(int i=0;i<5;i++) {
        s_axTrophyPos[i].x=s_axTrophyPos[i].y=s_axTrophyPos[i].z=0.0f;
        s_axTrophyScrollPos[i].x=s_axTrophyScrollPos[i].y=s_axTrophyScrollPos[i].z=0.0f;
        s_apxTrophyItems[i]=0;
    }
    s_fTrophyScaleMax=0.0f;
    for(int i=0;i<31;i++) s_abClicheUnlocked[i]=false;
    for(int i=0;i<5;i++) {
        s_axClichePos[i].x=s_axClichePos[i].y=s_axClichePos[i].z=0.0f;
        s_axClicheScrollPos[i].x=s_axClicheScrollPos[i].y=s_axClicheScrollPos[i].z=0.0f;
        s_apxClicheItems[i]=0;
    }
    s_bClicheUpdate=false;
    s_iClicheCurrent=0;
    s_fClicheIncommingScaleAdd=0.0f;
    s_fClicheOutgoingScaleAdd=0.0f;
    s_fClicheScaleMax=0.0f;
    s_iClicheDisplayCurrent=1;
    s_bMoviesUpdate=false;
    s_bMovieDisplayButton=false;
    s_iMoviesCurrent=0;
    s_fMoviesIncommingScaleAdd=0.0f;
    s_fMoviesOutgoingScaleAdd=0.0f;
    s_iMoviesDisplayCurrent=1;
    s_fScroll=0.0f;
    s_fScrollDir=0.0f;
    s_fMovieScaleMax=0.0f;
    for(int i=0;i<5;i++) {
        s_axMoviePos[i].x=s_axMoviePos[i].y=s_axMoviePos[i].z=0.0f;
        s_axMovieScrollPos[i].x=s_axMovieScrollPos[i].y=s_axMovieScrollPos[i].z=0.0f;
        s_apxMovieItems[i]=0;
    }
    s_bMohMapActive=false;
    s_iCollectedFlagCount=0;
    for(unsigned int i=0;i<20;i++) memset(&s_axMohFlagData[i],0,sizeof(Simp_Menu_MoH_FlagInfo));
    s_bCheatProfileNameEntered=false;
    for(int i=0;i<5;i++) s_bInteriorUnlocked[i]=false;
    s_bEpisodeFinished=false;
    s_bMoHMapAvailable=false;
    s_bMoHMapAllowed=false;
    s_eCalloutDisplay=0;
    m_bOptionMenuCancelled=false;
    s_bUpdateVideoOptions=false;
    s_eInteriorType=0;
    s_bInteriorSelected=false;
    s_bInteriorLocked=false;
    s_fIntSelCountdown=1.0f;
    s_bHilightedProfileInUse=false;
}


void Simp_Menus::ClearPlayerPreferences()
{
    s_fAudioSfxVolume=1.0f;
    s_fAudioMusicVolume=1.0f;
    s_fAudioVoiceVolume=1.0f;
    MenuSetChannelVolume("SFX",s_fAudioSfxVolume);
    MenuSetChannelVolume("Music",s_fAudioMusicVolume);
    MenuSetChannelVolume("Speech",s_fAudioVoiceVolume);
    s_bControlsP1VibrateOn=true;
    s_bControlsP1InvertX=false;
    s_bControlsP1InvertY=false;
    s_fControlsP1SensiX=0.5f;
    s_fControlsP1SensiY=0.5f;
    s_bControlsP2VibrateOn=true;
    s_bControlsP2InvertX=false;
    s_bControlsP2InvertY=false;
    s_fControlsP2SensiX=0.5f;
    s_fControlsP2SensiY=0.5f;
    s_fCameraP1HorzMultiplier=1.0f;
    s_fCameraP1VertMultiplier=1.0f;
    s_fCameraP2HorzMultiplier=1.0f;
    s_fCameraP2VertMultiplier=1.0f;
    s_bSubtitlesOn=false;
    s_bAutosaveOn=true;
}

void Simp_Menus::Menu_Callback(const Asura_Message_GUIMenu_Notify *) {}

void Simp_Menus::StartQuitDialog(unsigned int text,Simp_QuitBox_Type type,unsigned int pageHash)
{
    if(!Asura_GUIMenu_System::IsMenuPageHashActive(1777124687u)) {
        Asura_GUIMenu_Menu_Page *page=Asura_GUIMenu_System::FindMenuPageByID(1777124687u);
        if(page) {
            Asura_GUIMenu_Element_Text *element=(Asura_GUIMenu_Element_Text *)page->FindContainerItemByID(2329606298u);
            if(element) {
                unsigned int widget;
                if(type==SIMP_QUITBOX_GAME || type==SIMP_QUITBOX_EPISODE || type==(Simp_QuitBox_Type)4)
                    widget=1378059344u;
                else widget=3785231160u;
                page->SetStartupOverrideWidgetID(widget);
                element->SetTextID(text);
                element->m_uTextPageHash=pageHash;
                s_uQuitBoxVal=0;
                s_eQuitType=type;
                s_uLastFocusedMenu=Asura_GUIMenu_System::GetFocusedMenuByID();
                Asura_GUIMenu_System::OpenMenuPage(1777124687u,true,false);
                s_bQuitBoxActive=true;
            }
        }
    }
}

// Updates the quit box. 2000 / 2001 are the GUIDs of the two local player entities.
void Simp_Menus::UpdateQuitBox()
{
    if (s_bQuitBoxActive && s_uQuitBoxVal) {
        if (Asura_GUIMenu_System::IsMenuPageHashActive(0x69ecc54fu)) {   // "Quit_Menu"
            Asura_GUIMenu_System::CloseMenuPage(0x69ecc54fu);   // "Quit_Menu"
            if (Asura_GUIMenu_System::IsMenuPageHashActive(s_uLastFocusedMenu))
                Asura_GUIMenu_System::SetFocusedMenuByID(s_uLastFocusedMenu);
            s_bQuitBoxActive = false;
            s_uLastFocusedMenu = 0;
        }
        if (s_uQuitBoxVal == 1) {
            switch (s_eQuitType) {
            case 0:
                Quit(true, false);
                break;
            case 1:
                Quit(false, s_bQuitEpisode);
                break;
            case 2:
                Quit(true, true);
                break;
            case 3:
            Asura_GUIMenu_System::CloseMenuPage(4247581192u);
            Asura_GUIMenu_System::CloseMenuPage(2739935541u);
            Asura_GUIMenu_System::OpenMenuPage(407144029u,true,true);
            {
                const Asura_Sound_Event *event=Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x7c11c318u,false);   // "hud_un_pause"
                if(event) Asura_Sound_Event_System::PlayEvent(event,0,0,1.0f);
            }
            if (Simp_Settings::s_uNumberOfLocalPlayers == 2) Simp_Game_Core::RequestDropOut();
            Asura_GUIMenu_System::CloseMenuPage(4247581192u);
            Asura_GUIMenu_System::CloseMenuPage(2739935541u);
            Asura_GUIMenu_System::OpenMenuPage(407144029u,true,true);
            {
                const Asura_Sound_Event *event=Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x7c11c318u,false);   // "hud_un_pause"
                if(event) Asura_Sound_Event_System::PlayEvent(event,0,0,1.0f);
            }
            break;
            case 4: {
                Simp_ServerEntity_Player *pxPlayer = Simp_ServerEntity_Player::FindEntity(2000);
                if (pxPlayer) pxPlayer->SetRespawnGuid(999);
                pxPlayer = Simp_ServerEntity_Player::FindEntity(2001);
                if (pxPlayer) pxPlayer->SetRespawnGuid(999);
                Simp_LoadAndSave::DoSave(true, true, false);
                Simp_Core::RequestState(SIMP_GAMESTATE_TRANSITION);
                s_bPauseMenuOn = false;
                Asura_GUIMenu_System::CloseMenuPage(407150749u);
                Asura_GUIMenu_System::CloseMenuPage(4247581192u);
                Asura_GUIMenu_System::CloseMenuPage(407144029u);
                Asura_GUIMenu_System::CloseMenuPage(2739935541u);
                break;
            }
            }
        } else if (s_uQuitBoxVal == 2) {
            Simp_PlayerProfileLoadAndSave::s_eResult = SIMP_LOADSAVE_INACTIVE;
            switch (s_eQuitType) {
            case 0:
                StartQuitDialog(Asura_GetHashID("MENU_QUITBOX_QUITNOSAVE"), SIMP_QUITBOX_QUITNOSAVE, 0x33155fu);
                s_bQuitEpisode = false;
                break;
            case 2:
                StartQuitDialog(Asura_GetHashID("MENU_QUITBOX_QUITNOSAVE"), SIMP_QUITBOX_QUITNOSAVE, 0x33155fu);
                s_bQuitEpisode = true;
                break;
            case 4:
                Simp_Settings::SetPendingLevelName("");
                break;
            }
        }
    }
}

// Quits, with or without saving, optionally back to the hub.
void Simp_Menus::Quit(bool bSave, bool bReturnToHub)
{
    if (s_bReplayingEpisode) Simp_LoadAndSave::InvalidateCheckpointSave();
    if (!bSave) {
        if (!Simp_Settings::IsWiiMoment() || Asura_GUIMenu_System::IsMenuPageHashActive(4247581192u)) {
            Asura_GUIMenu_System::CloseMenuPage(4247581192u);
            Asura_GUIMenu_System::CloseMenuPage(2739935541u);
            Asura_GUIMenu_System::OpenMenuPage(407144029u,true,true);
            const Asura_Sound_Event *event=Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x7c11c318u,false);   // "hud_un_pause"
            if(event) Asura_Sound_Event_System::PlayEvent(event,0,0,1.0f);
        } else {
            s_bPauseMenuOn=false;
            Asura_GUIMenu_System::CloseMenuPage(407150749u);
            Asura_GUIMenu_System::CloseMenuPage(4247581192u);
            Asura_GUIMenu_System::CloseMenuPage(407144029u);
            Asura_GUIMenu_System::CloseMenuPage(2739935541u);
        }
    }
    if (bSave) {
        if (s_bAutosaveOn) Simp_LoadAndSave::DoMemCardAutosave();
        else Simp_LoadAndSave::DoMemCardSave();
    }
    if (bReturnToHub) {
        char acLevelFile[128];
        const char *pcHub = GetHubToReturnTo(Simp_Settings::s_acLevelName);
        Asura_PrintfToBfr(acLevelFile, "%s.%s", 128, true, pcHub, Platform_GetLevelExtension());
        Asura_PrintfToBfr(s_acStartLevelName, "%s", 64, true, acLevelFile);
        Simp_Settings::SetLevelName(s_acStartLevelName);
        Simp_Core::RequestState(SIMP_GAMESTATE_MENU_LOAD_LEVEL_REQUEST);
    } else {
        Simp_Game_Core::s_bRequestExit = true;
    }
}

bool Simp_Menus::ConsoleCmd_SetQuitResult(const char *value,bool query,bool help)
{
    if(help) {
        Asura_CommandConsole::Printf(L"QuitBox.SetResult");
        Asura_CommandConsole::Printf(L"    Sets the result of which modal dialog button is clicked and exits the menu.");
    } else if(query) {
        Asura_CommandConsole::Printf(L"QuitBox.SetResult");
        Asura_CommandConsole::Printf(L"    Sets the result of which modal dialog button is clicked and exits the menu.");
    } else {
        unsigned int uVal=atoi(value);
        if(uVal-1<=1) s_uQuitBoxVal=uVal;
    }
    return true;
}

// A world position's x/z as a clamped position on the Moh map.
inline Asura_Vector_2 MenuWorldToMapPos(const Asura_Vector_3 &xWorldPos)
{
    Asura_Vector_2 xMapPos;
    xMapPos.x=Simp_Menus::s_fMapLeft+Simp_Menus::s_fMapWidth*((xWorldPos.x-Simp_Menus::s_fWorldLeft)/Simp_Menus::s_fWorldWidth);
    xMapPos.y=Simp_Menus::s_fMapTop+Simp_Menus::s_fMapHeight*(1.0f-(xWorldPos.z-Simp_Menus::s_fWorldBottom)/Simp_Menus::s_fWorldHeight);
    if(xMapPos.x<Simp_Menus::s_fMapLeft) xMapPos.x=Simp_Menus::s_fMapLeft;
    if(xMapPos.x>Simp_Menus::s_fMapRight) xMapPos.x=Simp_Menus::s_fMapRight;
    if(xMapPos.y>Simp_Menus::s_fMapBottom) xMapPos.y=Simp_Menus::s_fMapBottom;
    if(xMapPos.y<Simp_Menus::s_fMapTop) xMapPos.y=Simp_Menus::s_fMapTop;
    return xMapPos;
}

// Places the Bart and Homer markers on the Moh map: the active player's position, else the buddy actor's.
void Simp_Menus::MOH_MapUpdate()
{
    MOH_UpdateFlagInfo();
    bool bBartFound=false;
    bool bHomerFound=false;
    if(s_bMohMapActive) {
        Asura_Vector_3 xBartPos;
        Asura_Vector_2 xBartMapPos;
        Asura_Vector_3 xHomerPos;
        Asura_Vector_2 xHomerMapPos;
        for(Asura_Hashed_List_ConstIt<Simp_ServerEntity_Bart> xIt(&Simp_ServerEntity_Bart::s_xList);!xIt.Done();xIt.Next()) {
            const Simp_ClientEntity_Player *pxPlayer=Simp_ClientEntity_Player::FindEntity(xIt.GetCurrent()->GetGuid());
            if(pxPlayer->IsActive()) {
                xBartPos=*pxPlayer->GetCurrentPosition();
                bBartFound=true;
            }
        }
        if(!bBartFound) {
            for(Asura_Hashed_List_ConstIt<Simp_ClientActor_BuddyBart> xIt(&Simp_ClientActor_BuddyBart::s_xList);!xIt.Done();xIt.Next())
                xBartPos=*xIt.GetCurrent()->GetCurrentPosition();
        }
        xBartMapPos=MenuWorldToMapPos(xBartPos);
        for(Asura_Hashed_List_ConstIt<Simp_ServerEntity_Homer> xIt(&Simp_ServerEntity_Homer::s_xList);!xIt.Done();xIt.Next()) {
            const Simp_ClientEntity_Homer *pxHomer=Simp_ClientEntity_Homer::FindEntity(xIt.GetCurrent()->GetGuid());
            if(pxHomer->IsActive()) {
                xHomerPos=*pxHomer->GetCurrentPosition();
                bHomerFound=true;
            }
        }
        if(!bHomerFound) {
            for(Asura_Hashed_List_ConstIt<Simp_ClientActor_BuddyHomer> xIt(&Simp_ClientActor_BuddyHomer::s_xList);!xIt.Done();xIt.Next())
                xHomerPos=*xIt.GetCurrent()->GetCurrentPosition();
        }
        xHomerMapPos=MenuWorldToMapPos(xHomerPos);
        Asura_GUIMenu_Menu_Page *pxMap=Asura_GUIMenu_System::FindMenuPageByID(0x6683b7eau);   // "WII_Flag_Menu"
        if(pxMap) {
            Asura_GUIMenu_Root *pxBart=pxMap->FindContainerItemByID(0x45615f1du);
            if(pxBart) pxBart->SetLocalPos(xBartMapPos.x-32.0f,xBartMapPos.y-32.0f,0.0f);
            Asura_GUIMenu_Root *pxHomerMarker=pxMap->FindContainerItemByID(0x614ea265u);
            if(pxHomerMarker) pxHomerMarker->SetLocalPos(xHomerMapPos.x-32.0f,xHomerMapPos.y-32.0f,0.0f);
        }
    }
}

// Collects up to 20 flag objects (static, skin 0x3e18a052) that have a client object: world position, clamped map
// position and visibility. Then places the map's flag markers.
void Simp_Menus::MOH_UpdateFlagInfo()
{
    unsigned int u;
    int iCount=0;
    s_iCollectedFlagCount=0;
    if(s_bMohMapActive) {
        for(Asura_Hashed_List_ConstIt<Simp_ServerEntity_PhysicsObject> xIt(&Simp_ServerEntity_PhysicsObject::s_xList);!xIt.Done();xIt.Next()) {
            Simp_ServerEntity_PhysicsObject *pxObject=(Simp_ServerEntity_PhysicsObject *)xIt.GetCurrent();
            Simp_ClientEntity_PhysicsObject *pxClient=Simp_ClientEntity_PhysicsObject::FindEntity(pxObject->GetGuid());
            if(pxObject->IsStatic() && pxObject->m_uSkinID==0x3e18a052u && pxClient && iCount<20) {
                s_axMohFlagData[iCount].bVisible=pxClient->m_ucInvisibleFlags==0;
                Asura_Vector_3 *pxPos=pxClient->GetCurrentPosition();
                s_axMohFlagData[iCount].xWorldPos=*pxPos;
                s_axMohFlagData[iCount].xMapPos=MenuWorldToMapPos(s_axMohFlagData[iCount].xWorldPos);
                if(s_axMohFlagData[iCount].bVisible) s_iCollectedFlagCount++;
                iCount++;
            }
        }
        Asura_GUIMenu_Menu_Page *pxMap=Asura_GUIMenu_System::FindMenuPageByID(0x6683b7eau);   // "WII_Flag_Menu"
        if(pxMap) {
            for(u=0;u<20;u++) {
                Asura_GUIMenu_Root *pxFlag=pxMap->FindContainerItemByID(g_axMohMapFlagID[u]);
                if(pxFlag) pxFlag->SetLocalPos(s_axMohFlagData[u].xMapPos.x-54.0f,s_axMohFlagData[u].xMapPos.y-51.0f,0.0f);
            }
        }
    }
}

bool Simp_Menus::ConsoleCmd_InitMoHMapScreen(bool help)
{
    if(help) Asura_CommandConsole::Printf("Initialises the moh map screen.");
    else {
        s_bMohMapActive=true;
        s_fWorldTop=25.0f;
        s_fWorldLeft=-110.0f;
        s_fWorldBottom=-108.0f;
        s_fWorldRight=75.0f;
        s_fWorldWidth=s_fWorldRight-s_fWorldLeft;
        s_fWorldHeight=s_fWorldTop-s_fWorldBottom;
        s_fMapTop=106.0f;
        s_fMapLeft=69.0f;
        s_fMapBottom=373.0f;
        s_fMapRight=569.0f;
        s_fMapWidth=s_fMapRight-s_fMapLeft;
        s_fMapHeight=s_fMapBottom-s_fMapTop;
    }
    return true;
}

bool Simp_Menus::ConsoleCmd_DeInitMoHMapScreen(bool help)
{
    if(help) Asura_CommandConsole::Printf("shutsdown the moh map screen.");
    else s_bMohMapActive=false;
    return true;
}

bool Simp_Menus::ConsoleCmd_DeInitStartMenu(bool help)
{
    if(help) Asura_CommandConsole::Printf("called when the start menu shutsdown.");
    else {
        Asura_MetaMusic_System::PlayTrack(0x7ccddf6bu,true);   // "simpbeg"
        MenuSetTitleAndCallout(SIMP_MENU_TITLE_MAIN);
        Asura_GUIMenu_Menu_Page *page=Asura_GUIMenu_System::GetMenuPageByID(2739935541u);
        if(page) page->Update(0.001f);
    }
    return true;
}

bool Simp_Menus::ConsoleCmd_InitMainMenu(bool help)
{
    if(help) Asura_CommandConsole::Printf("Used to check for options data change and saves based on that.");
    else {
        MenuSetTitleAndCallout(SIMP_MENU_TITLE_MAIN);
        if(s_bAutosaveOnBackup!=s_bAutosaveOn || s_bSubtitlesOnBackup!=s_bSubtitlesOn ||
           s_fVideoOffsetXBackup!=s_fVideoOffsetX || s_fVideoOffsetYBackup!=s_fVideoOffsetY ||
           s_fAudioSfxVolumeBackup!=s_fAudioSfxVolume || s_fAudioMusicVolumeBackup!=s_fAudioMusicVolume ||
           s_fAudioVoiceVolumeBackup!=s_fAudioVoiceVolume)
            s_bForceOptionsAutosave=true;
        if(s_bForceOptionsAutosave && !Simp_LoadAndSave::IsBusy() &&
           Asura_GUIMenu_System::FindMenuPageByID(3725611750u)) {
            if(s_bAutosaveOn) {
                Simp_LoadAndSave::DoSave(true,false,false);
                Simp_LoadAndSave::DoMemCardAutosave();
            }
            s_bForceOptionsAutosave=false;
            s_bAutosaveOnBackup=s_bAutosaveOn;
            s_bSubtitlesOnBackup=s_bSubtitlesOn;
            s_fVideoOffsetXBackup=s_fVideoOffsetX;
            s_fVideoOffsetYBackup=s_fVideoOffsetY;
            s_fAudioSfxVolumeBackup=s_fAudioSfxVolume;
            s_fAudioMusicVolumeBackup=s_fAudioMusicVolume;
            s_fAudioVoiceVolumeBackup=s_fAudioVoiceVolume;
        }
        Asura_MetaMusic_System::PlayTrack(0x7cce08bdu,true);   // "simpmen"
    }
    return true;
}

// Posts each family member's collectible totals to the menu widgets (0x8009 Bart, 0x800a Homer, 0x800b Lisa, 0x800d
// Marge). 2009 is the numeric widget type.
bool Simp_Menus::ConsoleCmd_InitCollectibleTotals(bool)
{
    bool bFirstPlayerAllocated = false;
    bool bSecondPlayerAllocated = false;
    unsigned int uFirstTotal = 0;
    unsigned int uFirstNum = 0;
    unsigned int uSecondTotal = 0;
    unsigned int uSecondNum = 0;
    unsigned int uClicheTotal = Simp_Player_HUD::GetNumberOfCliches(-1);
    unsigned int uClicheNum = Simp_Player_HUD::GetNumberOfClichesFound(-1);
    Simp_Player_HUD *pxHUD;
    s_uCollectibleTotalLeftPlayer = 0;
    s_uCollectibleTotalRightPlayer = 0;
    pxHUD = Simp_HUD_System::GetCharacterHUD(0x8009);   // Bart
    if (pxHUD) {
        if (!bFirstPlayerAllocated) {
            uFirstNum = pxHUD->GetNumberOfCollectiblesFoundInLevel(-1);
            uFirstTotal = pxHUD->GetNumberOfCollectiblesInLevel(-1);
            s_uCollectibleTotalLeftPlayer = 1;
            bFirstPlayerAllocated = true;
        } else if (!bSecondPlayerAllocated) {
            uSecondNum = pxHUD->GetNumberOfCollectiblesFoundInLevel(-1);
            uSecondTotal = pxHUD->GetNumberOfCollectiblesInLevel(-1);
            s_uCollectibleTotalRightPlayer = 1;
            bSecondPlayerAllocated = true;
        }
    }
    pxHUD = Simp_HUD_System::GetCharacterHUD(0x800a);   // Homer
    if (pxHUD) {
        if (!bFirstPlayerAllocated) {
            uFirstNum = pxHUD->GetNumberOfCollectiblesFoundInLevel(-1);
            uFirstTotal = pxHUD->GetNumberOfCollectiblesInLevel(-1);
            s_uCollectibleTotalLeftPlayer = 2;
            bFirstPlayerAllocated = true;
        } else if (!bSecondPlayerAllocated) {
            uSecondNum = pxHUD->GetNumberOfCollectiblesFoundInLevel(-1);
            uSecondTotal = pxHUD->GetNumberOfCollectiblesInLevel(-1);
            s_uCollectibleTotalRightPlayer = 2;
            bSecondPlayerAllocated = true;
        }
    }
    pxHUD = Simp_HUD_System::GetCharacterHUD(0x800b);   // Lisa
    if (pxHUD) {
        if (!bFirstPlayerAllocated) {
            uFirstNum = pxHUD->GetNumberOfCollectiblesFoundInLevel(-1);
            uFirstTotal = pxHUD->GetNumberOfCollectiblesInLevel(-1);
            s_uCollectibleTotalLeftPlayer = 3;
            bFirstPlayerAllocated = true;
        } else if (!bSecondPlayerAllocated) {
            uSecondNum = pxHUD->GetNumberOfCollectiblesFoundInLevel(-1);
            uSecondTotal = pxHUD->GetNumberOfCollectiblesInLevel(-1);
            s_uCollectibleTotalRightPlayer = 3;
            bSecondPlayerAllocated = true;
        }
    }
    pxHUD = Simp_HUD_System::GetCharacterHUD(0x800d);   // Marge
    if (pxHUD) {
        if (!bFirstPlayerAllocated) {
            uFirstNum = pxHUD->GetNumberOfCollectiblesFoundInLevel(-1);
            uFirstTotal = pxHUD->GetNumberOfCollectiblesInLevel(-1);
            s_uCollectibleTotalLeftPlayer = 4;
            bFirstPlayerAllocated = true;
        } else if (!bSecondPlayerAllocated) {
            uSecondNum = pxHUD->GetNumberOfCollectiblesFoundInLevel(-1);
            uSecondTotal = pxHUD->GetNumberOfCollectiblesInLevel(-1);
            s_uCollectibleTotalRightPlayer = 4;
            bSecondPlayerAllocated = true;
        }
    }
    Asura_GUIMenu_MessagePump::PostMessage(0x0808817cu, 0xffffffffu, 0x10001, Asura_GUIMenu_Root::ASURA_GUIMENU_TYPEID_WIDGET_NUMERIC, uFirstNum);
    Asura_GUIMenu_MessagePump::PostMessage(0xd5b2e33du, 0xffffffffu, 0x10001, Asura_GUIMenu_Root::ASURA_GUIMENU_TYPEID_WIDGET_NUMERIC, uSecondNum);
    Asura_GUIMenu_MessagePump::PostMessage(0xba44fc99u, 0xffffffffu, 0x10001, Asura_GUIMenu_Root::ASURA_GUIMENU_TYPEID_WIDGET_NUMERIC, uFirstTotal);
    Asura_GUIMenu_MessagePump::PostMessage(0xc6ddf21au, 0xffffffffu, 0x10001, Asura_GUIMenu_Root::ASURA_GUIMENU_TYPEID_WIDGET_NUMERIC, uSecondTotal);
    Asura_GUIMenu_MessagePump::PostMessage(0x3ed99097u, 0xffffffffu, 0x10001, Asura_GUIMenu_Root::ASURA_GUIMENU_TYPEID_WIDGET_NUMERIC, uClicheNum);
    Asura_GUIMenu_MessagePump::PostMessage(0x810eb0f4u, 0xffffffffu, 0x10001, Asura_GUIMenu_Root::ASURA_GUIMENU_TYPEID_WIDGET_NUMERIC, uClicheTotal);
    s_bLeftPlayerCollectibleTrophy = uFirstNum == uFirstTotal;
    s_bRightPlayerCollectibleTrophy = uSecondNum == uSecondTotal;
    s_bClicheTrophy = uClicheNum == uClicheTotal;
    unsigned int uDeaths = Simp_Game_Core::s_uNumDeaths;
    int iLeastDeaths = Simp_Settings::GetPlayerProfile(0)->GetLeastDeaths();
    s_bLeastDeathsIsSet = iLeastDeaths != -1;
    s_bDeathsTrophy = iLeastDeaths == 0;
    Asura_GUIMenu_MessagePump::PostMessage(0x3a8faaadu, 0xffffffffu, 0x10001, Asura_GUIMenu_Root::ASURA_GUIMENU_TYPEID_WIDGET_NUMERIC, uDeaths);
    Asura_GUIMenu_MessagePump::PostMessage(0x626612c9u, 0xffffffffu, 0x10001, Asura_GUIMenu_Root::ASURA_GUIMENU_TYPEID_WIDGET_NUMERIC, iLeastDeaths);
    return true;
}

bool Simp_Menus::ConsoleCmd_DeInitCollectibleTotals(bool) { return true; }

// Fills the two Things To Do pages: active numbered objectives sorted by number, then the unnumbered (-1) ones,
// max 10. Completed ones mark their line.
// NOTE: an upper-cased copy of the level name is made and freed without being used, as in the original.
bool Simp_Menus::ConsoleCmd_InitTTDScreen(bool help)
{
    if(help) Asura_CommandConsole::Printf("Initialises the Things To Do screen.");
    else {
        Asura_String xLevel(DefaultFileToLoad ? DefaultFileToLoad : Simp_Settings::s_acLevelName);
        Asura_StringUtil::MakeUppercase(xLevel.Buffer);
        for(int i=0;i<10;i++) g_axTDDLineID[i].active=false;
        Asura_GUIMenu_Menu_Page *pxFirst=Asura_GUIMenu_System::FindMenuPageByID(0xfb365875u);   // "Gen_TTD"
        Asura_GUIMenu_Menu_Page *pxSecond=Asura_GUIMenu_System::FindMenuPageByID(0x7021ae8u);
        if(pxFirst && pxSecond) {
            Simp_ClientEntity_Objective *apxObjectives[10];
            unsigned int uCount=0;
            Asura_List_Node<Simp_ClientEntity_Objective> **ppxHead=&Simp_ClientEntity_Objective::s_xSortedList.m_pxHead;
            Asura_List_Node<Simp_ClientEntity_Objective> *pxNode=*ppxHead;
            Simp_ClientEntity_Objective **ppxSlot=apxObjectives;
            while(pxNode) {
                Simp_ClientEntity_Objective *pxObjective=pxNode->m_pxObject;
                if(pxObjective && pxObjective->m_bActive && pxObjective->m_iObjectiveNumber>0 && uCount<10) {
                    *ppxSlot++=pxObjective;
                    uCount++;
                }
                pxNode=pxNode ? pxNode->m_pxNext : *ppxHead;
            }
            for(unsigned int i=0;i<uCount;i++) {
                for(unsigned int j=0;j<uCount-1;j++) {
                    if(apxObjectives[j]->m_iObjectiveNumber>apxObjectives[j+1]->m_iObjectiveNumber) {
                        Simp_ClientEntity_Objective *pxSwap=apxObjectives[j+1];
                        apxObjectives[j+1]=apxObjectives[j];
                        apxObjectives[j]=pxSwap;
                    }
                }
            }
            ppxHead=&Simp_ClientEntity_Objective::s_xSortedList.m_pxHead;
            pxNode=*ppxHead;
            ppxSlot=&apxObjectives[uCount];
            while(pxNode) {
                Simp_ClientEntity_Objective *pxObjective=pxNode->m_pxObject;
                if(pxObjective && pxObjective->m_bActive && pxObjective->m_iObjectiveNumber==-1 && uCount<10) {
                    *ppxSlot++=pxObjective;
                    uCount++;
                }
                pxNode=pxNode ? pxNode->m_pxNext : *ppxHead;
            }
            for(unsigned int i=0;i<uCount;i++) {
                if(apxObjectives[i]) {
                    if(apxObjectives[i]->m_eState==Simp_ClientEntity_Objective::COMPLETE) g_axTDDLineID[i].active=true;
                    Asura_GUIMenu_Element_Text *pxText;
                    if(i<5) pxText=(Asura_GUIMenu_Element_Text *)pxFirst->FindContainerItemByID(g_axTDDLineID[i].id);
                    else pxText=(Asura_GUIMenu_Element_Text *)pxSecond->FindContainerItemByID(g_axTDDLineID[i].id);
                    if(pxText) {
                        pxText->m_uTextPageHash=apxObjectives[i]->GetObjectiveLocalisedPageID();
                        pxText->SetTextID(apxObjectives[i]->m_uTextID);
                    }
                }
            }
        }
    }
    return true;
}

// Opens the second Things To Do page if more than five objectives are listed (else the alternative page) and closes
// the first.
bool Simp_Menus::ConsoleCmd_OpenTTDScreen2(bool help)
{
    if(help) Asura_CommandConsole::Printf("Opens the second ttd screen.");
    else {
        Simp_ClientEntity_Objective *apxObjectives[10];
        unsigned int uCount=0;
        Asura_List_Node<Simp_ClientEntity_Objective> **ppxHead=&Simp_ClientEntity_Objective::s_xSortedList.m_pxHead;
        Asura_List_Node<Simp_ClientEntity_Objective> *pxNode=*ppxHead;
        Simp_ClientEntity_Objective **ppxSlot=apxObjectives;
        while(pxNode) {
            Simp_ClientEntity_Objective *pxObjective=pxNode->m_pxObject;
            if(pxObjective && pxObjective->m_bActive && pxObjective->m_iObjectiveNumber>0 && uCount<10) {
                *ppxSlot++=pxObjective;
                uCount++;
            }
            pxNode=pxNode ? pxNode->m_pxNext : *ppxHead;
        }
        for(unsigned int i=0;i<uCount;i++) {
            for(unsigned int j=0;j<uCount-1;j++) {
                if(apxObjectives[j]->m_iObjectiveNumber>apxObjectives[j+1]->m_iObjectiveNumber) {
                    Simp_ClientEntity_Objective *pxSwap=apxObjectives[j+1];
                    apxObjectives[j+1]=apxObjectives[j];
                    apxObjectives[j]=pxSwap;
                }
            }
        }
        ppxHead=&Simp_ClientEntity_Objective::s_xSortedList.m_pxHead;
        pxNode=*ppxHead;
        ppxSlot=&apxObjectives[uCount];
        while(pxNode) {
            Simp_ClientEntity_Objective *pxObjective=pxNode->m_pxObject;
            if(pxObjective && pxObjective->m_bActive && pxObjective->m_iObjectiveNumber==-1 && uCount<10) {
                *ppxSlot++=pxObjective;
                uCount++;
            }
            pxNode=pxNode ? pxNode->m_pxNext : *ppxHead;
        }
        if(uCount>5) {
            Asura_GUIMenu_System::OpenMenuPage(0x7021ae8u,true,true);
            Asura_GUIMenu_System::CloseMenuPage(0xfb365875u);   // "Gen_TTD"
        }
        else {
            Asura_GUIMenu_System::OpenMenuPage(0x2f82352bu,true,true);   // "CollectibleTotals"
            Asura_GUIMenu_System::CloseMenuPage(0xfb365875u);   // "Gen_TTD"
        }
    }
    return true;
}

bool Simp_Menus::ConsoleCmd_ResetToLastCheckpoint(bool help)
{
    if(help) {
        Asura_CommandConsole::Printf("will reset the player to the last checkpoint hit in a level.");
        Asura_CommandConsole::Printf("this function is called by the nelson munce(haha) checkpoint menu.");
    } else {
        g_bIsLoadingCheckpointData=true;
        Simp_LoadAndSave::DoLoad((unsigned int)(Simp_Settings::s_eGameType-5)>3);
        Simp_Player_HUD::NotifyHUDOfCheckpointLoaded(true);
        g_bIsLoadingCheckpointData=false;
        Simp_Game_Core::SetFadeAvailable(true);
        Simp_Game_Core::s_bRequestDeathFail=false;
        Simp_Game_Core::s_fDeathFailTimer=0.0f;
    }
    return true;
}


void Simp_Menus::UpdateInteriorUnlockedFlags()
{
    Simp_PlayerProfile *profile=Simp_Settings::GetPlayerProfile(0);
    s_bInteriorUnlocked[0]=false;
    s_bInteriorUnlocked[1]=false;
    s_bInteriorUnlocked[2]=false;
    s_bInteriorUnlocked[3]=false;
    s_bInteriorUnlocked[4]=false;
    if(profile->IsLevelComplete(2)) s_bInteriorUnlocked[0]=true;
    if(profile->IsLevelComplete(4)) s_bInteriorUnlocked[1]=true;
    if(profile->IsLevelComplete(8)) s_bInteriorUnlocked[2]=true;
    if(profile->IsLevelComplete(7)) s_bInteriorUnlocked[3]=true;
    if(profile->IsLevelComplete(14)) s_bInteriorUnlocked[4]=true;
}

// Lays out the cliche screen: the five carousel positions, every item's size, the unlocked flags (profile bits, or
// the unlock-all cheat) and the unlocked count text.
bool Simp_Menus::ConsoleCmd_InitClicheScreen(bool help)
{
    if(help) Asura_CommandConsole::Printf("Sets up the data for the Cliche Screen.");
    else {
        s_eTitleType=SIMP_MENU_TITLE_NONE;
        s_eCalloutDisplay=7;
        s_bClicheUpdate=true;
        Asura_GUIMenu_Menu_Page *pxPage=Asura_GUIMenu_System::FindMenuPageByID(0x775ce47u);
        Asura_GUIMenu_Element_Base *pxCentre=(Asura_GUIMenu_Element_Base *)pxPage->FindContainerObject(0x124b5807u);
        Asura_GUIMenu_Element_Base *pxLeft=(Asura_GUIMenu_Element_Base *)pxPage->FindContainerObject(0x124b5808u);
        Asura_GUIMenu_Element_Base *pxRight=(Asura_GUIMenu_Element_Base *)pxPage->FindContainerObject(0x124b5809u);
        s_axClichePos[1]=pxCentre->GetLocalPos();
        s_axClichePos[2]=pxLeft->GetLocalPos();
        s_axClichePos[3]=pxRight->GetLocalPos();
        Asura_GUIMenu_Dims xSmall=pxCentre->GetDims();
        Asura_GUIMenu_Dims xLarge=pxLeft->GetDims();
        s_axClichePos[0].x=-xSmall.width;
        s_axClichePos[0].y=s_axClichePos[1].y;
        s_axClichePos[0].z=0.0f;
        s_axClichePos[4].x=s_ePlatform==SIMP_MENU_PLATFORM_PC ? 640.0f : (float)Asura_Viewport::Width;
        s_axClichePos[4].y=s_axClichePos[3].y;
        s_axClichePos[4].z=0.0f;
        s_fClicheScaleMax=xLarge.width/xSmall.width-1.0f;
        // NOTE: this off-screen position is unused, as in the original.
        Asura_Vector_3 xOffscreenPos(-512.0f,0.0f,0.0f);
        Simp_PlayerProfile *pxProfile=Simp_Settings::GetPlayerProfile(0);
        float fHeight=xSmall.height;
        int iUnlocked=0;
        for(unsigned int i=0;i<31;i++) {
            if(i<sizeof(g_axClicheList)/sizeof(g_axClicheList[0]) && pxPage) {
                g_axClicheList[i].pxGroup=pxPage->FindContainerItemByID(g_axClicheList[i].uID);
                g_axClicheList[i].pxLocked=(Asura_GUIMenu_Element_Image *)pxPage->FindContainerItemByID(g_axClicheList[i].uLockID);
                g_axClicheList[i].pxUnlocked=(Asura_GUIMenu_Element_Image *)pxPage->FindContainerItemByID(g_axClicheList[i].uUnlockID);
                g_axClicheList[i].pxLocked->SetDims(xSmall.width,fHeight);
                g_axClicheList[i].pxUnlocked->SetDims(xSmall.width,fHeight);
                g_axClicheList[i].fWidth=xSmall.width;
                g_axClicheList[i].fHeight=fHeight;
            }
            bool bUnlocked=true;
            if(Simp_PlayerProfile::IsBitSet(pxProfile->m_aucCliche,i+1,40)==false && s_abCheatActive[1]==false) bUnlocked=false;
            s_abClicheUnlocked[i]=bUnlocked;
            if(bUnlocked) iUnlocked++;
        }
        s_iClicheCurrent=0;
        s_fClicheOutgoingScaleAdd=1.0f;
        s_fClicheIncommingScaleAdd=1.0f+s_fClicheScaleMax;
        Asura_GUIMenu_Dims xDims={g_axClicheList[0].fWidth*(1.0f+s_fClicheScaleMax),
                                  g_axClicheList[0].fHeight*(1.0f+s_fClicheScaleMax)};
        g_axClicheList[0].pxLocked->SetDims(xDims);
        g_axClicheList[0].pxUnlocked->SetDims(xDims);
        s_fScroll=0.0f;
        s_fScrollDir=0.0f;
        Asura_Vector_3 xOffscreen(-512.0f,0.0f,0.0f);
        for(int i=0;i<31;i++) g_axClicheList[i].pxGroup->SetLocalPos(xOffscreen);
        Cliche_UpdateTextDetails(s_iClicheCurrent);
        Asura_GUIMenu_Element_Text *pxCount=(Asura_GUIMenu_Element_Text *)pxPage->FindContainerItemByID(0xc34406f4u);
        if(pxCount) {
            wchar_t awcText[128];
            Asura_PrintfToBfr(awcText,L"%s%d",128,true,
                              Asura_HashedLocalisedText::GetString(pxCount->m_uTextPageHash,0xbdebd0a5u),iUnlocked);   // "MENU_CLICHE_TOTAL"
            pxCount->SetText(awcText);
        }
    }
    return true;
}

bool Simp_Menus::ConsoleCmd_DeInitClicheScreen(bool help)
{
    if(help) Asura_CommandConsole::Printf("shutdown the Cliche Screen.");
    else {
        s_bClicheUpdate=false;
        for(unsigned int i=0;i<31;++i) {
            Asura_GUIMenu_Dims dims={g_axClicheList[i].fWidth,g_axClicheList[i].fHeight};
            g_axClicheList[i].pxLocked->SetDims(dims);
            g_axClicheList[i].pxUnlocked->SetDims(dims);
        }
    }
    return true;
}

// Cliche carousel scroll. Left/right starts a scroll (sound 3, or 4 at either end). Five visible slots filled from
// the current item; positions tween between carousel stops, items fade over the outer 50 units, incoming/outgoing
// items scale.
void Simp_Menus::Cliche_Update()
{
    Asura_Vector_3 xOffscreen(-512.0f,0.0f,0.0f);
    bool bScrolledLeft=false;
    bool bScrolledRight=false;
    if(s_bClicheUpdate==true) {
        int iCurrent=s_iClicheCurrent;
        unsigned int uInput=Asura_GUIMenu_System::s_uButtonInput;
        s_iClicheDisplayCurrent=s_iClicheCurrent+1;
        if(0.0f==s_fScrollDir) {
            if(uInput & 8) {
                s_iClicheCurrent=iCurrent+1;
                s_fScrollDir=-1.0f;
                s_fScroll=1.0f;
                if(s_iClicheCurrent>=31) {
                    s_iClicheCurrent=30;
                    s_fScrollDir=0.0f;
                    s_fScroll=0.0f;
                    Asura_GUIMenu_Audio::Play(ASURA_GUIMENU_AUDIO_TYPE_FAILURE);
                }
                else Asura_GUIMenu_Audio::Play(ASURA_GUIMENU_AUDIO_TYPE_ON_VALUE_CHANGE);
                Cliche_UpdateTextDetails(s_iClicheCurrent);
            }
            else if(uInput & 4) {
                s_fScrollDir=1.0f;
                s_iClicheCurrent=iCurrent-1;
                s_fScroll=0.0f;
                if(s_iClicheCurrent<0) {
                    s_iClicheCurrent=0;
                    s_fScrollDir=0.0f;
                    s_fScroll=0.0f;
                    Asura_GUIMenu_Audio::Play(ASURA_GUIMENU_AUDIO_TYPE_FAILURE);
                }
                else Asura_GUIMenu_Audio::Play(ASURA_GUIMENU_AUDIO_TYPE_ON_VALUE_CHANGE);
                Cliche_UpdateTextDetails(s_iClicheCurrent);
            }
        }
        int i;
        int iSlot=s_iClicheCurrent==1 ? 1 : 2;
        int iFirst=s_iClicheCurrent-2;
        iSlot=s_iClicheCurrent>=2 ? 0 : iSlot;
        iFirst=s_iClicheCurrent==0 ? 0 : iFirst;
        if(s_iClicheCurrent==1) iFirst=s_iClicheCurrent-1;
        for(int i=0;i<5;i++) {
            s_apxClicheItems[i]=0;
            s_axClicheScrollPos[i].x=-512.0f;
            s_axClicheScrollPos[i].y=-512.0f;
        }
        Asura_RGBA xHidden(1.0f,1.0f,1.0f,0.0f);
        for(i=0;i<31;i++) {
            g_axClicheList[i].pxGroup->SetLocalPos(xOffscreen);
            g_axClicheList[i].pxLocked->SetColour(&xHidden);
            g_axClicheList[i].pxUnlocked->SetColour(&xHidden);
            if(i>=iFirst) {
                s_apxClicheItems[iSlot]=&g_axClicheList[i];
                iSlot++;
                if(iSlot>4) break;
            }
        }
        if(s_fScrollDir<0.0f) {
            for(int i=0;i<4;i++) Movies_PosTween(&s_axClicheScrollPos[i],&s_axClichePos[i+1],&s_axClichePos[i],s_fScroll);
            s_fClicheIncommingScaleAdd=(1.0f-s_fScroll)*s_fClicheScaleMax;
            s_fClicheOutgoingScaleAdd=s_fScroll*s_fClicheScaleMax;
            s_fScroll+=5.0f*(Asura_Timers::s_fFrameTime*s_fScrollDir);
            if(s_fScroll<0.0f) {
                s_fScroll=0.0f;
                bScrolledLeft=true;
                s_fScrollDir=0.0f;
                s_fClicheIncommingScaleAdd=s_fClicheScaleMax;
                s_fClicheOutgoingScaleAdd=0.0f;
            }
        }
        else if(s_fScrollDir>0.0f) {
            for(int i=1;i<5;i++) Movies_PosTween(&s_axClicheScrollPos[i],&s_axClichePos[i],&s_axClichePos[i-1],s_fScroll);
            s_fClicheIncommingScaleAdd=s_fScroll*s_fClicheScaleMax;
            s_fClicheOutgoingScaleAdd=(1.0f-s_fScroll)*s_fClicheScaleMax;
            s_fScroll+=5.0f*(Asura_Timers::s_fFrameTime*s_fScrollDir);
            if(s_fScroll>1.0f) {
                s_fScroll=1.0f;
                bScrolledRight=true;
                s_fScrollDir=0.0f;
                s_fClicheIncommingScaleAdd=s_fClicheScaleMax;
                s_fClicheOutgoingScaleAdd=0.0f;
            }
        }
        Asura_Vector_3 *pxPos=0.0f!=s_fScrollDir ? s_axClicheScrollPos : s_axClichePos;
        Asura_RGBA xColour(1.0f,1.0f,1.0f,0.0f);
        float fLeft=s_axClichePos[1].x-50.0f;
        float fRight=50.0f+s_axClichePos[3].x;
        Simp_Trophy_Item *pxItem;
        for(int i=0;i<5;i++,pxPos++) {
            pxItem=s_apxClicheItems[i];
            if(pxItem) {
                pxItem->pxGroup->SetLocalPos(*pxPos);
                if(pxPos->x<fLeft || pxPos->x>fRight) xColour.m_fA=0.0f;
                else if(pxPos->x>=fLeft && pxPos->x<=s_axClichePos[1].x) xColour.m_fA=(pxPos->x-fLeft)/50.0f;
                else if(pxPos->x>=s_axClichePos[3].x && pxPos->x<=fRight) xColour.m_fA=(fRight-pxPos->x)/50.0f;
                else xColour.m_fA=1.0f;
                pxItem->pxLocked->SetColour(&xColour);
                pxItem->pxUnlocked->SetColour(&xColour);
            }
        }
        if(s_fScrollDir<0.0f || bScrolledLeft==true) {
            Asura_GUIMenu_Dims xDims;
            if(s_apxClicheItems[2]) {
                xDims.width=s_apxClicheItems[2]->fWidth*(1.0f+s_fClicheIncommingScaleAdd);
                xDims.height=s_apxClicheItems[2]->fHeight*(1.0f+s_fClicheIncommingScaleAdd);
                s_apxClicheItems[2]->pxLocked->SetDims(&xDims);
                s_apxClicheItems[2]->pxUnlocked->SetDims(&xDims);
            }
            if(s_apxClicheItems[1]) {
                xDims.width=s_apxClicheItems[1]->fWidth*(1.0f+s_fClicheOutgoingScaleAdd);
                xDims.height=s_apxClicheItems[1]->fHeight*(1.0f+s_fClicheOutgoingScaleAdd);
                s_apxClicheItems[1]->pxLocked->SetDims(&xDims);
                s_apxClicheItems[1]->pxUnlocked->SetDims(&xDims);
            }
        }
        else if(s_fScrollDir>0.0f || bScrolledRight==true) {
            Asura_GUIMenu_Dims xDims;
            if(s_apxClicheItems[2]) {
                xDims.width=s_apxClicheItems[2]->fWidth*(1.0f+s_fClicheIncommingScaleAdd);
                xDims.height=s_apxClicheItems[2]->fHeight*(1.0f+s_fClicheIncommingScaleAdd);
                s_apxClicheItems[2]->pxLocked->SetDims(&xDims);
                s_apxClicheItems[2]->pxUnlocked->SetDims(&xDims);
            }
            if(s_apxClicheItems[3]) {
                xDims.width=s_apxClicheItems[3]->fWidth*(1.0f+s_fClicheOutgoingScaleAdd);
                xDims.height=s_apxClicheItems[3]->fHeight*(1.0f+s_fClicheOutgoingScaleAdd);
                s_apxClicheItems[3]->pxLocked->SetDims(&xDims);
                s_apxClicheItems[3]->pxUnlocked->SetDims(&xDims);
            }
        }
    }
}

// Cliche screen title + description for one item. Unlocked: localised name and description (hash names
// FE_Clich<e-acute>_NN / FE_Clich<e-acute>Desc_NN, Latin-1). Locked: locked text plus the unlocking level, empty
// description.
void Simp_Menus::Cliche_UpdateTextDetails(unsigned int uIndex)
{
    Asura_GUIMenu_Menu_Page *pxPage=Asura_GUIMenu_System::GetMenuPageByID(0x775ce47u);
    if(pxPage) {
        Asura_GUIMenu_Element_Text *pxTitle=(Asura_GUIMenu_Element_Text *)pxPage->FindContainerItemByID(0xf541594u);
        Asura_GUIMenu_Element_Text *pxDesc=(Asura_GUIMenu_Element_Text *)pxPage->FindContainerItemByID(0x5be85559u);
        if(pxTitle) {
            if(!s_abClicheUnlocked[uIndex]) {
                wchar_t *pwcLevel=Asura_HashedLocalisedText::GetString(pxTitle->m_uTextPageHash,g_auClicheLevelList[uIndex]);
                wchar_t *pwcLocked=Asura_HashedLocalisedText::GetString(pxTitle->m_uTextPageHash,0xf906a2b4u);   // "MENU_CLICHE_LOCATION"
                wchar_t awcText[256];
                Asura_PrintfToBfr(awcText,L"%s%s",256,true,pwcLocked,pwcLevel);
                pxTitle->SetText(awcText);
                if(pxDesc) pxDesc->SetText(Asura_String(""));
            }
            else {
                char acHashName[32];
                Asura_PrintfToBfr(acHashName,"FE_Clich\xe9_%02d",32,true,uIndex+1);
                unsigned int uTitlePage=pxTitle->m_uTextPageHash;
                pxTitle->SetText(Asura_HashedLocalisedText::GetString(uTitlePage,Asura_GetHashID(acHashName)));
                if(pxDesc) {
                    Asura_PrintfToBfr(acHashName,"FE_Clich\xe9" "Desc_%02d",32,true,uIndex+1);
                    unsigned int uDescPage=pxTitle->m_uTextPageHash;
                    pxDesc->SetText(Asura_HashedLocalisedText::GetString(uDescPage,Asura_GetHashID(acHashName)));
                }
            }
        }
    }
}

void Simp_Menus::SyncOptionSettings()
{
    s_bAutosaveOnBackup=s_bAutosaveOn;
    s_bSubtitlesOnBackup=s_bSubtitlesOn;
    s_fVideoOffsetXBackup=s_fVideoOffsetX;
    s_fVideoOffsetYBackup=s_fVideoOffsetY;
    s_fAudioSfxVolumeBackup=s_fAudioSfxVolume;
    s_fAudioMusicVolumeBackup=s_fAudioMusicVolume;
    s_fAudioVoiceVolumeBackup=s_fAudioVoiceVolume;
}

void Simp_Menus::SetVibrateOn(unsigned int player,bool enabled)
{
    switch(player) {
    case 1: s_bControlsP1VibrateOn=enabled; break;
    case 2: s_bControlsP2VibrateOn=enabled; break;
    }
}

void Simp_Menus::SetInvertXOn(unsigned int player,bool enabled)
{
    switch(player) {
    case 1: s_bControlsP1InvertX=enabled; break;
    case 2: s_bControlsP2InvertX=enabled; break;
    }
    Options_UpdateCameraMultipliers(player);
}

void Simp_Menus::SetInvertYOn(unsigned int player,bool enabled)
{
    switch(player) {
    case 1: s_bControlsP1InvertY=enabled; break;
    case 2: s_bControlsP2InvertY=enabled; break;
    }
    Options_UpdateCameraMultipliers(player);
}

void Simp_Menus::SetControlSensiX(unsigned int player,float sensitivity)
{
    switch(player) {
    case 1: s_fControlsP1SensiX=sensitivity; break;
    case 2: s_fControlsP2SensiX=sensitivity; break;
    }
    Options_UpdateCameraMultipliers(player);
}

void Simp_Menus::SetControlSensiY(unsigned int player,float sensitivity)
{
    switch(player) {
    case 1: s_fControlsP1SensiY=sensitivity; break;
    case 2: s_fControlsP2SensiY=sensitivity; break;
    }
    Options_UpdateCameraMultipliers(player);
}

bool Simp_Menus::IsVibrateOn(unsigned int player)
{
    bool result=false;
    switch(player) {
    case 1: result=s_bControlsP1VibrateOn; break;
    case 2: result=s_bControlsP2VibrateOn; break;
    }
    return result;
}

bool Simp_Menus::IsInvertXOn(unsigned int player)
{
    bool result=false;
    switch(player) {
    case 1: result=s_bControlsP1InvertX; break;
    case 2: result=s_bControlsP2InvertX; break;
    }
    return result;
}

bool Simp_Menus::IsInvertYOn(unsigned int player)
{
    bool result=false;
    switch(player) {
    case 1: result=s_bControlsP1InvertY; break;
    case 2: result=s_bControlsP2InvertY; break;
    }
    return result;
}

float Simp_Menus::GetControlSensiX(unsigned int player)
{
    float result=0.0f;
    switch(player) {
    case 1: result=s_fControlsP1SensiX; break;
    case 2: result=s_fControlsP2SensiX; break;
    }
    return result;
}

float Simp_Menus::GetControlSensiY(unsigned int player)
{
    float result=0.0f;
    switch(player) {
    case 1: result=s_fControlsP1SensiY; break;
    case 2: result=s_fControlsP2SensiY; break;
    }
    return result;
}

float Simp_Menus::GetCameraHorzMultiplier(unsigned int player)
{
    float result=0.0f;
    switch(player) {
    case 1: result=s_fCameraP1HorzMultiplier; break;
    case 2: result=s_fCameraP2HorzMultiplier; break;
    }
    return result;
}

float Simp_Menus::GetCameraVertMultiplier(unsigned int player)
{
    float result=0.0f;
    switch(player) {
    case 1: result=s_fCameraP1VertMultiplier; break;
    case 2: result=s_fCameraP2VertMultiplier; break;
    }
    return result;
}

// Movies carousel layout (same as the cliche screen). Rebuilds the unlocked movie list (completed episode or the
// cheat), sizes the first unlocked movie, moves every item off screen.
bool Simp_Menus::ConsoleCmd_InitMoviesScreen(bool help)
{
    if(help) Asura_CommandConsole::Printf("Sets up the data for the Movies Screen.");
    else {
        Asura_GUIMenu_Menu_Page *pxPage=Asura_GUIMenu_System::FindMenuPageByID(0x479fb34u);
        Asura_GUIMenu_Element_Base *pxCentre=(Asura_GUIMenu_Element_Base *)pxPage->FindContainerObject(0x7f4367au);
        Asura_GUIMenu_Element_Base *pxLeft=(Asura_GUIMenu_Element_Base *)pxPage->FindContainerObject(0x7f4367bu);
        Asura_GUIMenu_Element_Base *pxRight=(Asura_GUIMenu_Element_Base *)pxPage->FindContainerObject(0x7f4367cu);
        s_axMoviePos[1]=pxCentre->GetLocalPos();
        s_axMoviePos[2]=pxLeft->GetLocalPos();
        s_axMoviePos[3]=pxRight->GetLocalPos();
        Asura_GUIMenu_Dims xSmall=pxCentre->GetDims();
        Asura_GUIMenu_Dims xLarge=pxLeft->GetDims();
        s_axMoviePos[0].x=-xSmall.width;
        s_axMoviePos[0].y=s_axMoviePos[1].y;
        s_axMoviePos[0].z=0.0f;
        s_axMoviePos[4].x=s_ePlatform==SIMP_MENU_PLATFORM_PC ? 640.0f : (float)Asura_Viewport::Width;
        s_axMoviePos[4].y=s_axMoviePos[3].y;
        s_axMoviePos[4].z=0.0f;
        s_fMovieScaleMax=xLarge.width/xSmall.width-1.0f;
        MenuSetTitleAndCallout(SIMP_MENU_TITLE_NONE);
        s_bMoviesUpdate=true;
        // NOTE: this off-screen position is unused, as in the original.
        Asura_Vector_3 xOffscreenPos(-512.0f,0.0f,0.0f);
        MenuClearUnlockedMovies();
        Simp_PlayerProfile *pxProfile=Simp_Settings::GetPlayerProfile(0);
        float fHeight=xSmall.height;
        for(int i=36;i>=0;i--) {
            unsigned int uIndex=i;
            if(uIndex<sizeof(g_axMoviesList)/sizeof(g_axMoviesList[0]) && pxPage) {
                g_axMoviesList[uIndex].element=(Asura_GUIMenu_Element_Base *)pxPage->FindContainerItemByID(g_axMoviesList[uIndex].elementHash);
                g_axMoviesList[uIndex].element->SetDims(xSmall.width,fHeight);
                g_axMoviesList[uIndex].originalDims.width=xSmall.width;
                g_axMoviesList[uIndex].originalDims.height=fHeight;
            }
            if(pxProfile->IsLevelComplete(g_axMoviesList[i].episode-1) || s_abCheatActive[0]) {
                Asura_List_Node<Simp_Movie_Item> *pxNode=!g_xMoviesUnlocked.m_pMemSupplyFuncPtr ?
                    (Asura_List_Node<Simp_Movie_Item> *)malloc(sizeof(Asura_List_Node<Simp_Movie_Item>)) :
                    (Asura_List_Node<Simp_Movie_Item> *)g_xMoviesUnlocked.m_pMemSupplyFuncPtr();
                pxNode->m_pxObject=&g_axMoviesList[i];
                Asura_List_Node<Simp_Movie_Item> *pxHead=g_xMoviesUnlocked.m_pxHead;
                pxNode->m_pxNext=pxHead;
                pxNode->m_pxPrev=0;
                if(pxHead) pxHead->m_pxPrev=pxNode;
                else g_xMoviesUnlocked.m_pxTail=pxNode;
                g_xMoviesUnlocked.m_pxHead=pxNode;
                g_xMoviesUnlocked.m_iNumEntries++;
            }
        }
        s_eCalloutDisplay=g_xMoviesUnlocked.m_iNumEntries>0 ? 10 : 7;
        s_iMoviesCurrent=0;
        if(g_xMoviesUnlocked.m_iNumEntries>0) {
            Simp_Movie_Item *pxItem=MenuMovieAt(g_xMoviesUnlocked,s_iMoviesCurrent);
            s_fMoviesOutgoingScaleAdd=1.0f;
            s_fMoviesIncommingScaleAdd=1.0f+s_fMovieScaleMax;
            Asura_GUIMenu_Dims xDims={pxItem->originalDims.width*(1.0f+s_fMovieScaleMax),
                                      pxItem->originalDims.height*(1.0f+s_fMovieScaleMax)};
            pxItem->element->SetDims(xDims);
        }
        else s_iMoviesDisplayCurrent=0;
        s_fScroll=0.0f;
        s_fScrollDir=0.0f;
        Asura_Vector_3 xOffscreen(-512.0f,0.0f,0.0f);
        for(int i=0;i<37;i++) g_axMoviesList[i].element->SetLocalPos(xOffscreen);
        Movies_UpdateTextDetails(s_iMoviesCurrent);
    }
    return true;
}

bool Simp_Menus::ConsoleCmd_DeInitMoviesScreen(bool help)
{
    if(help) Asura_CommandConsole::Printf("shutdown the Movies Screen.");
    else {
        s_bMoviesUpdate=false;
        Simp_Movie_Item *item=g_axMoviesList;
        for(unsigned int i=0;i<37;++i,++item) {
            Asura_GUIMenu_Dims dims={item->originalDims.width,item->originalDims.height};
            item->element->SetDims(dims);
        }
        MenuClearUnlockedMovies();
    }
    return true;
}

// Movies carousel update. Same scheme as Cliche_Update but over the unlocked-movie list: left/right input, the five
// visible slots, position tweens, a 20-unit fade and the incoming/outgoing scale.
void Simp_Menus::Movies_Update()
{
    Asura_Vector_3 xOffscreen(-512.0f,0.0f,0.0f);
    int iCount=g_xMoviesUnlocked.m_iNumEntries;
    bool bScrolledLeft=false;
    bool bScrolledRight=false;
    if(s_bMoviesUpdate==true && iCount>0) {
        unsigned int uInput=Asura_GUIMenu_System::s_uButtonInput;
        s_iMoviesDisplayCurrent=MenuMovieAt(g_xMoviesUnlocked,s_iMoviesCurrent)->episode;
        if(0.0f==s_fScrollDir) {
            if(uInput & 8) {
                s_iMoviesCurrent++;
                s_fScrollDir=-1.0f;
                s_fScroll=1.0f;
                if(s_iMoviesCurrent>=iCount) {
                    s_iMoviesCurrent=iCount-1;
                    s_fScrollDir=0.0f;
                    s_fScroll=0.0f;
                    Asura_GUIMenu_Audio::Play(ASURA_GUIMENU_AUDIO_TYPE_FAILURE);
                }
                else Asura_GUIMenu_Audio::Play(ASURA_GUIMENU_AUDIO_TYPE_ON_VALUE_CHANGE);
                Movies_UpdateTextDetails(s_iMoviesCurrent);
            }
            else if(uInput & 4) {
                s_fScrollDir=1.0f;
                s_iMoviesCurrent--;
                s_fScroll=0.0f;
                if(s_iMoviesCurrent<0) {
                    s_iMoviesCurrent=0;
                    s_fScrollDir=0.0f;
                    s_fScroll=0.0f;
                    Asura_GUIMenu_Audio::Play(ASURA_GUIMENU_AUDIO_TYPE_FAILURE);
                }
                else Asura_GUIMenu_Audio::Play(ASURA_GUIMENU_AUDIO_TYPE_ON_VALUE_CHANGE);
                Movies_UpdateTextDetails(s_iMoviesCurrent);
            }
        }
        int i;
        int iSlot=s_iMoviesCurrent==1 ? 1 : 2;
        int iFirst=s_iMoviesCurrent-2;
        iSlot=s_iMoviesCurrent>=2 ? 0 : iSlot;
        iFirst=s_iMoviesCurrent==0 ? 0 : iFirst;
        if(s_iMoviesCurrent==1) iFirst=s_iMoviesCurrent-1;
        for(int i=0;i<5;i++) {
            s_apxMovieItems[i]=0;
            s_axMovieScrollPos[i].x=-512.0f;
            s_axMovieScrollPos[i].y=-512.0f;
        }
        Asura_RGBA xHidden(1.0f,1.0f,1.0f,0.0f);
        for(i=0;i<iCount;i++) {
            Simp_Movie_Item *pxItem=MenuMovieAt(g_xMoviesUnlocked,i);
            pxItem->element->SetLocalPos(xOffscreen);
            pxItem->element->SetColour(&xHidden);
            if(i>=iFirst) {
                s_apxMovieItems[iSlot]=pxItem;
                iSlot++;
                if(iSlot>4) break;
            }
        }
        if(s_fScrollDir<0.0f) {
            for(int i=0;i<4;i++) Movies_PosTween(&s_axMovieScrollPos[i],&s_axMoviePos[i+1],&s_axMoviePos[i],s_fScroll);
            s_fMoviesIncommingScaleAdd=(1.0f-s_fScroll)*s_fMovieScaleMax;
            s_fMoviesOutgoingScaleAdd=s_fScroll*s_fMovieScaleMax;
            s_fScroll+=5.0f*(Asura_Timers::s_fFrameTime*s_fScrollDir);
            if(s_fScroll<0.0f) {
                s_fScroll=0.0f;
                bScrolledLeft=true;
                s_fScrollDir=0.0f;
                s_fMoviesIncommingScaleAdd=s_fMovieScaleMax;
                s_fMoviesOutgoingScaleAdd=0.0f;
            }
        }
        else if(s_fScrollDir>0.0f) {
            for(int i=1;i<5;i++) Movies_PosTween(&s_axMovieScrollPos[i],&s_axMoviePos[i],&s_axMoviePos[i-1],s_fScroll);
            s_fMoviesIncommingScaleAdd=s_fScroll*s_fMovieScaleMax;
            s_fMoviesOutgoingScaleAdd=(1.0f-s_fScroll)*s_fMovieScaleMax;
            s_fScroll+=5.0f*(Asura_Timers::s_fFrameTime*s_fScrollDir);
            if(s_fScroll>1.0f) {
                s_fScroll=1.0f;
                bScrolledRight=true;
                s_fScrollDir=0.0f;
                s_fMoviesIncommingScaleAdd=s_fMovieScaleMax;
                s_fMoviesOutgoingScaleAdd=0.0f;
            }
        }
        Asura_Vector_3 *pxPos=0.0f!=s_fScrollDir ? s_axMovieScrollPos : s_axMoviePos;
        Asura_RGBA xColour(1.0f,1.0f,1.0f,0.0f);
        float fLeft=s_axMoviePos[1].x-20.0f;
        float fRight=20.0f+s_axMoviePos[3].x;
        Simp_Movie_Item *pxItem;
        for(int i=0;i<5;i++,pxPos++) {
            pxItem=s_apxMovieItems[i];
            if(pxItem) {
                pxItem->element->SetLocalPos(*pxPos);
                if(pxPos->x<fLeft || pxPos->x>fRight) xColour.m_fA=0.0f;
                else if(pxPos->x>=fLeft && pxPos->x<=s_axMoviePos[1].x) xColour.m_fA=(pxPos->x-fLeft)/20.0f;
                else if(pxPos->x>=s_axMoviePos[3].x && pxPos->x<=fRight) xColour.m_fA=(fRight-pxPos->x)/20.0f;
                else xColour.m_fA=1.0f;
                pxItem->element->SetColour(&xColour);
            }
        }
        if(s_fScrollDir<0.0f || bScrolledLeft==true) {
            Asura_GUIMenu_Dims xDims;
            if(s_apxMovieItems[2]) {
                xDims.width=s_apxMovieItems[2]->originalDims.width*(1.0f+s_fMoviesIncommingScaleAdd);
                xDims.height=s_apxMovieItems[2]->originalDims.height*(1.0f+s_fMoviesIncommingScaleAdd);
                s_apxMovieItems[2]->element->SetDims(&xDims);
            }
            if(s_apxMovieItems[1]) {
                xDims.width=s_apxMovieItems[1]->originalDims.width*(1.0f+s_fMoviesOutgoingScaleAdd);
                xDims.height=s_apxMovieItems[1]->originalDims.height*(1.0f+s_fMoviesOutgoingScaleAdd);
                s_apxMovieItems[1]->element->SetDims(&xDims);
            }
        }
        else if(s_fScrollDir>0.0f || bScrolledRight==true) {
            Asura_GUIMenu_Dims xDims;
            if(s_apxMovieItems[2]) {
                xDims.width=s_apxMovieItems[2]->originalDims.width*(1.0f+s_fMoviesIncommingScaleAdd);
                xDims.height=s_apxMovieItems[2]->originalDims.height*(1.0f+s_fMoviesIncommingScaleAdd);
                s_apxMovieItems[2]->element->SetDims(&xDims);
            }
            if(s_apxMovieItems[3]) {
                xDims.width=s_apxMovieItems[3]->originalDims.width*(1.0f+s_fMoviesOutgoingScaleAdd);
                xDims.height=s_apxMovieItems[3]->originalDims.height*(1.0f+s_fMoviesOutgoingScaleAdd);
                s_apxMovieItems[3]->element->SetDims(&xDims);
            }
        }
    }
}

// Tweens a value from fFrom to fTo by fT, clamped to the end points.
static float MenuTweenValue(float fFrom,float fTo,float fT)
{
    if(fT<=0.0f) return fFrom;
    if(fT>=1.0f) return fTo;
    return fFrom*(1.0f-fT)+fTo*fT;
}

void Simp_Menus::Movies_PosTween(Asura_Vector_3 *pxOut,Asura_Vector_3 *pxTo,Asura_Vector_3 *pxFrom,float fT)
{
    pxOut->x=MenuTweenValue(pxFrom->x,pxTo->x,fT);
    pxOut->y=MenuTweenValue(pxFrom->y,pxTo->y,fT);
    pxOut->z=0.0f;
}

// Movie counter ("n of m") and the current movie's localised title, or the no-movie text. The description uses the
// counter element's text page (stays 0 without a counter element).
void Simp_Menus::Movies_UpdateTextDetails(unsigned int)
{
    Asura_GUIMenu_Element_Text *pxPageText=0;
    Asura_GUIMenu_Menu_Page *pxPage=Asura_GUIMenu_System::GetMenuPageByID(0x479fb34u);
    if(pxPage) {
        Asura_GUIMenu_Element_Text *pxTitle=(Asura_GUIMenu_Element_Text *)pxPage->FindContainerItemByID(0xfda41a21u);
        Asura_GUIMenu_Element_Text *pxDesc=(Asura_GUIMenu_Element_Text *)pxPage->FindContainerItemByID(0xb01dc52u);
        if(g_xMoviesUnlocked.m_iNumEntries>0) {
            if(pxTitle) {
                unsigned int uPage=pxTitle->m_uTextPageHash;
                pxPageText=pxTitle;
                wchar_t *pwcOf=Asura_HashedLocalisedText::GetString(uPage,Asura_GetHashID("HUD_COLLECTIBLE_OF"));
                wchar_t awcText[256];
                Asura_PrintfToBfr(awcText,L"%d %s %d",256,true,s_iMoviesCurrent+1,pwcOf,g_xMoviesUnlocked.m_iNumEntries);
                pxTitle->SetText(awcText);
            }
            if(pxDesc) {
                Simp_Movie_Item *pxItem=MenuMovieAt(g_xMoviesUnlocked,s_iMoviesCurrent);
                pxDesc->SetText(pxItem ? Asura_HashedLocalisedText::GetString(pxPageText->m_uTextPageHash,pxItem->uTitleHash) : 0);
            }
        }
        else {
            if(pxTitle) {
                unsigned int uPage=pxTitle->m_uTextPageHash;
                pxTitle->SetText(Asura_HashedLocalisedText::GetString(uPage,Asura_GetHashID("MENU_NO_MOVIE")));
            }
            if(pxDesc) pxDesc->SetText((const wchar_t *)0);
        }
    }
}

void Simp_Menus::SetAudioVolumes(float sfx,float music,float voice)
{
    s_fAudioSfxVolume=sfx;
    s_fAudioMusicVolume=music;
    s_fAudioVoiceVolume=voice;
    MenuSetChannelVolume("SFX",s_fAudioSfxVolume);
    MenuSetChannelVolume("Music",s_fAudioMusicVolume);
    MenuSetChannelVolume("Speech",s_fAudioVoiceVolume);
}

void Simp_Menus::ApplyAudioVolumes()
{
    MenuSetChannelVolume("SFX",s_fAudioSfxVolume);
    MenuSetChannelVolume("Music",s_fAudioMusicVolume);
    MenuSetChannelVolume("Speech",s_fAudioVoiceVolume);
}

bool Simp_Menus::ConsoleCmd_RollCredits(bool help)
{
    if(help) Asura_CommandConsole::Printf("load and run the credits screen");
    else {
        s_bCreditsFrontend=false;
        Asura_GUIMenu_System::OpenMenuPage(1028633754u,true,true);
    }
    return true;
}

bool Simp_Menus::ConsoleCmd_RollCreditsFrontend(bool help)
{
    if(help) Asura_CommandConsole::Printf("load and run the credits screen");
    else {
        s_bCreditsFrontend=true;
        ConsoleCmd_InitCreditsScreen(false);
    }
    return true;
}

__declspec(noinline) bool Simp_Menus::ConsoleCmd_InitCreditsScreen(bool help)
{
    if(help) Asura_CommandConsole::Printf("initialises the credits screen");
    else {
        Asura_GUIMenu_System::OpenMenuPage(2739935541u,false,false);
        // The credits object is a text element. Its text page starts the credits.
        Asura_GUIMenu_Element_Text *text;
        if(s_bCreditsFrontend) text=(Asura_GUIMenu_Element_Text *)Asura_GUIMenu_System::FindRootObjectByID(2643978423u);
        else text=(Asura_GUIMenu_Element_Text *)Asura_GUIMenu_System::FindRootObjectByID(2107003501u);
        if(!text) return true;
        if(!text) return true;
        Simp_Credits_System::Start(text->m_uTextPageHash);
        s_eTitleType=SIMP_MENU_TITLE_NONE;
        s_eCalloutDisplay=7;
        s_bCreditsRolling=true;
    }
    return true;
}

bool Simp_Menus::ConsoleCmd_DeInitCreditsScreen(bool help)
{
    if(help) Asura_CommandConsole::Printf("deinitialises the credits screen");
    else {
        s_bCreditsRolling=false;
        Simp_Credits_System::End();
        if(!s_bCreditsFrontend) {
            Asura_GUIMenu_System::CloseMenuPage(2739935541u);
            Simp_LoadAndSave::DoSave(true,false,false);
            Simp_LoadAndSave::DoMemCardAutosave();
            Simp_Game_Core::s_bRequestContinue=true;
        }
    }
    return true;
}

void Simp_Menus::Credits_Render()
{
    if(s_bCreditsRolling) Simp_Credits_System::Render();
}

void Simp_Menus::LoadCreditsMenus()
{
    char path[256];
    if(!Asura_GUIMenu_System::DoesMenuPageExist(1028633754u)) {
        Asura_PrintfToBfr(path,"GUIMenu\\Credits.guiBE",~0u,true);
        Asura_ChunkLoading_System::LoadAsuraFile(path,0);
    }
}

int Simp_Menus::GetNumberOfCollectiblesFoundInLevel(int character,int level)
{
    int count=0;
    bool found;
    int bit;
    for(unsigned int i=0;i<16;++i) {
        found=false;
        switch(character) {
        case MENU_CHARACTER_1: {
            bit=Simp_Bart_HUD::GetCollectibleBitIndex(g_axCharsInLevel[level].filename,i);
            if(bit==-1) { i=16; break; }
            found=MenuProfileBartCollected(Simp_Settings::GetPlayerProfile(0),bit);
            break;
        }
        case MENU_CHARACTER_2: {
            bit=Simp_Homer_HUD::GetCollectibleBitIndex(g_axCharsInLevel[level].filename,i);
            if(bit==-1) { i=16; break; }
            found=MenuProfileHomerCollected(Simp_Settings::GetPlayerProfile(0),bit);
            break;
        }
        case MENU_CHARACTER_3: {
            bit=Simp_Lisa_HUD::GetCollectibleBitIndex(g_axCharsInLevel[level].filename,i);
            if(bit==-1) { i=16; break; }
            found=MenuProfileLisaCollected(Simp_Settings::GetPlayerProfile(0),bit);
            break;
        }
        case 4: {
            bit=Simp_Marge_HUD::GetCollectibleBitIndex(g_axCharsInLevel[level].filename,i);
            if(bit==-1) { i=16; break; }
            found=MenuProfileMargeCollected(Simp_Settings::GetPlayerProfile(0),bit);
            break;
        }
        }
        if(found==true) ++count;
    }
    return count;
}

int Simp_Menus::GetNumberOfCollectiblesInLevel(int character,int level)
{
    int count=0;
    for(unsigned int i=0;i<16;++i) {
        int bit;
        switch(character) {
        case MENU_CHARACTER_1: bit=Simp_Bart_HUD::GetCollectibleBitIndex(g_axCharsInLevel[level].filename,i); break;
        case MENU_CHARACTER_2: bit=Simp_Homer_HUD::GetCollectibleBitIndex(g_axCharsInLevel[level].filename,i); break;
        case MENU_CHARACTER_3: bit=Simp_Lisa_HUD::GetCollectibleBitIndex(g_axCharsInLevel[level].filename,i); break;
        case 4: bit=Simp_Marge_HUD::GetCollectibleBitIndex(g_axCharsInLevel[level].filename,i); break;
        default: bit=-1; break;
        }
        if(bit!=-1) ++count;
    }
    return count;
}

void Simp_Menus::SafeResetGameMenuVars()
{
    s_bPauseMenuOn=false;
    s_bPausedWhileCheckpointScreenOn=false;
    s_bPausedWhileTrophyScreenOn=false;
    m_bOptionMenuCancelled=false;
    s_bTrophyRoomActive=false;
    s_bMohMapActive=false;
    s_bClicheUpdate=false;
    s_bMoviesUpdate=false;
    s_bCreditsRolling=false;
    s_bMoHMapAvailable=false;
    s_bMoHMapAllowed=false;
}

bool Simp_Menus::ConsoleCmd_ExitAllStatMenus(bool help)
{
    if(help) Asura_CommandConsole::Printf("shutdown of all open status menus in game.");
    else {
        Asura_GUIMenu_System::CloseMenuPage(4214642805u);
        Asura_GUIMenu_System::CloseMenuPage(117578472u);
        Asura_GUIMenu_System::CloseMenuPage(797062443u);
        Asura_GUIMenu_System::SetControlMapIndexToUse(0);
    }
    return true;
}

// Follows the cheat button sequences.
// NOTE: the address test of Asura_Input::GetNumConnectedControllers (a missing call) is what the original has.
void Simp_Menus::UpdateCheatSequences()
{
    if (s_iCurCheatSequence != -1 &&
        Asura_Timers::s_fLocalUnscaledTime - s_fLastSequenceStageTimestamp > 1.0f)
        s_iCurCheatSequence = -1;
    if (!Asura_Input::DebouncedHasAnyKeyBeenPressed() || !Asura_Input::GetNumConnectedControllers) return;
    const Simp_CheatKeySequence *sequences = Platform_GetCheatKeySequenceInfo();
    if (!sequences) return;
    if (s_iCurCheatSequence != -1) {
        bool pressed = Asura_Input::IsDebouncedKeyPressed(0, sequences[s_iCurCheatSequence].asKeys[s_iCurCheatSequenceStage]);
        if (pressed) s_iCurCheatSequenceStage++;
        if (!pressed) s_iCurCheatSequence = -1;
    }
    if (s_iCurCheatSequence == -1) {
        for (unsigned int i = 0; i < 4; i++) {
            if (Asura_Input::IsDebouncedKeyPressed(0, sequences[i].asKeys[0])) {
                s_iCurCheatSequence = i;
                s_iCurCheatSequenceStage = 1;
                break;
            }
        }
    }
    if (s_iCurCheatSequence != -1) {
        s_fLastSequenceStageTimestamp = Asura_Timers::s_fLocalUnscaledTime;
        if ((unsigned int)s_iCurCheatSequenceStage >= sequences[s_iCurCheatSequence].uLength) {
            if (!s_abCheatActive[s_iCurCheatSequence]) {
                const Asura_Sound_Event *event = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x372f12eau, false);   // "ui_cheat_laugh"
                if (event) Asura_Sound_Event_System::PlayEvent(event, 0, 0, 1.0f);
                s_abCheatActive[s_iCurCheatSequence] = true;
                if (s_iCurCheatSequence == 3) Simp_ServerEntity_Player::s_bFullPower = true;
            }
            s_iCurCheatSequence = -1;
        }
    }
}

bool Simp_Menus::IsCheatEnabled(unsigned int cheat)
{
    if(cheat<=3) return s_abCheatActive[cheat];
    return false;
}
