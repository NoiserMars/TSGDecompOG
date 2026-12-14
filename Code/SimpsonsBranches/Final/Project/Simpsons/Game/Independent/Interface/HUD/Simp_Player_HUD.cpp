// Player HUD shared by the four character HUDs: global HUD, interrupt and thought-bubble menu pages + their
// console vars, cliche/collectible/power-up interrupt screens, house status and trigger counters, target lock
// frame, checkpoint/objective/gesture notices, subtitles, split-screen HUD placement.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
// NOTE: defined before the HUD tables of Simp_Platform_HUD_IDs.h are included, so it gets constructed first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Simp_Platform_HUD_IDs.h"
#include "Simp_Player_HUD.h"
#include "Simp_HUD_System.h"
#include "Simp_Bart_HUD.h"
#include "Simp_Homer_HUD.h"
#include "Simp_Lisa_HUD.h"
#include "Simp_Marge_HUD.h"
#include "Simp_ThoughtBubble.h"
#include "Simp_PlayerUpgrades.h"
#include "Simp_PlayerProfile.h"
#include "Simp_Settings.h"
#include "Simp_Game_Core.h"
#include "Simp_Menus.h"
#include "Simp_ClientEntity_Player.h"
#include "Simp_ClientEntity_Actor.h"
#include "Simp_ServerEntity_DestructibleObject.h"
#include "Asura_String.h"
#include "Asura_StringUtil.h"
#include "Asura_Hash.h"
#include "MSL_wstring.h"
#include "Asura_Timers.h"
#include "Asura_Camera.h"
#include "Asura_Render.h"
#include "Asura_Viewport.h"
#include "Simp_GameCamera.h"
#include "Asura_Vector_3.h"
#include "Asura_Sound_Event_System.h"
#include "Asura_Dialogue_System.h"
#include "Asura_CommandConsole.h"
#include "Asura_GUIMenu_Root.h"
#include "Asura_GUIMenu_System.h"
#include "Asura_GUIMenu_Menu_Page.h"
#include "Asura_GUIMenu_MessagePump.h"
#include "Asura_GUIMenu_Element_Text.h"
#include "Asura_ChunkLoading_System.h"
#include "Simp_ServerEntity_PhysicalObject.h"
#include "Simp_ClientEntity_PhysicalObject.h"
#include "Simp_Dynamic_Extents.h"
#include "Asura_Collision_Object.h"
#include "Asura_Animation.h"
#include "Asura_Hierarchy.h"
#include "Asura_Bounding_Box.h"
#include "Asura_Vector_2.h"
#include "Simp_ServerEntity_Player.h"
#include "Simp_ServerActor_NPC.h"
#include "Simp_ServerActor_LardLad.h"
#include "Simp_ClientActor_NPC.h"
#include "Simp_ClientActor_BuddyBart.h"
#include "Simp_ClientActor_BuddyHomer.h"
#include "Simp_ClientActor_BuddyLisa.h"
#include "Simp_ClientActor_BuddyMarge.h"
#include "Simp_Player.h"
#include "Asura_Entity_Server.h"
#include "Asura_CombinedList.h"
#include "Asura_ServerEntity_TimeTrigger.h"
#include "Asura_ServerEntity_CountedTrigger.h"
#include "Asura_Blueprint_System.h"
#include "Asura_RoundToInt.h"
#include "Asura_HashedList.h"
#include "Simp_Entity_Classification.h"
#include "Asura_Entity_Classification.h"

// House message. The three houses' GUIDs, then whether they're registered, cleared, or marked destroyed or repaired,
// and which of the three the mark applies to.
class Simp_MsgData_RegisterHousesWithHUD {
public:
    unsigned int m_auHouseGuids[3];
    unsigned int m_bRegister:1, m_bClear:1, m_bSetDestroyed:1, m_bSetRepaired:1, m_bHouse1:1, m_bHouse2:1,
        m_bHouse3:1, SpareBits:25;
};

