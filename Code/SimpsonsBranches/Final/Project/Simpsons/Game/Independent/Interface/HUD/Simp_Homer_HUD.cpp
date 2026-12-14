// Homer's HUD. Health/power from the player HUD; adds the Homerball calorie bar (empty if the level name contains
// "LOC"), boost and slam prompts, helium and gummi meters, and an interrupt when the Helium Homer or Gummi Homer
// power becomes available. Console vars registered at reset; HUD file loaded on request. Tracks Homer's
// collectibles (Duff caps) per level and shows the collected count for a while.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
// NOTE: defined before the HUD tables of Simp_Platform_HUD_IDs.h are included, so it gets constructed first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Simp_Platform_HUD_IDs.h"
#include "Simp_Homer_HUD.h"
#include "Simp_PlayerUpgrades.h"
#include "Simp_PlayerProfile.h"
#include "Simp_Settings.h"
#include "Simp_ClientEntity_Homer.h"
#include "Asura_String.h"
#include "Asura_StringUtil.h"
#include "Asura_Timers.h"
#include "Asura_Maths.h"
#include "Asura_RoundToInt.h"
#include "Asura_CommandConsole.h"
#include "Asura_GUIMenu_Root.h"
#include "Asura_GUIMenu_System.h"
#include "Asura_GUIMenu_MessagePump.h"
#include "Asura_ChunkLoading_System.h"