// Every level's cliche IDs (-1 = none). The last record ends the list.
Simp_CollectibleTracking Simp_Player_HUD::s_axCliches[20] =
{
    { "01_LOC",   {  1,  2, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "02_BMB",   {  4,  5, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "03_80B",   {  6, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "04_TREE",  {  7, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "05_MOB",   {  8,  9, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "06_CCPE",  { 10, 11, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "07_DOD",   { 13, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "08_SHAD",  { 14, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "09_DSSS",  { 15, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "10_BARG",  { 16, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "11_NEVQ",  { 20, 21, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "12_GTS",   { 22, 23, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "13_MOH",   { 24, 25, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "14_BSH",   { 26, 27, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "15_RWC",   { 28, 29, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "16_MTP",   { 30, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "01_HOUSE", {  3, 19, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "GARDEN",   { 12, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "GAMEHUB",  { 17, 18, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "",         { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } }
};

unsigned int Simp_Player_HUD::s_uReferences;
bool Simp_Player_HUD::s_bCameraIconActive;
bool Simp_Player_HUD::s_bPlayerHealthBarActive;
bool Simp_Player_HUD::s_bBuddyHealthBarActive;
unsigned int Simp_Player_HUD::s_uBuddyFrame;
unsigned int Simp_Player_HUD::s_uBuddyHealth;
bool Simp_Player_HUD::s_bBuddyIsIdle;
bool Simp_Player_HUD::s_bBuddyIsRunning;
bool Simp_Player_HUD::s_bBuddyIsFighting;
bool Simp_Player_HUD::s_bBartIsBuddy;
bool Simp_Player_HUD::s_bHomerIsBuddy;
bool Simp_Player_HUD::s_bLisaIsBuddy;
bool Simp_Player_HUD::s_bMargeIsBuddy;
bool Simp_Player_HUD::s_bCollectibleHUDActive;
unsigned int Simp_Player_HUD::s_uCollectibleToShow;
unsigned int Simp_Player_HUD::s_uClicheToShow;
unsigned int Simp_Player_HUD::s_uPowerupToShow;
bool Simp_Player_HUD::s_bPowerBarVisible;
bool Simp_Player_HUD::s_bDisplayTutorialText;
float Simp_Player_HUD::s_fTutorialTextTimeoutStart;
float Simp_Player_HUD::s_fCollectibleTimeoutStart;
unsigned int Simp_Player_HUD::s_uNumActiveClicheInterrupts;
unsigned int Simp_Player_HUD::s_uNumActiveCollectibleInterrupts;
unsigned int Simp_Player_HUD::s_uNumActivePowerupInterrupts;
unsigned int Simp_Player_HUD::s_uLastHealthLevel;
bool Simp_Player_HUD::s_bBossHealthEnabled;
unsigned int Simp_Player_HUD::s_uCurrentBoss;
bool Simp_Player_HUD::s_bShowNoSwitchIcon;
bool Simp_Player_HUD::s_bInvincible;
bool Simp_Player_HUD::s_bObjectiveNotificationVisible;
bool Simp_Player_HUD::s_bObjectiveCompleteVisible;
bool Simp_Player_HUD::s_bSubtitleVisible;
bool Simp_Player_HUD::s_bCheckpointVisible;
float Simp_Player_HUD::s_fCheckpointTimeout;
Simp_Player_HUD::GESTURE_ICON Simp_Player_HUD::s_eGestureToShow;
float Simp_Player_HUD::s_fGestureTimeout;
bool Simp_Player_HUD::s_bCheckpointLoaded;
bool Simp_Player_HUD::s_bCanDropin;
float Simp_Player_HUD::s_fObjectiveTimeout;
bool Simp_Player_HUD::s_bSinglePlayerLevel;
float Simp_Player_HUD::s_fBuddyStatusTimeoutStart;
unsigned int Simp_Player_HUD::s_uMaxHealthLevel;
bool Simp_Player_HUD::s_bForceHomerBallOn;
float Simp_Player_HUD::s_fInterruptScreenTimeout;
bool Simp_Player_HUD::s_bInterruptContinueButtonActive;
bool Simp_Player_HUD::s_bDisableInterruptScreens;
bool Simp_Player_HUD::s_bHouseHUDEnabled;
unsigned int Simp_Player_HUD::s_auHouseStatus[3];
unsigned int Simp_Player_HUD::s_auHouseGuids[3] = { 999, 999, 999 };
bool Simp_Player_HUD::s_abHouseDestroyed[3];
float Simp_Player_HUD::s_fLeftScreenXOffset;
float Simp_Player_HUD::s_fRightScreenXOffset = 95.0f;
Asura_Vector_3 *Simp_Player_HUD::s_pxOriginalElementPositions;
unsigned int Simp_Player_HUD::s_uTriggerGUID;
Simp_Player_HUD::COUNTER_TYPE Simp_Player_HUD::s_eCounterType;
bool Simp_Player_HUD::s_abCounterEnabled[5];
char *Simp_Player_HUD::s_apszCounterNames[5] = { "No Counter/Timer", "Flag Counter", "Countdown Timer", "C4 Timer",
                                                 "GTS House Counter" };
// Frame count of the buddy status picture.
static volatile const float dbg_uNUM_BUDDYFRAMES = 2.0f;

const unsigned int Simp_Player_HUD::s_auCounterHash[5] = { 0, 0x179e8dc0, 0x62f7f933, 0x62f7f933, 0xad17f5a2 };
const bool Simp_Player_HUD::s_abCounterNeedsHundredths[5] = { false, false, false, true, false };

// Sets the render's widescreen-offset flag. A new value flushes the display first.
static inline void SetHUDOffsetForWidescreen(bool bOffset)
{
    if (Asura_Render::s_bOffsetForWidescreen != bOffset)
        Asura_Render::Platform_FlushDisplay();
    Asura_Render::s_bOffsetForWidescreen = bOffset;
}

// Loads the global HUD, the interrupt screens and the thought bubbles.
void Simp_Player_HUD::Initialise()
{
    SetupStatics();
    char szFilename[256];
    Asura_PrintfToBfr(szFilename, "GUIMenu\\GloblHUD.guiBE", 0xffffffff, true);
    Asura_ChunkLoading_System::LoadAsuraFile(szFilename);
    Asura_PrintfToBfr(szFilename, "GUIMenu\\Intrpts.guiBE", 0xffffffff, true);
    Asura_ChunkLoading_System::LoadAsuraFile(szFilename);
    Asura_PrintfToBfr(szFilename, "GUIMenu\\tbubbles.guiBE", 0xffffffff, true);
    Asura_ChunkLoading_System::LoadAsuraFile(szFilename);
}

void Simp_Player_HUD::Shutdown()
{
    Asura_GUIMenu_System::DestroyMenuPage(0x8816a3bd, false);    // "Camera_Wii"
    Asura_GUIMenu_System::DestroyMenuPage(uTHOUGHTBUBBLES_MENU_ID.m_uHash1, false);
    Asura_GUIMenu_System::DestroyMenuPage(uTHOUGHTBUBBLES_MENU_ID.m_uHash2, false);
}

// Registers the HUD state the menu pages read as console variables, plus the subtitle renderer and interrupt hooks.
void Simp_Player_HUD::SetupStatics()
{
    s_bCameraIconActive = false;
    Asura_CommandConsole::AddVar(L"HUD.Camera.1.IconActive", &s_bCameraIconActive, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Global.PlayerHealthActive", &s_bPlayerHealthBarActive,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Global.BuddyHealthActive", &s_bBuddyHealthBarActive,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Global.BuddyAnimFrame", &s_uBuddyFrame, 0, 100, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Global.BuddyHealth", &s_uBuddyHealth, 0, 100, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Global.BuddyIsIdle", &s_bBuddyIsIdle, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Global.BuddyIsRunning", &s_bBuddyIsRunning, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Global.BuddyIsFighting", &s_bBuddyIsFighting, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Global.CollectibleHUDActive", &s_bCollectibleHUDActive,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Global.CollectibleToShow", &s_uCollectibleToShow, 0, 100,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Global.ClicheToShow", &s_uClicheToShow, 0, 100, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Global.PowerupToShow", &s_uPowerupToShow, 0, 100, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Global.PowerBarVisible", &s_bPowerBarVisible, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Global.DisplayTutorialText", &s_bDisplayTutorialText,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Bart.IsBuddy", &s_bBartIsBuddy, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Homer.IsBuddy", &s_bHomerIsBuddy, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Lisa.IsBuddy", &s_bLisaIsBuddy, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Marge.IsBuddy", &s_bMargeIsBuddy, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Global.FlagCountActive", &s_abCounterEnabled[1], Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Global.CountdownActive", &s_abCounterEnabled[2], Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Global.C4TimerActive", &s_abCounterEnabled[3], Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Global.HouseCountActive", &s_abCounterEnabled[4], Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Global.BossHUDActive", &s_bBossHealthEnabled, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Global.BossType", &s_uCurrentBoss, 0, 100, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Global.ShowNoSwitchIcon", &s_bShowNoSwitchIcon, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Global.PlayerIsInvincible", &s_bInvincible, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Global.ObjectiveNotificationVisible", &s_bObjectiveNotificationVisible,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Global.ObjectiveCompleteVisible", &s_bObjectiveCompleteVisible,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Global.CheckpointMessageVisible", &s_bCheckpointVisible,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Global.GestureIconToShow", (unsigned int *)&s_eGestureToShow, 0, 100,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Global.MaxHealthLevel", &s_uMaxHealthLevel, 0, 10, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Global.InterruptButtonEnabled", &s_bInterruptContinueButtonActive,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Homer.ForceHomerballOn", &s_bForceHomerBallOn, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Global.DisableInterruptScreens", &s_bDisableInterruptScreens,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Global.HouseHUD.Active", &s_bHouseHUDEnabled, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Global.HouseHUD.House1", &s_auHouseStatus[0], 0, 5, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Global.HouseHUD.House2", &s_auHouseStatus[1], 0, 5, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Global.HouseHUD.House3", &s_auHouseStatus[2], 0, 5, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Global.SubtitlesVisible", &s_bSubtitleVisible, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_Dialogue_System::SetProjectRenderSubtitles(RenderSubtitles);
    Asura_CommandConsole::AddVar(L"HUD.Splitscreen.LeftScreenXOffset", &s_fLeftScreenXOffset, 0.0f, 1024.0f,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Splitscreen.RightScreenXOFfset", &s_fRightScreenXOffset, 0.0f, 1024.0f,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Splitscreen.CanDropIn", &s_bCanDropin, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddCmd(L"HUD.Global.InterruptInit", CommandConsoleMenuInitHook, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddCmd(L"HUD.Global.InterruptShutdown", CommandConsoleMenuShutdownHook,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
}

// Sets up the counter for a trigger. Only the counter of its type is shown; a zero GUID or type hides them all.
void Simp_Player_HUD::SetupHUDTrigger(unsigned int uTriggerGUID, int iWidgetStyle)
{
    s_uTriggerGUID = uTriggerGUID;
    s_eCounterType = (COUNTER_TYPE)iWidgetStyle;
    if (uTriggerGUID && iWidgetStyle) {
        for (int i = 0; i < 5; i++) {
            if (iWidgetStyle == i)
                s_abCounterEnabled[i] = true;
            else
                s_abCounterEnabled[i] = false;
        }
    } else {
        for (int i = 0; i < 5; i++)
            s_abCounterEnabled[i] = false;
    }
}

// Shows a tutorial text for 5s.
void Simp_Player_HUD::DisplayTutorialText(unsigned int uHashID, unsigned int uTextID)
{
    Asura_GUIMenu_Element_Text *pxTutorialText =
        (Asura_GUIMenu_Element_Text *)Asura_GUIMenu_System::FindRootObjectByID(0x317f653c);
    if (pxTutorialText) {
        pxTutorialText->m_uTextPageHash = 0x05df63c0;    // "Goals"
        pxTutorialText->SetTextID(uHashID);
        s_bDisplayTutorialText = true;
        s_fTutorialTextTimeoutStart = 5.0f + Asura_Timers::GetLocalScaledTime();
    }
}

// Interrupt screen for a found cliche, with the number found so far.
void Simp_Player_HUD::DisplayClicheInterrupt(unsigned int uClicheID)
{
    if (!s_bDisableInterruptScreens && !Asura_Render::s_bCutsceneHasCameraControl) {
        s_uClicheToShow = uClicheID;
        if (Asura_GUIMenu_System::InitMenuPageData(0x9b7c047b, false)) {    // "ClicheInterrupt_Wii"
            unsigned int uNumFound = 0;
            Simp_PlayerProfile *pxProfile = Simp_Settings::GetPlayerProfile(0);
            if (!s_axCliches) {
                uNumFound = 0;
            } else {
                for (unsigned int i = 0; i < 40; i++) {
                    if (Simp_PlayerProfile::IsBitSet(pxProfile->m_aucCliche, i, 40))
                        uNumFound++;
                }
            }
            Asura_GUIMenu_MessagePump::PostMessage(0x931ab25e, 0xffffffff, 0x10001, 2009, uNumFound);
            Asura_GUIMenu_MessagePump::PostMessage(0xe23d328c, 0xffffffff, 0x10001, 2009, uClicheID);
            s_uNumActiveClicheInterrupts = 1;
        }
        s_bInterruptContinueButtonActive = false;
        s_fInterruptScreenTimeout = 0.5f + Asura_Timers::GetLocalUnscaledTime();
    }
}

// Interrupt screen for a power-up. Each one shows once (upgrade screens 8 and 10 never again); the eleventh always
// shows.
void Simp_Player_HUD::DisplayPowerupInterrupt(unsigned int uPowerup)
{
    if (!s_bDisableInterruptScreens && !Asura_Render::s_bCutsceneHasCameraControl) {
        if (uPowerup != 11) {
            if (Simp_PlayerProfile::IsBitSet(Simp_Settings::GetPlayerProfile(0)->m_aucExtraCollection, uPowerup, 11)) {
                if (uPowerup == 8 || uPowerup == 10)
                    return;
            } else {
                Simp_PlayerProfile *pxProfile = Simp_Settings::GetPlayerProfile(0);
                Simp_PlayerProfile::SetBit(pxProfile->m_aucExtraCollection, uPowerup, 11);
                pxProfile->m_bIsChanged = true;
            }
        }
        s_uPowerupToShow = uPowerup;
        if (Asura_GUIMenu_System::InitMenuPageData(0x421bb19b, false))    // "PowerupInterrupt_Wii"
            s_uNumActivePowerupInterrupts = 1;
        s_bInterruptContinueButtonActive = false;
        s_fInterruptScreenTimeout = 0.5f + Asura_Timers::GetLocalUnscaledTime();
    }
}

// Interrupt screen for a character's first collectible (with its counts in the level), then the counts on the HUD.
void Simp_Player_HUD::DisplayBartCollectibleInterrupt()
{
    unsigned int uNumCollected = 0;
    for (unsigned int i = 0; i < 80; i++) {
        if (Simp_PlayerProfile::IsBitSet(Simp_Settings::GetPlayerProfile(0)->m_aucBart, i, 80))
            uNumCollected++;
    }
    if (uNumCollected <= 1 && !s_bDisableInterruptScreens && !Asura_Render::s_bCutsceneHasCameraControl) {
        if (Asura_GUIMenu_System::InitMenuPageData(0x59ce74ff, false)) {    // "CollectibleInterrupt_Wii"
            Simp_Player_HUD *pxCharacterHUD = Simp_HUD_System::GetCharacterHUD(0x8009);
            if (!pxCharacterHUD)
                return;
            Asura_GUIMenu_MessagePump::PostMessage(0x4d8b09f6, 0xffffffff, 0x10001, 2009,
                                                   pxCharacterHUD->GetNumberOfCollectiblesFoundInLevel(-1));
            Asura_GUIMenu_MessagePump::PostMessage(0xde7ddd78, 0xffffffff, 0x10001, 2009,
                                                   pxCharacterHUD->GetNumberOfCollectiblesInLevel(-1));
            s_uNumActiveCollectibleInterrupts = 1;
        }
        s_bInterruptContinueButtonActive = false;
        s_fInterruptScreenTimeout = 0.5f + Asura_Timers::GetLocalUnscaledTime();
    }
    s_uCollectibleToShow = 0;
    Simp_HUD_System::GetCharacterHUD(0x8009)->RecalculateCollectibleCounts();
}

void Simp_Player_HUD::DisplayHomerCollectibleInterrupt()
{
    unsigned int uNumCollected = 0;
    for (unsigned int i = 0; i < 72; i++) {
        if (Simp_PlayerProfile::IsBitSet(Simp_Settings::GetPlayerProfile(0)->m_aucHomer, i, 72))
            uNumCollected++;
    }
    if (uNumCollected <= 1 && !s_bDisableInterruptScreens && !Asura_Render::s_bCutsceneHasCameraControl) {
        if (Asura_GUIMenu_System::InitMenuPageData(0x59ce74ff, false)) {    // "CollectibleInterrupt_Wii"
            Simp_Player_HUD *pxCharacterHUD = Simp_HUD_System::GetCharacterHUD(0x800a);
            if (!pxCharacterHUD)
                return;
            Asura_GUIMenu_MessagePump::PostMessage(0x4d8b09f6, 0xffffffff, 0x10001, 2009,
                                                   pxCharacterHUD->GetNumberOfCollectiblesFoundInLevel(-1));
            Asura_GUIMenu_MessagePump::PostMessage(0xde7ddd78, 0xffffffff, 0x10001, 2009,
                                                   pxCharacterHUD->GetNumberOfCollectiblesInLevel(-1));
            s_uNumActiveCollectibleInterrupts = 1;
        }
        s_bInterruptContinueButtonActive = false;
        s_fInterruptScreenTimeout = 0.5f + Asura_Timers::GetLocalUnscaledTime();
    }
    s_uCollectibleToShow = 1;
    Simp_HUD_System::GetCharacterHUD(0x800a)->RecalculateCollectibleCounts();
}

void Simp_Player_HUD::DisplayLisaCollectibleInterrupt()
{
    unsigned int uNumCollected = 0;
    for (unsigned int i = 0; i < 56; i++) {
        if (Simp_PlayerProfile::IsBitSet(Simp_Settings::GetPlayerProfile(0)->m_aucLisa, i, 56))
            uNumCollected++;
    }
    if (uNumCollected <= 1 && !s_bDisableInterruptScreens && !Asura_Render::s_bCutsceneHasCameraControl) {
        if (Asura_GUIMenu_System::InitMenuPageData(0x59ce74ff, false)) {    // "CollectibleInterrupt_Wii"
            Simp_Player_HUD *pxCharacterHUD = Simp_HUD_System::GetCharacterHUD(0x800b);
            if (!pxCharacterHUD)
                return;
            Asura_GUIMenu_MessagePump::PostMessage(0x4d8b09f6, 0xffffffff, 0x10001, 2009,
                                                   pxCharacterHUD->GetNumberOfCollectiblesFoundInLevel(-1));
            Asura_GUIMenu_MessagePump::PostMessage(0xde7ddd78, 0xffffffff, 0x10001, 2009,
                                                   pxCharacterHUD->GetNumberOfCollectiblesInLevel(-1));
            s_uNumActiveCollectibleInterrupts = 1;
        }
        s_bInterruptContinueButtonActive = false;
        s_fInterruptScreenTimeout = 0.5f + Asura_Timers::GetLocalUnscaledTime();
    }
    s_uCollectibleToShow = 2;
    Simp_HUD_System::GetCharacterHUD(0x800b)->RecalculateCollectibleCounts();
}

void Simp_Player_HUD::DisplayMargeCollectibleInterrupt()
{
    unsigned int uNumCollected = 0;
    for (unsigned int i = 0; i < 32; i++) {
        if (Simp_PlayerProfile::IsBitSet(Simp_Settings::GetPlayerProfile(0)->m_aucMarge, i, 32))
            uNumCollected++;
    }
    if (uNumCollected <= 1 && !s_bDisableInterruptScreens && !Asura_Render::s_bCutsceneHasCameraControl) {
        if (Asura_GUIMenu_System::InitMenuPageData(0x59ce74ff, false)) {    // "CollectibleInterrupt_Wii"
            Simp_Player_HUD *pxCharacterHUD = Simp_HUD_System::GetCharacterHUD(0x800d);
            if (!pxCharacterHUD)
                return;
            Asura_GUIMenu_MessagePump::PostMessage(0x4d8b09f6, 0xffffffff, 0x10001, 2009,
                                                   pxCharacterHUD->GetNumberOfCollectiblesFoundInLevel(-1));
            Asura_GUIMenu_MessagePump::PostMessage(0xde7ddd78, 0xffffffff, 0x10001, 2009,
                                                   pxCharacterHUD->GetNumberOfCollectiblesInLevel(-1));
            s_uNumActiveCollectibleInterrupts = 1;
        }
        s_bInterruptContinueButtonActive = false;
        s_fInterruptScreenTimeout = 0.5f + Asura_Timers::GetLocalUnscaledTime();
    }
    s_uCollectibleToShow = 3;
    Simp_HUD_System::GetCharacterHUD(0x800d)->RecalculateCollectibleCounts();
}

// In the first level, shows the power collection screen the first time it's asked for.
void Simp_Player_HUD::DisplayPowerCollectionInterrupt()
{
    Asura_String xLevelName(Simp_Settings::s_acLevelName);
    Asura_StringUtil::MakeUppercase(xLevelName.Buffer);
    if (Asura_StringUtil::Contains(xLevelName.Buffer, "LOC")) {
        if (!s_bDisableInterruptScreens && !Asura_Render::s_bCutsceneHasCameraControl) {
            if (!Simp_PlayerProfile::IsBitSet(Simp_Settings::GetPlayerProfile(0)->m_aucExtraCollection, 10, 11)) {
                Simp_PlayerProfile *pxProfile = Simp_Settings::GetPlayerProfile(0);
                Simp_PlayerProfile::SetBit(pxProfile->m_aucExtraCollection, 10, 11);
                pxProfile->m_bIsChanged = true;
                s_uPowerupToShow = 10;
                if (Asura_GUIMenu_System::InitMenuPageData(0x421bb19b, false))    // "PowerupInterrupt_Wii"
                    s_uNumActivePowerupInterrupts = 1;
                s_bInterruptContinueButtonActive = false;
                s_fInterruptScreenTimeout = 0.5f + Asura_Timers::GetLocalUnscaledTime();
            }
        }
    }
}

void Simp_Player_HUD::DisplayInvincibilityInterrupt()
{
}

// Shows this character's collectible counts. On the global HUD in single player, on the character's HUD otherwise.
#pragma auto_inline off
void Simp_Player_HUD::RecalculateCollectibleCounts()
{
    if (Simp_Settings::s_uNumberOfLocalPlayers == 1) {
        Asura_GUIMenu_MessagePump::PostMessage(0xe11168c8, 0xffffffff, 0x10001, 2009,
                                               GetNumberOfCollectiblesFoundInLevel(-1));
        Asura_GUIMenu_MessagePump::PostMessage(0x74b140e5, 0xffffffff, 0x10001, 2009, GetNumberOfCollectiblesInLevel(-1));
        s_bCollectibleHUDActive = true;
        s_fCollectibleTimeoutStart = 5.0f + Asura_Timers::GetLocalScaledTime();
    } else {
        switch (s_uCollectibleToShow) {
        case 0:
            Simp_Bart_HUD::ShowPlayerCollectible(GetNumberOfCollectiblesFoundInLevel(-1), GetNumberOfCollectiblesInLevel(-1));
            break;
        case 1:
            Simp_Homer_HUD::ShowPlayerCollectible(GetNumberOfCollectiblesFoundInLevel(-1), GetNumberOfCollectiblesInLevel(-1));
            break;
        case 2:
            Simp_Lisa_HUD::ShowPlayerCollectible(GetNumberOfCollectiblesFoundInLevel(-1), GetNumberOfCollectiblesInLevel(-1));
            break;
        case 3:
            Simp_Marge_HUD::ShowPlayerCollectible(GetNumberOfCollectiblesFoundInLevel(-1), GetNumberOfCollectiblesInLevel(-1));
            break;
        }
    }
}
#pragma auto_inline reset

// Registers the three houses of the house HUD, clears them, or marks some destroyed or repaired.
void Simp_Player_HUD::RegisterHousesWithHUD(const Simp_MsgData_RegisterHousesWithHUD *pxData)
{
    if (pxData) {
        if (pxData->m_bRegister) {
            for (int i = 0; i < 3; i++)
                s_auHouseGuids[i] = pxData->m_auHouseGuids[i];
            for (int i = 0; i < 3; i++)
                s_abHouseDestroyed[i] = false;
            s_bHouseHUDEnabled = true;
        } else if (pxData->m_bClear) {
            for (int i = 0; i < 3; i++)
                s_auHouseGuids[i] = 0;
            for (int i = 0; i < 3; i++)
                s_abHouseDestroyed[i] = false;
            s_bHouseHUDEnabled = false;
        } else if (pxData->m_bSetDestroyed) {
            if (pxData->m_bHouse1)
                s_abHouseDestroyed[0] = true;
            if (pxData->m_bHouse2)
                s_abHouseDestroyed[1] = true;
            if (pxData->m_bHouse3)
                s_abHouseDestroyed[2] = true;
        } else if (pxData->m_bSetRepaired) {
            if (pxData->m_bHouse1)
                s_abHouseDestroyed[0] = false;
            if (pxData->m_bHouse2)
                s_abHouseDestroyed[1] = false;
            if (pxData->m_bHouse3)
                s_abHouseDestroyed[2] = false;
        }
    }
}

// Each house's status: 0 at full health, 1..3 as it takes damage, 4 when destroyed or gone.
void Simp_Player_HUD::UpdateHouseStatusHUD()
{
    if (s_bHouseHUDEnabled) {
        for (int i = 0; i < 3; i++) {
            Simp_ServerEntity_DestructibleObject *pxHouse = Simp_ServerEntity_DestructibleObject::FindEntity(s_auHouseGuids[i]);
            if (pxHouse) {
                if (s_abHouseDestroyed[i]) {
                    s_auHouseStatus[i] = 4;
                } else {
                    float fHealth = pxHouse->m_fHealth / pxHouse->m_fInitialHealth;
                    if (fHealth == 1.0f)
                        s_auHouseStatus[i] = 0;
                    else if (fHealth > 0.6f)
                        s_auHouseStatus[i] = 1;
                    else if (fHealth > 0.3f)
                        s_auHouseStatus[i] = 2;
                    else if (fHealth > 0.0f)
                        s_auHouseStatus[i] = 3;
                    else
                        s_auHouseStatus[i] = 4;
                }
            } else {
                s_auHouseStatus[i] = 4;
            }
        }
    }
}

// Hides every per-level HUD element.
void Simp_Player_HUD::ResetForNewLevel()
{
    s_bHouseHUDEnabled = false;
    for (int i = 0; i < 5; i++)
        s_abCounterEnabled[i] = false;
    s_bObjectiveCompleteVisible = false;
    s_bObjectiveNotificationVisible = false;
    s_bCheckpointVisible = false;
    s_fCheckpointTimeout = 0.0f;
    s_bDisplayTutorialText = false;
    s_eGestureToShow = GESTURE_ICON_NONE;
    s_fGestureTimeout = 0.0f;
    s_bCollectibleHUDActive = false;
    s_bCameraIconActive = false;
    s_bPlayerHealthBarActive = false;
    s_bBuddyHealthBarActive = false;
    s_bBuddyIsIdle = false;
    s_bBuddyIsRunning = false;
    s_bBuddyIsFighting = false;
    s_bPowerBarVisible = false;
    s_bBartIsBuddy = false;
    s_bHomerIsBuddy = false;
    s_bLisaIsBuddy = false;
    s_bMargeIsBuddy = false;
    s_bBossHealthEnabled = false;
    s_bShowNoSwitchIcon = false;
    s_bInvincible = false;
    s_bForceHomerBallOn = false;
}

void Simp_Player_HUD::NotifyOfNewObjective()
{
    s_bObjectiveNotificationVisible = true;
    s_fObjectiveTimeout = 3.0f + Asura_Timers::GetLocalScaledTime();
}

void Simp_Player_HUD::NotifyOfObjectiveComplete()
{
    s_bObjectiveCompleteVisible = true;
    s_fObjectiveTimeout = 3.0f + Asura_Timers::GetLocalScaledTime();
}

void Simp_Player_HUD::ObjectiveScreenOpened()
{
    s_bObjectiveNotificationVisible = false;
    s_bObjectiveCompleteVisible = false;
}

// Moves each listed element of a menu page to its partner element's position, saving the old positions first.
void Simp_Player_HUD::RepositionHUDForSplitscreen(unsigned int uMenuID, const HashPair *pxRepositionList,
                                                  unsigned int uListSize, Asura_Vector_3 **ppxSavedPositions)
{
    if (!ppxSavedPositions || *ppxSavedPositions)
        return;
    if (Asura_GUIMenu_System::DoesMenuPageExist(uMenuID)) {
        Asura_GUIMenu_Menu_Page *pxMenuPage = Asura_GUIMenu_System::GetMenuPageByID(uMenuID);
        if (pxMenuPage) {
            Asura_Vector_3 *pxSavedPositions = new Asura_Vector_3[uListSize];
            if (pxSavedPositions) {
                Asura_Vector_3 *pxSaved = pxSavedPositions;
                for (unsigned int i = 0; i < uListSize; i++) {
                    unsigned int uTarget = pxRepositionList->m_uHash2;
                    Asura_GUIMenu_Root *pxElement = pxMenuPage->FindContainerItemByID(pxRepositionList->m_uHash1);
                    Asura_GUIMenu_Root *pxTarget = pxMenuPage->FindContainerItemByID(uTarget);
                    if (pxElement && pxTarget) {
                        Asura_Vector_3 xTargetPosition = pxTarget->GetLocalPos();
                        *pxSaved = pxElement->GetLocalPos();
                        pxElement->SetLocalPos(&xTargetPosition);
                    }
                    pxRepositionList++;
                    pxSaved++;
                }
                *ppxSavedPositions = pxSavedPositions;
            }
        }
    }
}

// Puts the listed elements back at their saved positions and frees the saved positions.
void Simp_Player_HUD::UnrepositionHUDForSplitscreen(unsigned int uMenuID, const HashPair *pxRepositionList,
                                                    unsigned int uListSize, Asura_Vector_3 **ppxSavedPositions)
{
    Asura_Vector_3 *pxSaved;
    if (!ppxSavedPositions || !*ppxSavedPositions)
        return;
    Asura_Vector_3 *pxSavedPositions = (Asura_Vector_3 *)(*ppxSavedPositions);
    if (Asura_GUIMenu_System::DoesMenuPageExist(uMenuID)) {
        Asura_GUIMenu_Menu_Page *pxMenuPage = Asura_GUIMenu_System::GetMenuPageByID(uMenuID);
        if (pxMenuPage) {
            pxSaved = pxSavedPositions;
            for (unsigned int i = 0; i < uListSize; i++) {
                Asura_GUIMenu_Root *pxElement = pxMenuPage->FindContainerItemByID(pxRepositionList->m_uHash1);
                if (pxElement)
                    pxElement->SetLocalPos(*pxSaved);
                pxRepositionList++;
                pxSaved++;
            }
            delete[] pxSavedPositions;
            *ppxSavedPositions = 0;
        }
    }
}

void Simp_Player_HUD::RepositionGlobalHUDForSplitscreen()
{
    if (axGLOBAL_REPOSITIONS)
        RepositionHUDForSplitscreen(0x8816a3bd, axGLOBAL_REPOSITIONS, 3, &s_pxOriginalElementPositions);    // "Camera_Wii"
}

void Simp_Player_HUD::UnrepositionGlobalHUDForSplitscreen()
{
    if (axGLOBAL_REPOSITIONS)
        UnrepositionHUDForSplitscreen(0x8816a3bd, axGLOBAL_REPOSITIONS, 3, &s_pxOriginalElementPositions);    // "Camera_Wii"
}

void Simp_Player_HUD::RepositionPlayerHUDForSplitscreen()
{
    unsigned int uListSize = GetRepositionListSize();
    const HashPair *pxRepositionList = GetRepositionList();
    unsigned int uMenuID = GetPlayerHudMenuID();
    if (!pxRepositionList || !uListSize)
        return;
    RepositionHUDForSplitscreen(uMenuID, pxRepositionList, uListSize, &m_pxSplitscreenSavedPositions);
}

void Simp_Player_HUD::UnrepositionPlayerHUDForSplitscreen()
{
    unsigned int uListSize = GetRepositionListSize();
    const HashPair *pxRepositionList = GetRepositionList();
    unsigned int uMenuID = GetPlayerHudMenuID();
    if (!pxRepositionList || !uListSize)
        return;
    UnrepositionHUDForSplitscreen(uMenuID, pxRepositionList, uListSize, &m_pxSplitscreenSavedPositions);
}

bool Simp_Player_HUD::CommandConsoleMenuInitHook(bool /*bHelp*/)
{
    Simp_Game_Core::s_bRequestInterrupt = true;
    return true;
}

// Closes the interrupt screens that are open.
bool Simp_Player_HUD::CommandConsoleMenuShutdownHook(bool /*bHelp*/)
{
    if (s_uNumActiveClicheInterrupts) {
        s_uNumActiveClicheInterrupts = 0;
        Asura_GUIMenu_System::DeInitMenuPageData(0x59ce74ff);    // "CollectibleInterrupt_Wii"
    }
    if (s_uNumActiveCollectibleInterrupts) {
        s_uNumActiveCollectibleInterrupts = 0;
        Asura_GUIMenu_System::DeInitMenuPageData(0x9b7c047b);    // "ClicheInterrupt_Wii"
    }
    if (s_uNumActivePowerupInterrupts) {
        s_uNumActivePowerupInterrupts = 0;
        Asura_GUIMenu_System::DeInitMenuPageData(0x421bb19b);    // "PowerupInterrupt_Wii"
    }
    Simp_Game_Core::s_bRequestInterrupt = false;
    return true;
}

// The first player HUD opens the global HUD and the thought bubbles.
Simp_Player_HUD::Simp_Player_HUD(Simp_ClientEntity_PhysicalObject *pxActor)
    : Simp_Generic_HUD(pxActor), m_ePlayerCollectibleType(SIMP_NUM_PICKUPS), m_fSlowUpdateTimeoutStart(0.0f)
{
    m_afLastLayoutOffset[0] = -1.0f;
    m_afLastLayoutOffset[1] = -1.0f;
    m_afLastLayoutOffset[2] = -1.0f;
    m_pxSplitscreenSavedPositions = 0;
    m_uUpdateCycle = 0;
    if (!s_uReferences) {
        Asura_GUIMenu_System::InitMenuPageData(0x8816a3bd, false);    // "Camera_Wii"
        Asura_GUIMenu_System::OpenMenuPage(uTHOUGHTBUBBLES_MENU_ID.m_uHash1, false, true);
        Asura_GUIMenu_System::OpenMenuPage(uTHOUGHTBUBBLES_MENU_ID.m_uHash2, false, true);
        Simp_ThoughtBubble::InitialiseImageDimensions();
    }
    s_uReferences++;
    s_eCounterType = COUNTER_NONE;
    s_uLastHealthLevel = Simp_PlayerUpgrades::m_xFlags.m_uHealthLevel;
    s_fTutorialTextTimeoutStart = 0.0f;
    s_fCollectibleTimeoutStart = 0.0f;
    s_uNumActiveClicheInterrupts = 0;
    s_uNumActiveCollectibleInterrupts = 0;
    s_uNumActivePowerupInterrupts = 0;
    s_bBossHealthEnabled = false;
}

// The last player HUD closes the global HUD, the interrupt screens and the thought bubbles.
Simp_Player_HUD::~Simp_Player_HUD()
{
    if (--s_uReferences == 0) {
        Asura_GUIMenu_System::DeInitMenuPageData(0x8816a3bd);    // "Camera_Wii"
        Asura_GUIMenu_System::DeInitMenuPageData(0x59ce74ff);    // "CollectibleInterrupt_Wii"
        Asura_GUIMenu_System::DeInitMenuPageData(0x9b7c047b);    // "ClicheInterrupt_Wii"
        Asura_GUIMenu_System::DeInitMenuPageData(0x421bb19b);    // "PowerupInterrupt_Wii"
        Asura_GUIMenu_System::CloseMenuPage(uTHOUGHTBUBBLES_MENU_ID.m_uHash1);
        Asura_GUIMenu_System::CloseMenuPage(uTHOUGHTBUBBLES_MENU_ID.m_uHash2);
    }
    s_eCounterType = COUNTER_NONE;
    if (m_pxSplitscreenSavedPositions)
        delete[] m_pxSplitscreenSavedPositions;
}

// Every frame: camera icon, power/health bars (+ invincibility flash), trigger counter. 5x a second: cliche
// reward, single-player level flags, active buddy health/status, house status, boss health. Then the collectible,
// tutorial, checkpoint, interrupt, gesture and objective timeouts.
void Simp_Player_HUD::Update()
{
    Simp_Generic_HUD::Update();
    Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)m_pxActor;
    if (!pxPlayer)
        return;
    Simp_ServerEntity_Player *pxServerPlayer = Simp_ServerEntity_Player::FindEntity(pxPlayer->GetGuid());
    if (!pxServerPlayer)
        return;
    float fMaxHealth = pxServerPlayer->GetMaxHealthPoints();
    unsigned int uMaxHealth = RoundToInt(fMaxHealth);
    s_uMaxHealthLevel = Simp_PlayerUpgrades::m_xFlags.m_uHealthLevel;
    if (Simp_Settings::s_uNumberOfLocalPlayers == 1) {
        if (pxPlayer->IsInFixedCamera() && !Simp_Settings::IsWiiMoment() && !ShouldHideCameraIcon()) {
            s_bCameraIconActive = true;
            SetPlayerCameraVisible(false);
        } else {
            s_bCameraIconActive = false;
            SetPlayerCameraVisible(false);
        }
    } else {
        if (pxPlayer->IsInFixedCamera() && !Simp_Settings::IsWiiMoment() && !ShouldHideCameraIcon()) {
            s_bCameraIconActive = false;
            SetPlayerCameraVisible(true);
        } else {
            s_bCameraIconActive = false;
            SetPlayerCameraVisible(false);
        }
    }

    float fPower = pxPlayer->m_fPower;
    unsigned int uPower = RoundToInt(fPower);
    float fPowerPercent = 100.0f * (fPower / fMaxHealth);
    unsigned int uPowerBarID = GetPlayerPowerBarID();
    Asura_GUIMenu_MessagePump::PostMessage(uPowerBarID, 0xffffffff, 0x10001, 2008,
                                           RoundToInt(100.0f * (float)RoundToInt(fPowerPercent)));
    s_bPowerBarVisible = uPower != 0;
    SetPowerBarVisible(s_bPowerBarVisible);

    if (s_eCounterType) {
        unsigned short usClassification = Asura_Entity_Server::FindEntity(s_uTriggerGUID)->GetClassification();
        Asura_ServerEntity_CountedTrigger *pxCounted = 0;
        Asura_ServerEntity_TimeTrigger *pxTime = 0;
        if (usClassification == AsuraEntityClass_TimeTrigger)
            pxTime = (Asura_ServerEntity_TimeTrigger *)Asura_Entity_Server::FindEntity(s_uTriggerGUID);
        else if (usClassification == AsuraEntityClass_CountedTrigger)
            pxCounted = (Asura_ServerEntity_CountedTrigger *)Asura_Entity_Server::FindEntity(s_uTriggerGUID);
        if (pxCounted) {
            int iCount = pxCounted->m_iCounter;
            if (s_eCounterType == 1)
                iCount = 20 - iCount;
            Asura_GUIMenu_MessagePump::PostMessage(s_auCounterHash[s_eCounterType], 0xffffffff, 0x10001, 2009, iCount);
        } else if (pxTime) {
            Asura_GUIMenu_Root *pxRootObject = Asura_GUIMenu_System::FindRootObjectByID(s_auCounterHash[s_eCounterType]);
            if (pxRootObject && pxRootObject->GetType() == 1002) {
                wchar_t awszBuffer[64];
                float fTimeRemaining = pxTime->m_fTimeRemaining;
                if (!s_abCounterNeedsHundredths[s_eCounterType])
                    fTimeRemaining += 1.0f;
                if (s_abCounterNeedsHundredths[s_eCounterType])
                    Simp_Menus::GetLocalisedTime(awszBuffer, 64, fTimeRemaining, (Simp_Menu_Localised_Time_Format)0, false);
                else
                    Simp_Menus::GetLocalisedTime(awszBuffer, 64, fTimeRemaining, (Simp_Menu_Localised_Time_Format)2, false);
                ((Asura_GUIMenu_Element_Text *)pxRootObject)->SetText(awszBuffer);
            }
        }
    }

    if (m_fSlowUpdateTimeoutStart < Asura_Timers::GetLocalScaledTime()) {
        m_fSlowUpdateTimeoutStart = 0.2f + Asura_Timers::GetLocalScaledTime();
        unsigned int uNumClichesFound = 0;
        Simp_PlayerProfile *pxProfile = Simp_Settings::GetPlayerProfile(0);
        if (!s_axCliches) {
            uNumClichesFound = 0;
        } else {
            for (unsigned int i = 0; i < 40; i++) {
                if (Simp_PlayerProfile::IsBitSet(pxProfile->m_aucCliche, i, 40))
                    uNumClichesFound++;
            }
        }
        if (uNumClichesFound == 30 && !s_uNumActiveClicheInterrupts)
            Simp_Settings::GetPlayerProfile(0)->SetClicheCollected(31, true);

        Asura_String xLevelName(Simp_Settings::s_acLevelName);
        Asura_StringUtil::MakeUppercase(xLevelName.Buffer);
        if (Asura_StringUtil::Contains(xLevelName.Buffer, "LOC")) {
            s_bSinglePlayerLevel = true;
            s_bForceHomerBallOn = true;
        } else {
            s_bSinglePlayerLevel = false;
            s_bForceHomerBallOn = false;
        }

        Simp_ClientEntity_Actor *pxBuddy = 0;
        s_bBartIsBuddy = false;
        bool bShowBuddyHealth = true;
        s_bHomerIsBuddy = false;
        s_bLisaIsBuddy = false;
        s_bMargeIsBuddy = false;
        if (!&Simp_ServerActor_NPC::s_xBuddies || Simp_ServerActor_NPC::s_xBuddies.IsEmpty()) {
            bShowBuddyHealth = false;
        } else {
            if (!Asura_Render::s_bCutsceneHasCameraControl && Simp_Settings::s_uNumberOfLocalPlayers == 1) {
                Asura_Hashed_List_It<Simp_ServerActor_NPC> xIt(&Simp_ServerActor_NPC::s_xBuddies);
                Simp_ServerActor_NPC *pxActiveBuddy = 0;
                for (; !xIt.Done(); xIt.Next()) {
                    if (xIt.GetCurrent()->m_bIsActive)
                        pxActiveBuddy = xIt.GetCurrent();
                }
                if (pxActiveBuddy) {
                    unsigned int uBuddyGuid = pxActiveBuddy->GetGuid();
                    pxBuddy = Simp_ClientEntity_Actor::FindEntity(uBuddyGuid);
                    if (Simp_ClientActor_BuddyBart::FindEntity(uBuddyGuid) && pxPlayer->GetClassification() != SIMP_ENTITYCLASS_BART)
                        s_bBartIsBuddy = true;
                    else if (Simp_ClientActor_BuddyHomer::FindEntity(uBuddyGuid) && pxPlayer->GetClassification() != SIMP_ENTITYCLASS_HOMER)
                        s_bHomerIsBuddy = true;
                    else if (Simp_ClientActor_BuddyLisa::FindEntity(uBuddyGuid) && pxPlayer->GetClassification() != SIMP_ENTITYCLASS_LISA)
                        s_bLisaIsBuddy = true;
                    else if (Simp_ClientActor_BuddyMarge::FindEntity(uBuddyGuid) && pxPlayer->GetClassification() != SIMP_ENTITYCLASS_MARGE)
                        s_bMargeIsBuddy = true;
                    else
                        bShowBuddyHealth = false;
                }
            }
        }

        float fTime = Asura_Timers::s_fLocalScaledTime;
        if (pxBuddy && bShowBuddyHealth) {
            s_bBuddyHealthBarActive = false;
            unsigned int uBuddyHealth = RoundToInt(pxBuddy->GetHealth());
            s_uBuddyHealth = uBuddyHealth;
            if (uBuddyHealth < uMaxHealth)
                s_bBuddyHealthBarActive = true;
            float fBuddyPercent = 100.0f * ((float)uBuddyHealth / fMaxHealth);
            Asura_GUIMenu_MessagePump::PostMessage(0x55dc0b07, 0xffffffff, 0x10001, 2008,
                                                   RoundToInt(100.0f * (float)RoundToInt(fBuddyPercent)));
            if (!s_uBuddyFrame) {
                unsigned int uFlags = pxBuddy->m_uCodeAnimFlags;
                if (uFlags & 2) {
                    s_bBuddyIsFighting = false;
                    s_bBuddyIsRunning = false;
                    s_bBuddyIsIdle = true;
                    s_fBuddyStatusTimeoutStart = 3.0f + Asura_Timers::GetLocalScaledTime();
                }
                if (uFlags & 0x601) {
                    s_bBuddyIsFighting = true;
                    s_bBuddyIsRunning = false;
                    s_bBuddyIsIdle = false;
                    s_fBuddyStatusTimeoutStart = 3.0f + Asura_Timers::GetLocalScaledTime();
                } else if (uFlags & 4) {
                    s_bBuddyIsFighting = false;
                    s_bBuddyIsRunning = true;
                    s_bBuddyIsIdle = false;
                    s_fBuddyStatusTimeoutStart = 3.0f + Asura_Timers::GetLocalScaledTime();
                }
            }
            if (fTime < s_fBuddyStatusTimeoutStart) {
                s_bBuddyHealthBarActive = true;
            } else {
                s_bBuddyIsFighting = false;
                s_bBuddyIsRunning = false;
                s_bBuddyIsIdle = false;
            }
        } else {
            s_bBuddyHealthBarActive = false;
        }
        if ((float)++s_uBuddyFrame >= dbg_uNUM_BUDDYFRAMES)
            s_uBuddyFrame = 0;
        s_bShowNoSwitchIcon = false;
        UpdateHouseStatusHUD();

        Asura_Hashed_List_It<Simp_ClientActor_NPC> xNPCIt(&Simp_ClientActor_NPC::s_xList);
        s_bBossHealthEnabled = false;
        for (; !xNPCIt.Done(); xNPCIt.Next()) {
            switch (xNPCIt.GetCurrent()->GetClassification()) {
            case SIMP_ENTITYCLASS_LARDLAD: {
                Simp_ServerActor_LardLad *pxLardLad =
                    (Simp_ServerActor_LardLad *)Simp_ServerActor_NPC::FindEntity(xNPCIt.GetCurrent()->GetGuid());
                s_bBossHealthEnabled = true;
                s_uCurrentBoss = 1;
                Asura_GUIMenu_MessagePump::PostMessage(
                    0x8d81cc1c, 0xffffffff, 0x10001, 2008,
                    RoundToInt(100.0f * (33.333332f * (float)RoundToInt(3.0f - (float)pxLardLad->GetKilledFlapCount()))));
                break;
            }
            case SIMP_ENTITYCLASS_SELMATTY: {
                Asura_Blueprint *pxBlueprint = 0;
                float fBossMaxHealth = 100.0f;
                Asura_Value xValue;
                Simp_ClientActor_NPC *pxSelmatty = xNPCIt.GetCurrent();
                Asura_Blueprint_System::GetBlueprint(0x3471fb4b, pxSelmatty->m_uActorBlueprintHashID, pxBlueprint);    // "Actor Blueprints"
                if (pxBlueprint->GetParameterValue(0xb735025c, xValue))    // "health"
                    fBossMaxHealth = xValue.GetFloatValue();
                s_bBossHealthEnabled = true;
                s_uCurrentBoss = 2;
                Asura_GUIMenu_MessagePump::PostMessage(0x8d81cc1c, 0xffffffff, 0x10001, 2008,
                                                       RoundToInt(100.0f * (100.0f * (pxSelmatty->GetHealth() / fBossMaxHealth))));
                break;
            }
            case SIMP_ENTITYCLASS_STUBBORNAPE:
                s_bBossHealthEnabled = true;
                s_uCurrentBoss = 3;
                Asura_GUIMenu_MessagePump::PostMessage(0x8d81cc1c, 0xffffffff, 0x10001, 2008,
                                                       RoundToInt(100.0f * (100.0f * (xNPCIt.GetCurrent()->GetHealth() / 605.0f))));
                break;
            }
        }
        if (s_bBossHealthEnabled) {
            Asura_GUIMenu_Root *pxBossHealth = Asura_GUIMenu_System::FindRootObjectByID(0x8d81cc1c);
            if (pxBossHealth)
                pxBossHealth->m_uFlags = pxBossHealth->GetFlags() | 0x4000;
        }
        if (++m_uUpdateCycle > 4)
            m_uUpdateCycle = 0;
    }

    s_bInvincible = pxServerPlayer->IsImmune();
    bool bFlash = false;
    if (pxServerPlayer->IsImmunityRunningOut()) {
        if (m_uUpdateCycle > 1)
            bFlash = true;
    }
    SetPlayerIsInvincible(s_bInvincible, bFlash);
    unsigned int uPlayerHealth;
    if (s_bInvincible)
        uPlayerHealth = uMaxHealth;
    else
        uPlayerHealth = RoundToInt(pxPlayer->GetHealth());
    unsigned int uHealthBarID = GetPlayerHealthBarID();
    if (uHealthBarID) {
        float fHealthPercent = 100.0f * ((float)uPlayerHealth / fMaxHealth);
        Asura_GUIMenu_MessagePump::PostMessage(uHealthBarID, 0xffffffff, 0x10001, 2008,
                                               RoundToInt(100.0f * (float)RoundToInt(fHealthPercent)));
    }
    bool bHealthActive = false;
    if (uPlayerHealth < uMaxHealth || s_bBuddyHealthBarActive)
        bHealthActive = true;
    s_bPlayerHealthBarActive = bHealthActive;
    SetHealthActive(s_bPlayerHealthBarActive);

    if (s_bCollectibleHUDActive && Asura_Timers::s_fLocalScaledTime > s_fCollectibleTimeoutStart)
        s_bCollectibleHUDActive = false;
    Simp_Bart_HUD::UpdatePlayerCollectible();
    Simp_Homer_HUD::UpdatePlayerCollectible();
    Simp_Lisa_HUD::UpdatePlayerCollectible();
    Simp_Marge_HUD::UpdatePlayerCollectible();
    if (s_bDisplayTutorialText && Asura_Timers::s_fLocalScaledTime > s_fTutorialTextTimeoutStart)
        s_bDisplayTutorialText = false;
    CheckForUpgrades();
    if (s_bCheckpointVisible && 0.0f != s_fCheckpointTimeout &&
        (s_fCheckpointTimeout < Asura_Timers::GetLocalScaledTime() || Simp_Settings::IsWiiMoment())) {
        s_fCheckpointTimeout = 0.0f;
        s_bCheckpointVisible = false;
    }
    if (s_fInterruptScreenTimeout < Asura_Timers::GetLocalUnscaledTime()) {
        for (Asura_Hashed_List_ConstIt<Simp_Player> xIt(&Simp_Player::s_xList); !xIt.Done(); xIt.Next()) {
            if (xIt.GetCurrent()->GetControlData()->m_bHUDGoBack)
                CommandConsoleMenuShutdownHook(false);
        }
        s_bInterruptContinueButtonActive = true;
    } else {
        s_bInterruptContinueButtonActive = false;
    }
    if (0.0f != s_fGestureTimeout && Asura_Timers::GetLocalScaledTime() > s_fGestureTimeout) {
        s_eGestureToShow = GESTURE_ICON_NONE;
        s_fGestureTimeout = 0.0f;
    }
    if (0.0f != s_fObjectiveTimeout && Asura_Timers::GetLocalScaledTime() > s_fObjectiveTimeout) {
        s_bObjectiveNotificationVisible = false;
        s_bObjectiveCompleteVisible = false;
        s_fObjectiveTimeout = 0.0f;
    }
}

// Per character: the HUD's menu page, health bar, power bar and split-screen reposition list.
unsigned int Simp_Player_HUD::GetPlayerHudMenuID() const
{
    if (!m_pxActor)
        return 0;
    switch (m_pxActor->GetClassification()) {
    case SIMP_ENTITYCLASS_BART:
        return 0xf2bf4aae;    // "BartHUD_Wii"
    case SIMP_ENTITYCLASS_HOMER:
        return 0xbebcddbc;    // "HomerHUD_Wii"
    case SIMP_ENTITYCLASS_LISA:
        return 0x4487e9a4;    // "LisaHUD_Wii"
    case SIMP_ENTITYCLASS_MARGE:
        return 0x683c1e53;    // "MargeHUD_Wii"
    }
    return 0;
}

unsigned int Simp_Player_HUD::GetPlayerHealthBarID() const
{
    if (!m_pxActor)
        return 0;
    switch (m_pxActor->GetClassification()) {
    case SIMP_ENTITYCLASS_BART:
        return 0xf28abee4;
    case SIMP_ENTITYCLASS_HOMER:
        return 0x1c6a627c;
    case SIMP_ENTITYCLASS_LISA:
        return 0xb7f082c6;
    case SIMP_ENTITYCLASS_MARGE:
        return 0x9d7c21b3;
    }
    return 0;
}

unsigned int Simp_Player_HUD::GetPlayerPowerBarID() const
{
    if (!m_pxActor)
        return 0;
    switch (m_pxActor->GetClassification()) {
    case SIMP_ENTITYCLASS_BART:
        return 0x9358a5a3;
    case SIMP_ENTITYCLASS_HOMER:
        return 0x1a46d885;
    case SIMP_ENTITYCLASS_LISA:
        return 0x2f92158f;
    case SIMP_ENTITYCLASS_MARGE:
        return 0x40c5dde5;
    }
    return 0;
}

const HashPair *Simp_Player_HUD::GetRepositionList() const
{
    if (!m_pxActor)
        return 0;
    switch (m_pxActor->GetClassification()) {
    case SIMP_ENTITYCLASS_BART:
        return axBART_REPOSITIONS;
    case SIMP_ENTITYCLASS_HOMER:
        return axHOMER_REPOSITIONS;
    case SIMP_ENTITYCLASS_LISA:
        return axLISA_REPOSITIONS;
    case SIMP_ENTITYCLASS_MARGE:
        return axMARGE_REPOSITIONS;
    }
    return 0;
}

unsigned int Simp_Player_HUD::GetRepositionListSize() const
{
    if (!m_pxActor)
        return 0;
    switch (m_pxActor->GetClassification()) {
    case SIMP_ENTITYCLASS_BART:
        return 6;
    case SIMP_ENTITYCLASS_HOMER:
        return 7;
    case SIMP_ENTITYCLASS_LISA:
        return 5;
    case SIMP_ENTITYCLASS_MARGE:
        return 7;
    }
    return 0;
}

// Target lock, then the character's HUD page in this player's view. Offset by the view's screen position (left or
// right split-screen offset, elements moved for split screen); re-laid out when that changes.
void Simp_Player_HUD::Render()
{
    RenderTarget();
    SetHUDOffsetForWidescreen(true);
    Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)m_pxActor;
    if (pxPlayer->IsActive()) {
        unsigned int uCamIdx = pxPlayer->m_pxGameCamera->GetCameraIndex();
        Asura_GUIMenu_Menu_Page *pxHUD = Asura_GUIMenu_System::GetMenuPageByID(GetPlayerHudMenuID());
        if (pxHUD) {
            Asura_Camera::SetCameraIndex(uCamIdx);
            Asura_Render::Platform_ApplyCameraSettings();
            Asura_Vector_3 xPos;
            xPos.x = (float)Asura_Viewport::Width * Asura_Camera::GetViewingArea()->XOffset;
            xPos.y = (float)Asura_Viewport::Height * Asura_Camera::GetViewingArea()->YOffset;
            xPos.z = 0.0f;
            if (0.0f == xPos.x) {
                xPos.x += s_fLeftScreenXOffset;
                UnrepositionPlayerHUDForSplitscreen();
            } else {
                xPos.x += s_fRightScreenXOffset;
                RepositionPlayerHUDForSplitscreen();
            }
            bool bChanged = false;
            if (xPos.x != m_afLastLayoutOffset[0] || xPos.y != m_afLastLayoutOffset[1] ||
                xPos.z != m_afLastLayoutOffset[2])
                bChanged = true;
            if (bChanged) {
                m_afLastLayoutOffset[0] = xPos.x;
                m_afLastLayoutOffset[1] = xPos.y;
                m_afLastLayoutOffset[2] = xPos.z;
                pxHUD->SetLocalPos(xPos);
            }
            pxHUD->Update(1.0f);
            pxHUD->Render(0);
            Asura_Render::Platform_FlushDisplay();
        }
    }
    SetHUDOffsetForWidescreen(false);
}

// Target lock frame + health bar. Frame fits the projected corners of the target's reticle box (or a default size
// around its pos). Red = locked, pale = soft lock. A locked destructible that shows health gets a bar above the
// frame, coloured by health left.
void Simp_Player_HUD::RenderLockedHUD(const Simp_ClientEntity_PhysicalObject *pxObject, bool bTargeting, bool bLocked,
                                      bool bHealthBarOnly, bool bInvertHealth, bool bIsDestructible)
{
    unsigned int uCamIdx = ((Simp_ClientEntity_Player *)m_pxActor)->m_pxGameCamera->GetCameraIndex();
    bool bSoftLock = false;
    if (!bTargeting) {
        if (!bLocked)
            bSoftLock = true;
    }
    Asura_Camera::SetCameraIndex(uCamIdx);
    Asura_Render::Platform_ApplyCameraSettings();
    Asura_CameraData *pxCamera = Asura_Camera::s_pxCurrentCamera;
    Simp_ServerEntity_PhysicalObject *pxServerObject = Simp_ServerEntity_PhysicalObject::FindEntity(pxObject->GetGuid());
    float fMaxHealth = 100.0f;
    bool bShowHealth = true;
    if (pxServerObject) {
        fMaxHealth = pxServerObject->m_fInitialHealth;
        if (bIsDestructible) {
            Simp_ServerEntity_DestructibleObject *pxDestructible = (Simp_ServerEntity_DestructibleObject *)pxServerObject;
            if (pxDestructible) {
                bShowHealth = pxDestructible->m_bShowHealthBar;
                if (pxDestructible->m_uMobTargetType == 2)
                    bShowHealth = false;
            }
        } else {
            bIsDestructible = pxServerObject->m_bIsDestructible;
        }
    }
    unsigned short usClassification = pxObject->GetClassification();
    float fHealth = 0.0f;
    if (usClassification == SIMP_ENTITYCLASS_STUBBORNAPE || usClassification == SIMP_ENTITYCLASS_SELMATTY)
        bShowHealth = false;
    if (0.0f != fMaxHealth) {
        fHealth = (1.0f / fMaxHealth) * pxObject->GetHealth();
        if (bInvertHealth)
            fHealth = 1.0f - (1.0f / fMaxHealth) * pxObject->GetHealth();
    }
    Asura_Render::Platform_AllowFullScreenRendering();
    Asura_Vector_3 xLockPos = *pxObject->GetCurrentPosition();
    bool bDefaultReticle = true;
    xLockPos.y -= 2.0f;
    Asura_Vector_2 xScreenSpaceMax(-1e30f, -1e30f);
    Asura_Vector_2 xScreenSpaceMin(1e30f, 1e30f);
    if (pxObject) {
        Asura_Animation *pxAnimation = ((Simp_ClientEntity_PhysicalObject *)pxObject)->GetShapeInstance()->m_pxAnimation;
        if (pxAnimation && pxAnimation->Skin) {
            Asura_Bounding_Box xBB;
            Simp_ClientEntity_Actor *pxActor = Simp_ClientEntity_Actor::FindEntity(pxObject->GetGuid());
            if (pxActor)
                xBB = Simp_Dynamic_Extents::GetCollisionObject_ExtentsHandler(
                          Simp_Dynamic_Extents::GetReticleCollisionBoxFromBBType(pxActor->m_eBoundingBoxType),
                          pxActor->m_uActorBlueprintHashID, pxActor->GetGuid())->GetBoundingBox();
            else
                xBB = pxAnimation->Skin->m_xBB;
            Asura_Matrix_3x3 xOri = *pxObject->GetCurrentOrientation();
            Asura_Vector_3 xPos = *pxObject->GetCurrentPosition();
            if (!Asura_Camera::IsSphereInFrustum(xPos, xBB.CalculateRadius() * 0.5f)) {
                RenderPlayerSpecificTarget(0.0f, 0.0f, 0.0f, 0.0f, true);
                return;
            }
            for (int i = 0; i < 2; i++) {
                for (int j = 0; j < 2; j++) {
                    bool bUseMinY = j == 0;
                    bool bUseMinX = i == 0;
                    for (int k = 0; k < 2; k++) {
                        Asura_Vector_3 xCorner(bUseMinX ? xBB.MinX : xBB.MaxX, bUseMinY ? xBB.MinY : xBB.MaxY, k == 0 ? xBB.MinZ : xBB.MaxZ);
                        xCorner = xCorner * xOri;
                        xCorner = xCorner + xPos;
                        Asura_Camera::ProjectWorldCoordsToScreenSpace(xCorner, false);
                        if (xScreenSpaceMax.x < xCorner.x)
                            xScreenSpaceMax.x = xCorner.x;
                        if (xScreenSpaceMin.x > xCorner.x)
                            xScreenSpaceMin.x = xCorner.x;
                        if (xScreenSpaceMax.y < xCorner.y)
                            xScreenSpaceMax.y = xCorner.y;
                        if (xScreenSpaceMin.y > xCorner.y)
                            xScreenSpaceMin.y = xCorner.y;
                    }
                }
            }
            bDefaultReticle = false;
        }
    }
    if (!bDefaultReticle) {
        if (xScreenSpaceMax.x > 0.99f)
            xScreenSpaceMax.x = 0.99f;
        if (xScreenSpaceMin.x < 0.01f)
            xScreenSpaceMin.x = 0.01f;
        if (xScreenSpaceMax.y > 0.99f)
            xScreenSpaceMax.y = 0.99f;
        if (xScreenSpaceMin.y < 0.01f + 0.015f)
            xScreenSpaceMin.y = 0.01f + 0.015f;
    }
    bool bRenderForWidescreen = Asura_Render::s_bRenderForWidescreen;
    xScreenSpaceMax.x += 2.0f * pxCamera->ViewingArea.XOffset;
    xScreenSpaceMax.y += pxCamera->ViewingArea.YOffset;
    xScreenSpaceMin.x += 2.0f * pxCamera->ViewingArea.XOffset;
    xScreenSpaceMin.y += pxCamera->ViewingArea.YOffset;
    Asura_Render::SetRenderForWidescreen(false);
    Asura_Camera::ProjectWorldCoordsToScreenSpace(xLockPos, false);
    Asura_Vector_2 xLockCoords(xLockPos.x, xLockPos.y);
    if (xLockPos.z > 0.0f) {
        float fViewportWidth = pxCamera->ViewingArea.Width * (float)Asura_Viewport::Width;
        float fViewportHeight = pxCamera->ViewingArea.Height * (float)Asura_Viewport::Height;
        float fHealthBarLeft, fHealthBarTop;
        if (bDefaultReticle) {
            fHealthBarLeft = fViewportWidth * (xLockPos.x - 0.05f);
            fHealthBarTop = fViewportHeight * (xLockPos.y - 0.015f * 1.5f);
        } else {
            fHealthBarTop = fViewportHeight * (xScreenSpaceMin.y - 0.015f * 1.5f);
            fHealthBarLeft = fViewportWidth *
                             ((xScreenSpaceMin.x + (xScreenSpaceMax.x - xScreenSpaceMin.x) * 0.5f) - 0.05f);
        }
        Asura_Render::Overlay.TextureIndex = -1;
        Asura_Render::Overlay.TranslucencyMode = ASURA_TRANSLUCENCY_NORMAL;
        if ((bLocked && bIsDestructible && bShowHealth) || bHealthBarOnly) {
            unsigned int uColour;
            if (fHealth < 0.25f)
                uColour = 0xffff0000;
            else if (fHealth < 0.75f)
                uColour = 0xffffff00;
            else
                uColour = 0xff00ff00;
            float fHealthBarWidth = 0.1f * fViewportWidth;
            float fHealthBarHeight = 0.015f * fViewportHeight;
            Asura_Render::Overlay.SetRectXY(fHealthBarLeft, fHealthBarTop, fHealthBarWidth, fHealthBarHeight);
            Asura_Render::Overlay.Colour = 0x80000000;
            Asura_Render::Overlay.Render(true);
            Asura_Render::Overlay.SetRectXY(fHealthBarLeft, fHealthBarTop, fHealth * fHealthBarWidth, fHealthBarHeight);
            Asura_Render::Overlay.Colour = uColour;
            Asura_Render::Overlay.Render(true);
            if (bHealthBarOnly)
                Asura_Render::Platform_FlushDisplay();
        }
        if ((bTargeting || bSoftLock) && !bHealthBarOnly) {
            float fReticleSize = 1.0f / xLockPos.z;
            float fReticleCornerThickness = 0.005f * fViewportWidth;
            if (!bLocked)
                fReticleCornerThickness = 0.005f * fViewportWidth * 0.5f;
            float fReticleLeft, fReticleTop, fReticleRight, fReticleBottom, fReticleCornerLength;
            if (bDefaultReticle) {
                fReticleLeft = fViewportWidth * (xLockPos.x - 0.5f * fReticleSize);
                fReticleTop = xLockPos.y * fViewportHeight;
                fReticleRight = fViewportWidth * (xLockPos.x + 0.5f * fReticleSize);
                fReticleBottom = fViewportHeight * (xLockPos.y + 2.5f * fReticleSize);
                fReticleCornerLength = 0.025f * fViewportWidth;
            } else {
                fReticleLeft = xScreenSpaceMin.x * fViewportWidth;
                fReticleTop = xScreenSpaceMin.y * fViewportHeight;
                fReticleRight = xScreenSpaceMax.x * fViewportWidth;
                fReticleBottom = xScreenSpaceMax.y * fViewportHeight;
                float fShortSideLength = fReticleBottom - fReticleTop;
                fShortSideLength = fShortSideLength < fReticleRight - fReticleLeft ? fShortSideLength : fReticleRight - fReticleLeft;
                fReticleCornerLength = 0.25f * fShortSideLength;
            }
            if (!bSoftLock)
                Asura_Render::Overlay.Colour = 0xffff0000;
            else
                Asura_Render::Overlay.Colour = 0x80ff0000;
            Asura_Render::Overlay.SetRectXY(fReticleLeft, fReticleTop, fReticleCornerLength, fReticleCornerThickness);
            Asura_Render::Overlay.Render(true);
            Asura_Render::Overlay.SetRectXY(fReticleLeft, fReticleTop, fReticleCornerThickness, fReticleCornerLength);
            Asura_Render::Overlay.Render(true);
            Asura_Render::Overlay.SetRectXY(fReticleRight - fReticleCornerLength, fReticleTop, fReticleCornerLength,
                                            fReticleCornerThickness);
            Asura_Render::Overlay.Render(true);
            Asura_Render::Overlay.SetRectXY(fReticleRight - fReticleCornerThickness, fReticleTop, fReticleCornerThickness,
                                            fReticleCornerLength);
            Asura_Render::Overlay.Render(true);
            Asura_Render::Overlay.SetRectXY(fReticleLeft, fReticleBottom - fReticleCornerThickness, fReticleCornerLength,
                                            fReticleCornerThickness);
            Asura_Render::Overlay.Render(true);
            Asura_Render::Overlay.SetRectXY(fReticleLeft, fReticleBottom - fReticleCornerLength, fReticleCornerThickness,
                                            fReticleCornerLength);
            Asura_Render::Overlay.Render(true);
            Asura_Render::Overlay.SetRectXY(fReticleRight - fReticleCornerLength, fReticleBottom - fReticleCornerThickness,
                                            fReticleCornerLength, fReticleCornerThickness);
            Asura_Render::Overlay.Render(true);
            Asura_Render::Overlay.SetRectXY(fReticleRight - fReticleCornerThickness, fReticleBottom - fReticleCornerLength,
                                            fReticleCornerThickness, fReticleCornerLength);
            Asura_Render::Overlay.Render(true);
            RenderPlayerSpecificTarget(fReticleLeft, fReticleRight, fReticleTop, fReticleBottom, false);
        }
        Asura_Render::Platform_FlushDisplay();
    }
    Asura_Render::SetRenderForWidescreen(bRenderForWidescreen);
}

void Simp_Player_HUD::RenderPlayerSpecificTarget(float /*fX*/, float /*fY*/, float /*fWidth*/, float /*fHeight*/,
                                                 bool /*bFlag*/)
{
}

// Lock frame around the player's target: locked if the lock is on it, the soft lock otherwise.
void Simp_Player_HUD::RenderTarget()
{
    Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)m_pxActor;
    Simp_ClientEntity_PhysicalObject *pxTarget = Simp_ClientEntity_PhysicalObject::FindEntity(pxPlayer->m_uTargetGuid);
    if (pxTarget) {
        if (pxPlayer->m_uLockedGuid == pxPlayer->m_uTargetGuid)
            RenderLockedHUD(pxTarget, true, pxPlayer->m_uLockedGuid == pxPlayer->m_uTargetGuid, false, false, false);
        else if (pxPlayer->m_uLockedGuid && ShouldShowSoftLock())
            RenderLockedHUD(pxTarget, false, false, false, false, false);
    }
}

// The character's collectibles found in a level (-1 = current level).
unsigned int Simp_Player_HUD::GetNumberOfCollectiblesFoundInLevel(int iLevel)
{
    unsigned int uNumFound = 0;
    unsigned int uLevel = 0;
    Simp_CollectibleTracking *pxCollectibles = GetCollectibleData();
    if (!pxCollectibles)
        return 0;
    if (iLevel == -1) {
        Asura_String xLevelName(Simp_Settings::s_acLevelName);
        Asura_StringUtil::MakeUppercase(xLevelName.Buffer);
        for (; uLevel < 16; uLevel++) {
            if (Asura_String(pxCollectibles[uLevel].m_pszLevelName).LengthInCharacters == 0)
                return 0;
            if (Asura_StringUtil::Contains(xLevelName.Buffer, pxCollectibles[uLevel].m_pszLevelName))
                break;
        }
    } else {
        uLevel = iLevel;
    }
    for (unsigned int i = 0; i < 16; i++) {
        if (pxCollectibles[uLevel].m_aiCollectibleID[i] != -1 &&
            PlayerHasCollectible(pxCollectibles[uLevel].m_aiCollectibleID[i]))
            uNumFound++;
    }
    return uNumFound;
}

// The character's collectibles in a level (-1 = current level).
unsigned int Simp_Player_HUD::GetNumberOfCollectiblesInLevel(int iLevel)
{
    unsigned int uNumCollectibles = 0;
    unsigned int uLevel = 0;
    Simp_CollectibleTracking *pxCollectibles = GetCollectibleData();
    if (!pxCollectibles)
        return 0;
    if (iLevel == -1) {
        Asura_String xLevelName(Simp_Settings::s_acLevelName);
        Asura_StringUtil::MakeUppercase(xLevelName.Buffer);
        for (; uLevel < 16; uLevel++) {
            if (Asura_String(pxCollectibles[uLevel].m_pszLevelName).LengthInCharacters == 0)
                return 0;
            if (Asura_StringUtil::Contains(xLevelName.Buffer, pxCollectibles[uLevel].m_pszLevelName))
                break;
        }
    } else {
        uLevel = iLevel;
    }
    for (unsigned int i = 0; i < 16; i++) {
        if (pxCollectibles[uLevel].m_aiCollectibleID[i] != -1)
            uNumCollectibles++;
    }
    return uNumCollectibles;
}

// Checkpoint notice shows for 3s. A loaded checkpoint hides it.
void Simp_Player_HUD::NotifyHUDOfCheckpoint()
{
    s_bCheckpointVisible = true;
    s_fCheckpointTimeout = 3.0f + Asura_Timers::GetLocalScaledTime();
}

void Simp_Player_HUD::NotifyHUDOfCheckpointLoaded(bool bLoaded)
{
    s_bCheckpointLoaded = bLoaded;
    if (bLoaded) {
        s_bCheckpointVisible = false;
        s_fCheckpointTimeout = 0.0f;
    }
}

// Shows a gesture icon for 3s; icon 0 hides it.
void Simp_Player_HUD::ShowGestureIcon(GESTURE_ICON eIcon)
{
    s_eGestureToShow = eIcon;
    if (!eIcon)
        s_fGestureTimeout = 0.0f;
    else
        s_fGestureTimeout = 3.0f + Asura_Timers::GetLocalScaledTime();
}

void Simp_Player_HUD::SetCanDropin(bool bCanDropin)
{
    s_bCanDropin = bCanDropin && !s_bSinglePlayerLevel;
}

// Cliches found in a level (-1 = current level).
unsigned int Simp_Player_HUD::GetNumberOfClichesFound(int iLevel)
{
    unsigned int uNumFound = 0;
    unsigned int uLevel = 0;
    Simp_PlayerProfile *pxProfile = Simp_Settings::GetPlayerProfile(0);
    Simp_CollectibleTracking *pxCliches = s_axCliches;
    if (!pxCliches)
        return 0;
    if (iLevel == -1) {
        Asura_String xLevelName(Simp_Settings::s_acLevelName);
        Asura_StringUtil::MakeUppercase(xLevelName.Buffer);
        for (; uLevel < 20; uLevel++) {
            if (Asura_String(pxCliches[uLevel].m_pszLevelName).LengthInCharacters == 0)
                return 0;
            if (Asura_StringUtil::Contains(xLevelName.Buffer, pxCliches[uLevel].m_pszLevelName))
                break;
        }
    } else {
        uLevel = iLevel;
    }
    for (unsigned int i = 0; i < 16; i++) {
        int iCliche = pxCliches[uLevel].m_aiCollectibleID[i];
        if (iCliche != -1 && Simp_PlayerProfile::IsBitSet(pxProfile->m_aucCliche, iCliche, 40))
            uNumFound++;
    }
    return uNumFound;
}

// True if a cliche ID is one of any level's cliches.
bool Simp_Player_HUD::IsClicheValid(int iCliche)
{
    for (unsigned int uLevel = 0; uLevel < 20; uLevel++) {
        for (unsigned int i = 0; i < 16; i++) {
            if (iCliche == s_axCliches[uLevel].m_aiCollectibleID[i])
                return true;
        }
    }
    return false;
}

// Cliches in a level (-1 = current level).
unsigned int Simp_Player_HUD::GetNumberOfCliches(int iLevel)
{
    unsigned int uNumCliches = 0;
    unsigned int uLevel = 0;
    Simp_CollectibleTracking *pxCliches = s_axCliches;
    if (!pxCliches)
        return 0;
    if (iLevel == -1) {
        Asura_String xLevelName(Simp_Settings::s_acLevelName);
        Asura_StringUtil::MakeUppercase(xLevelName.Buffer);
        for (; uLevel < 20; uLevel++) {
            if (Asura_String(pxCliches[uLevel].m_pszLevelName).LengthInCharacters == 0)
                return 0;
            if (Asura_StringUtil::Contains(xLevelName.Buffer, pxCliches[uLevel].m_pszLevelName))
                break;
        }
    } else {
        uLevel = iLevel;
    }
    for (unsigned int i = 0; i < 16; i++) {
        if (pxCliches[uLevel].m_aiCollectibleID[i] != -1)
            uNumCliches++;
    }
    return uNumCliches;
}

// Dialogue system's subtitle renderer. Sets the subtitle text when it changes and shows it if subtitles are on.
void Simp_Player_HUD::RenderSubtitles(const wchar_t *pwszText)
{
    static unsigned int uLastDisplayedHashID;
    unsigned int uHashID = Asura_GetHashID_Binary(pwszText, wcslen(pwszText) * 2);
    if (uHashID != uLastDisplayedHashID) {
        Asura_GUIMenu_Element_Text *pxSubtitle =
            (Asura_GUIMenu_Element_Text *)Asura_GUIMenu_System::FindRootObjectByID(0x0ba8ee2a);
        if (!pxSubtitle) {
            s_bSubtitleVisible = false;
            return;
        }
        pxSubtitle->SetText(pwszText);
        uLastDisplayedHashID = uHashID;
    }
    s_bSubtitleVisible = Simp_Menus::s_bSubtitlesOn;
}

// A new health upgrade shows its power-up screen (once) and plays the upgrade sound.
void Simp_Player_HUD::CheckForUpgrades()
{
    if (!s_bCheckpointLoaded && s_uLastHealthLevel < Simp_PlayerUpgrades::m_xFlags.m_uHealthLevel && !s_bCheckpointLoaded) {
        if (!s_bDisableInterruptScreens && !Asura_Render::s_bCutsceneHasCameraControl) {
            if (!Simp_PlayerProfile::IsBitSet(Simp_Settings::GetPlayerProfile(0)->m_aucExtraCollection, 9, 11)) {
                Simp_PlayerProfile *pxProfile = Simp_Settings::GetPlayerProfile(0);
                Simp_PlayerProfile::SetBit(pxProfile->m_aucExtraCollection, 9, 11);
                pxProfile->m_bIsChanged = true;
            }
            s_uPowerupToShow = 9;
            if (Asura_GUIMenu_System::InitMenuPageData(0x421bb19b, false))    // "PowerupInterrupt_Wii"
                s_uNumActivePowerupInterrupts = 1;
            s_bInterruptContinueButtonActive = false;
            s_fInterruptScreenTimeout = 0.5f + Asura_Timers::GetLocalUnscaledTime();
        }
        const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x80485c07, false);
        if (pxEvent)
            Asura_Sound_Event_System::PlayEvent(pxEvent, 0, 0, 1.0f);
    }
    s_uLastHealthLevel = Simp_PlayerUpgrades::m_xFlags.m_uHealthLevel;
}

float Simp_Player_HUD::GetCollectibleTimeout()
{
    return 5.0f;
}

// Zero health shows while the player is inactive or dead.
bool Simp_Player_HUD::ShouldShowZeroHealth()
{
    Simp_ClientEntity_Actor *pxActor = (Simp_ClientEntity_Actor *)m_pxActor;
    return pxActor->m_bIsDazed || pxActor->IsDead();
}