// Homer's collectibles per level: level name and collectible IDs (-1 = none). The last six records are unused.
Simp_CollectibleTracking Simp_Homer_HUD::s_axCollectibles[16] =
{
    { "01_LOC",  {  1,  2,  3,  4,  5, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "02_BMB",  {  7,  8,  9, 10, 11, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "03_80B",  { 12, 13, 14, 15, 16, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "08_SHAD", { 18, 19, 20, 21, 22, 23, 24, 25, 26, -1, -1, -1, -1, -1, -1, -1 } },
    { "09_DSSS", { 28, 29, 30, 31, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "10_BARG", { 32, 33, 34, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "11_NEVQ", { 35, 36, 37, 38, 39, 40, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "13_MOH",  { 42, 43, 44, 45, 46, 47, 48, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "14_BSH",  { 50, 51, 52, 53, 54, 55, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "15_RWC",  { 57, 58, 59, 60, 61, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "",        { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "",        { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "",        { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "",        { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "",        { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "",        { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } }
};

// HUD state the menu page reads through its console variables.
bool Simp_Homer_HUD::s_bHUDVisible;
bool Simp_Homer_HUD::s_bHealthActive;
bool Simp_Homer_HUD::s_bBallOn = true;
bool Simp_Homer_HUD::s_bBoostOn;
bool Simp_Homer_HUD::s_bSlamOn;
bool Simp_Homer_HUD::s_bSlamInAir;
bool Simp_Homer_HUD::s_bHeliumOn;
bool Simp_Homer_HUD::s_bGummiOn;
bool Simp_Homer_HUD::s_bHeliumHomerWasAvailable;
bool Simp_Homer_HUD::s_bGummiHomerWasAvailable;
bool Simp_Homer_HUD::s_bCameraActive;
bool Simp_Homer_HUD::s_bInvincible;
bool Simp_Homer_HUD::s_bInvincibleFlash;
bool Simp_Homer_HUD::s_bPowerBarVisible;
bool Simp_Homer_HUD::s_bHasHomerBallCalories;
bool Simp_Homer_HUD::s_bHasHeliumCalories;
bool Simp_Homer_HUD::s_bHasGummiCalories;
bool Simp_Homer_HUD::s_bShowPlayerCollectible;
unsigned int Simp_Homer_HUD::s_uNumCollectibles;
unsigned int Simp_Homer_HUD::s_uTotalCollectibles;
float Simp_Homer_HUD::s_fCollectibleTimeout;

// Registers the console variables and, if asked, loads Homer's HUD file.
void Simp_Homer_HUD::Initialise(bool bFlag)
{
    SetupStatics();

    if (bFlag) {
        char szFilename[256];
        Asura_PrintfToBfr(szFilename, "GUIMenu\\HomerHUD.guiBE", 0xffffffff, true);
        Asura_ChunkLoading_System::LoadAsuraFile(szFilename);
    }
}

// Destroys Homer's HUD menu page.
void Simp_Homer_HUD::Shutdown()
{
    Asura_GUIMenu_System::DestroyMenuPage(0xbebcddbc, false);    // "HomerHUD_Wii"
}

// Registers the HUD's console variables (removed at reset).
void Simp_Homer_HUD::SetupStatics()
{
    Asura_CommandConsole::AddVar(L"HUD.Homer.Visible", &s_bHUDVisible, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Homer.HealthActive", &s_bHealthActive, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Homer.BallOn", &s_bBallOn, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Homer.BoostOn", &s_bBoostOn, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Homer.SlamOn", &s_bSlamOn, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Homer.SlamInAir", &s_bSlamInAir, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Homer.HeliumOn", &s_bHeliumOn, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Homer.GummiActive", &s_bGummiOn, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Homer.CameraIconActive", &s_bCameraActive, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Homer.IsInvincible", &s_bInvincible, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Homer.IsInvincibilityBlinking", &s_bInvincibleFlash,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Homer.ShowCollectibleCount", &s_bShowPlayerCollectible,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Homer.PowerBarVisible", &s_bPowerBarVisible, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Homer.HasHomerBallCalories", &s_bHasHomerBallCalories,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Homer.HasHeliumCalories", &s_bHasHeliumCalories,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Homer.HasGummiCalories", &s_bHasGummiCalories,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
}

Simp_Homer_HUD::Simp_Homer_HUD(Simp_ClientEntity_PhysicalObject *pxActor)
    : Simp_Player_HUD(pxActor)
{
    Asura_GUIMenu_System::InitMenuPageData(0xbebcddbc, false);    // "HomerHUD_Wii"
    s_bHUDVisible = false;

    m_ePlayerCollectibleType = SIMP_PU_HOMERBEER;

    s_bHeliumHomerWasAvailable = Simp_PlayerUpgrades::m_xFlags.m_bHeliumHomerPermitted;
    s_bGummiHomerWasAvailable = Simp_PlayerUpgrades::m_xFlags.m_bGummiHomerPermitted;
}

Simp_Homer_HUD::~Simp_Homer_HUD()
{
    Asura_GUIMenu_System::DeInitMenuPageData(0xbebcddbc);    // "HomerHUD_Wii"
}

// Updates the bars and prompts from Homer's state. The helium meter shows at least 1 while he's Helium Homer.
void Simp_Homer_HUD::Update()
{
    Simp_Player_HUD::Update();

    Simp_ClientEntity_Homer *pxHomer = (Simp_ClientEntity_Homer *)m_pxActor;
    if (pxHomer) {
        s_bHUDVisible = pxHomer->IsActive() && !Simp_Settings::IsWiiMoment();

        unsigned int uCalories = Simp_PlayerUpgrades::m_xFlags.m_bHomerballPermitted ? RoundToInt(pxHomer->GetCalories()) : 0;
        s_bHasHomerBallCalories = uCalories != 0;

        Asura_String xLevelName(Simp_Settings::s_acLevelName);
        Asura_StringUtil::MakeUppercase(xLevelName.Buffer);
        if (Asura_StringUtil::Contains(xLevelName.Buffer, "LOC")) {
            uCalories = 0;
        }

        Asura_GUIMenu_MessagePump::PostMessage(0x26bd2052, 0xffffffff, 0x10001,
                                               Asura_GUIMenu_Root::ASURA_GUIMENU_TYPEID_WIDGET_PROGRESSBAR,
                                               RoundToInt(100.0f * (float)uCalories));

        s_bBallOn = Simp_PlayerUpgrades::m_xFlags.m_bHomerballPermitted;
        s_bBoostOn = (pxHomer->m_eBallState == SIMP_HOMER_FAT_BALL || pxHomer->m_eBallState == SIMP_HOMER_FIRE_BALL) &&
                     s_bBallOn;
        s_bSlamOn = (pxHomer->m_eBallState == SIMP_HOMER_FAT_BALL || pxHomer->m_eBallState == SIMP_HOMER_FIRE_BALL) &&
                    s_bBallOn;
        s_bSlamInAir = s_bBallOn && pxHomer->CanDoInAirSlam();

        // NOTE: the helium is read into a local before it is scaled, as the build needs.
        unsigned int uHeliumLevel;
        if (Simp_PlayerUpgrades::m_xFlags.m_bHeliumHomerPermitted) {
            float fHelium = pxHomer->m_fHelium;
            uHeliumLevel = RoundToInt(Asura_Maths::ClampToRange(10.0f * (100.0f * fHelium), 0.0f, 100.0f));
        } else {
            uHeliumLevel = 0;
        }
        s_bHasHeliumCalories = uHeliumLevel != 0;
        if (pxHomer->m_eBallState == SIMP_HOMER_HELIUM_BALL && uHeliumLevel == 0) {
            uHeliumLevel = 1;
        }
        Asura_GUIMenu_MessagePump::PostMessage(0xe26025c4, 0xffffffff, 0x10001,
                                               Asura_GUIMenu_Root::ASURA_GUIMENU_TYPEID_WIDGET_PROGRESSBAR,
                                               RoundToInt(100.0f * (float)uHeliumLevel));
        s_bHeliumOn = uHeliumLevel != 0;

        unsigned int uGummiLevel = Simp_PlayerUpgrades::m_xFlags.m_bGummiHomerPermitted ?
            RoundToInt(Asura_Maths::ClampToRange(pxHomer->m_fGummi, 0.0f, 1000.0f)) : 0;
        s_bHasGummiCalories = uGummiLevel != 0;
        Asura_GUIMenu_MessagePump::PostMessage(0x3375064e, 0xffffffff, 0x10001,
                                               Asura_GUIMenu_Root::ASURA_GUIMENU_TYPEID_WIDGET_PROGRESSBAR,
                                               RoundToInt(100.0f * (float)uGummiLevel));
        s_bGummiOn = pxHomer->m_eBallState == SIMP_HOMER_GUMMI;
    }
}

unsigned int Simp_Homer_HUD::GetPlayerHudMenuID() const
{
    return 0xbebcddbc;    // "HomerHUD_Wii"
}

unsigned int Simp_Homer_HUD::GetPlayerHealthBarID() const
{
    return 0x1c6a627c;
}

unsigned int Simp_Homer_HUD::GetPlayerPowerBarID() const
{
    return 0x1a46d885;
}

bool Simp_Homer_HUD::PlayerHasCollectible(unsigned int uIndex)
{
    return Simp_PlayerProfile::IsBitSet(Simp_Settings::GetPlayerProfile(0)->m_aucHomer, uIndex, 72);
}

// Shows a powerup interrupt when the Helium Homer or Gummi Homer power became available (not right after a
// checkpoint load).
void Simp_Homer_HUD::CheckForUpgrades()
{
    if (!Simp_Player_HUD::s_bCheckpointLoaded) {
        if (s_bHeliumHomerWasAvailable != Simp_PlayerUpgrades::m_xFlags.m_bHeliumHomerPermitted) {
            DisplayPowerupInterrupt(0);
        }

        if (s_bGummiHomerWasAvailable != Simp_PlayerUpgrades::m_xFlags.m_bGummiHomerPermitted) {
            DisplayPowerupInterrupt(1);
        }
    }

    s_bHeliumHomerWasAvailable = Simp_PlayerUpgrades::m_xFlags.m_bHeliumHomerPermitted;
    s_bGummiHomerWasAvailable = Simp_PlayerUpgrades::m_xFlags.m_bGummiHomerPermitted;

    Simp_Player_HUD::CheckForUpgrades();
}

// Returns a collectible's bit index by level number and slot, or -1.
int Simp_Homer_HUD::GetCollectibleBitIndex(int iLevel, int iCollectible)
{
    int iRetVal = -1;

    if (iLevel >= 0 && iLevel < 16) {
        if (iCollectible >= 0 && iCollectible < 16) {
            iRetVal = s_axCollectibles[iLevel].m_aiCollectibleID[iCollectible];
        }
    }

    return iRetVal;
}

// Returns a collectible's bit index by level name and slot, or -1. 0 if the name matches no level.
int Simp_Homer_HUD::GetCollectibleBitIndex(char *pcLevelName, int iCollectible)
{
    int iRetVal = -1;
    unsigned int uLevel = 0;

    if (pcLevelName) {
        Asura_String xLevelName(pcLevelName);
        Asura_StringUtil::MakeUppercase(xLevelName.Buffer);

        for (; uLevel < 16; uLevel++) {
            if (Asura_String(s_axCollectibles[uLevel].m_pszLevelName).LengthInCharacters == 0) {
                return 0;
            }
            if (Asura_StringUtil::Contains(xLevelName.Buffer, s_axCollectibles[uLevel].m_pszLevelName)) {
                break;
            }
        }

        if (iCollectible >= 0 && iCollectible < 16) {
            iRetVal = s_axCollectibles[uLevel].m_aiCollectibleID[iCollectible];
        }
    }

    return iRetVal;
}

// Shows the collected count with a timeout, or hides it if nothing's been collected.
void Simp_Homer_HUD::ShowPlayerCollectible(unsigned int uNumCollectibles, unsigned int uTotalCollectibles)
{
    if (uNumCollectibles == 0) {
        s_bShowPlayerCollectible = false;
        s_fCollectibleTimeout = 0.0f;
    } else {
        float fTime = Asura_Timers::s_fLocalScaledTime;
        s_bShowPlayerCollectible = true;
        s_uNumCollectibles = uNumCollectibles;
        s_uTotalCollectibles = uTotalCollectibles;
        s_fCollectibleTimeout = fTime + Simp_Player_HUD::GetCollectibleTimeout();
    }
}

// Posts the collected and total counts until the timeout runs out.
void Simp_Homer_HUD::UpdatePlayerCollectible()
{
    if (s_bShowPlayerCollectible) {
        if (0.0f != s_fCollectibleTimeout && Asura_Timers::GetLocalScaledTime() < s_fCollectibleTimeout) {
            s_bShowPlayerCollectible = true;
            Asura_GUIMenu_MessagePump::PostMessage(0x86784bfe, 0xffffffff, 0x10001,
                                                   Asura_GUIMenu_Root::ASURA_GUIMENU_TYPEID_WIDGET_NUMERIC,
                                                   s_uNumCollectibles);
            Asura_GUIMenu_MessagePump::PostMessage(0x5bec2e9b, 0xffffffff, 0x10001,
                                                   Asura_GUIMenu_Root::ASURA_GUIMENU_TYPEID_WIDGET_NUMERIC,
                                                   s_uTotalCollectibles);
        } else {
            s_fCollectibleTimeout = 0.0f;
            s_bShowPlayerCollectible = false;
        }
    }
}

// True if the collectible is placed in any level.
bool Simp_Homer_HUD::DoesCollectibleExistInGame(int iCollectible)
{
    for (unsigned int uLevel = 0; uLevel < 16; uLevel++) {
        for (unsigned int uIndex = 0; uIndex < 16; uIndex++) {
            if (iCollectible == s_axCollectibles[uLevel].m_aiCollectibleID[uIndex]) {
                return true;
            }
        }
    }
    return false;
}

// Counts every collectible placed in a level.
int Simp_Homer_HUD::GetNumberOfValidCollectiblesInGame()
{
    int iCount = 0;
    for (unsigned int uLevel = 0; uLevel < 16; uLevel++) {
        for (unsigned int uIndex = 0; uIndex < 16; uIndex++) {
            if (s_axCollectibles[uLevel].m_aiCollectibleID[uIndex] != -1) {
                iCount++;
            }
        }
    }
    return iCount;
}
