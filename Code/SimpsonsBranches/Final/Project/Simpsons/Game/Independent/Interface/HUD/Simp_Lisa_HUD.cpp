// Lisa's HUD. Health/power from the player HUD; adds the saxophone prompt (hidden in DDR mode), Hand of Buddha
// prompts, and an interrupt when Hand of Buddha smash/lightning or sax level 2 becomes available. Console vars
// registered at reset; HUD file loaded on request. Tracks Lisa's collectibles (Malibu Stacy seals) per level and
// shows the collected count for a while.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
// NOTE: defined before the HUD tables of Simp_Platform_HUD_IDs.h are included, so it gets constructed first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Simp_Platform_HUD_IDs.h"
#include "Simp_Lisa_HUD.h"
#include "Simp_PlayerUpgrades.h"
#include "Simp_PlayerProfile.h"
#include "Simp_Settings.h"
#include "Simp_ClientEntity_Lisa.h"
#include "Simp_ServerEntity_HandOfBuddha.h"
#include "Asura_String.h"
#include "Asura_StringUtil.h"
#include "Asura_Timers.h"
#include "Asura_CommandConsole.h"
#include "Asura_GUIMenu_Root.h"
#include "Asura_GUIMenu_System.h"
#include "Asura_GUIMenu_MessagePump.h"
#include "Asura_ChunkLoading_System.h"

// Lisa's collectibles per level: level name and collectible IDs (-1 = none). The last nine records are unused.
Simp_CollectibleTracking Simp_Lisa_HUD::s_axCollectibles[16] =
{
    { "04_TREE", {  1,  2,  3,  4, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "05_MOB",  {  6,  7,  8,  9, 10, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "06_CCPE", { 12, 13, 14, 15, 16, 17, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "07_DOD",  { 19, 20, 21, 22, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "12_GTS",  { 24, 25, 26, 27, 28, 29, 30, 31, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "14_BSH",  { 32, 33, 34, 35, 36, 37, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "16_MTP",  { 39, 40, 41, 42, 43, 44, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "",        { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "",        { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "",        { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "",        { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "",        { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "",        { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "",        { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "",        { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "",        { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } }
};

// HUD state the menu page reads through its console variables.
bool Simp_Lisa_HUD::s_bHUDVisible;
bool Simp_Lisa_HUD::s_bHealthActive;
bool Simp_Lisa_HUD::s_bSaxaphoneOn = true;
bool Simp_Lisa_HUD::s_bHOBIsActive;
bool Simp_Lisa_HUD::s_bHOBCanPickup;
bool Simp_Lisa_HUD::s_bHOBCanFlick;
bool Simp_Lisa_HUD::s_bHOBCanUseLightning;
bool Simp_Lisa_HUD::s_bLisaSmashWasAvailable;
bool Simp_Lisa_HUD::s_bLisaLightningWasAvailable;
bool Simp_Lisa_HUD::s_bLisaSax2WasAvailable;
bool Simp_Lisa_HUD::s_bCameraActive;
bool Simp_Lisa_HUD::s_bInvincible;
bool Simp_Lisa_HUD::s_bInvincibleFlash;
bool Simp_Lisa_HUD::s_bPowerBarVisible;
bool Simp_Lisa_HUD::s_bShowPlayerCollectible;
unsigned int Simp_Lisa_HUD::s_uNumCollectibles;
unsigned int Simp_Lisa_HUD::s_uTotalCollectibles;
float Simp_Lisa_HUD::s_fCollectibleTimeout;

// Registers the console variables and, if asked, loads Lisa's HUD file.
void Simp_Lisa_HUD::Initialise(bool bFlag)
{
    Asura_CommandConsole::AddVar(L"HUD.Lisa.Visible", &s_bHUDVisible, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Lisa.HealthActive", &s_bHealthActive, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Lisa.SaxaphoneOn", &s_bSaxaphoneOn, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Lisa.HOBIsActive", &s_bHOBIsActive, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Lisa.HOBCanPickup", &s_bHOBCanPickup, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Lisa.HOBCanFlick", &s_bHOBCanFlick, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Lisa.HOBCanUseLightning", &s_bHOBCanUseLightning,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Lisa.CameraIconActive", &s_bCameraActive, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Lisa.IsInvincible", &s_bInvincible, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Lisa.IsInvincibilityBlinking", &s_bInvincibleFlash,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Lisa.ShowCollectibleCount", &s_bShowPlayerCollectible,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Lisa.PowerBarVisible", &s_bPowerBarVisible, Asura_CommandConsole::REMOVE_AT_RESET, 0);

    if (bFlag) {
        char szFilename[256];
        Asura_PrintfToBfr(szFilename, "GUIMenu\\LisaHUD.guiBE", 0xffffffff, true);
        Asura_ChunkLoading_System::LoadAsuraFile(szFilename);
    }
}

// Destroys Lisa's HUD menu page.
void Simp_Lisa_HUD::Shutdown()
{
    Asura_GUIMenu_System::DestroyMenuPage(0x4487e9a4, false);    // "LisaHUD_Wii"
}

Simp_Lisa_HUD::Simp_Lisa_HUD(Simp_ClientEntity_PhysicalObject *pxActor)
    : Simp_Player_HUD(pxActor)
{
    Asura_GUIMenu_System::InitMenuPageData(0x4487e9a4, false);    // "LisaHUD_Wii"
    s_bHUDVisible = false;

    m_ePlayerCollectibleType = SIMP_PU_LISADOLL;

    s_bLisaSmashWasAvailable = Simp_PlayerUpgrades::m_xFlags.m_bHandOfBuddhaFlickPermitted;
    s_bLisaLightningWasAvailable = Simp_PlayerUpgrades::m_xFlags.m_bHandOfBuddhaLightningPermitted;
    s_bLisaSax2WasAvailable = Simp_PlayerUpgrades::m_uLisaSaxaphoneStunLevel == 2;
}

Simp_Lisa_HUD::~Simp_Lisa_HUD()
{
    Asura_GUIMenu_System::DeInitMenuPageData(0x4487e9a4);    // "LisaHUD_Wii"
}

// Updates the saxophone and Hand of Buddha prompts from Lisa's state.
void Simp_Lisa_HUD::Update()
{
    Simp_Player_HUD::Update();

    Simp_ClientEntity_Lisa *pxLisa = (Simp_ClientEntity_Lisa *)m_pxActor;
    if (pxLisa) {
        s_bHUDVisible = pxLisa->IsActive();
        s_bSaxaphoneOn = !pxLisa->m_bIsInDDRMode;

        Asura_GUIMenu_MessagePump::PostMessage(0x235a7a9f, 0xffffffff, 0x10001,
                                               Asura_GUIMenu_Root::ASURA_GUIMENU_TYPEID_WIDGET_PROGRESSBAR, 0);

        s_bHOBIsActive = Simp_ServerEntity_HandOfBuddha::s_bAnyHoBActive;
        s_bHOBCanPickup = Simp_ServerEntity_HandOfBuddha::s_bAnyHoBActive;
        s_bHOBCanFlick = Simp_PlayerUpgrades::m_xFlags.m_bHandOfBuddhaFlickPermitted;
        s_bHOBCanUseLightning = Simp_PlayerUpgrades::m_xFlags.m_bHandOfBuddhaLightningPermitted;
    }
}

unsigned int Simp_Lisa_HUD::GetPlayerHudMenuID() const
{
    return 0x4487e9a4;    // "LisaHUD_Wii"
}

unsigned int Simp_Lisa_HUD::GetPlayerHealthBarID() const
{
    return 0xb7f082c6;
}

unsigned int Simp_Lisa_HUD::GetPlayerPowerBarID() const
{
    return 0x2f92158f;
}

bool Simp_Lisa_HUD::PlayerHasCollectible(unsigned int uIndex)
{
    return Simp_PlayerProfile::IsBitSet(Simp_Settings::GetPlayerProfile(0)->m_aucLisa, uIndex, 56);
}

// Shows a powerup interrupt when a Hand of Buddha power or the second saxophone level became available (not right
// after a checkpoint load).
void Simp_Lisa_HUD::CheckForUpgrades()
{
    if (!Simp_Player_HUD::s_bCheckpointLoaded) {
        if (s_bLisaSmashWasAvailable != Simp_PlayerUpgrades::m_xFlags.m_bHandOfBuddhaFlickPermitted) {
            DisplayPowerupInterrupt(4);
        }

        if (s_bLisaLightningWasAvailable != Simp_PlayerUpgrades::m_xFlags.m_bHandOfBuddhaLightningPermitted) {
            DisplayPowerupInterrupt(5);
        }

        if (s_bLisaSax2WasAvailable != (Simp_PlayerUpgrades::m_uLisaSaxaphoneStunLevel == 2)) {
            DisplayPowerupInterrupt(6);
        }
    }

    s_bLisaSmashWasAvailable = Simp_PlayerUpgrades::m_xFlags.m_bHandOfBuddhaFlickPermitted;
    s_bLisaLightningWasAvailable = Simp_PlayerUpgrades::m_xFlags.m_bHandOfBuddhaLightningPermitted;
    s_bLisaSax2WasAvailable = Simp_PlayerUpgrades::m_uLisaSaxaphoneStunLevel == 2;

    Simp_Player_HUD::CheckForUpgrades();
}

// Hides the camera icon while Lisa is using the Hand of Buddha.
bool Simp_Lisa_HUD::ShouldHideCameraIcon()
{
    Simp_ClientEntity_Lisa *pxLisa = (Simp_ClientEntity_Lisa *)m_pxActor;
    if (pxLisa == 0) {
        return false;
    }
    return pxLisa->IsUsingHOB();
}

// Returns a collectible's bit index by level number and slot, or -1.
int Simp_Lisa_HUD::GetCollectibleBitIndex(int iLevel, int iCollectible)
{
    int iRetVal = -1;

    if (iLevel >= 0 && iLevel < 16) {
        if (iCollectible >= 0 && iCollectible < 16) {
            iRetVal = s_axCollectibles[iLevel].m_aiCollectibleID[iCollectible];
        }
    }

    return iRetVal;
}

// Collectible bit index by level name and slot, or -1. A blank record ends the search with 0. Record index after
// the loop isn't range-checked.
int Simp_Lisa_HUD::GetCollectibleBitIndex(char *pcLevelName, int iCollectible)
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
void Simp_Lisa_HUD::ShowPlayerCollectible(unsigned int uNumCollectibles, unsigned int uTotalCollectibles)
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
void Simp_Lisa_HUD::UpdatePlayerCollectible()
{
    if (s_bShowPlayerCollectible) {
        if (0.0f != s_fCollectibleTimeout && Asura_Timers::GetLocalScaledTime() < s_fCollectibleTimeout) {
            s_bShowPlayerCollectible = true;
            Asura_GUIMenu_MessagePump::PostMessage(0x703422b4, 0xffffffff, 0x10001,
                                                   Asura_GUIMenu_Root::ASURA_GUIMENU_TYPEID_WIDGET_NUMERIC,
                                                   s_uNumCollectibles);
            Asura_GUIMenu_MessagePump::PostMessage(0xc60d2fd1, 0xffffffff, 0x10001,
                                                   Asura_GUIMenu_Root::ASURA_GUIMENU_TYPEID_WIDGET_NUMERIC,
                                                   s_uTotalCollectibles);
        } else {
            s_fCollectibleTimeout = 0.0f;
            s_bShowPlayerCollectible = false;
        }
    }
}

// Lisa is dazed while no Hand of Buddha is active.
static inline bool IsDazedWithoutHandOfBuddha(const Simp_ClientEntity_Lisa *pxLisa)
{
    return pxLisa->m_bIsDazed && !Simp_ServerEntity_HandOfBuddha::s_bAnyHoBActive;
}

// Health bar shows zero while Lisa is dead, or dazed with no Hand of Buddha active.
bool Simp_Lisa_HUD::ShouldShowZeroHealth()
{
    Simp_ClientEntity_Lisa *pxLisa = (Simp_ClientEntity_Lisa *)m_pxActor;
    return pxLisa->IsDead() || IsDazedWithoutHandOfBuddha(pxLisa);
}

// True if the collectible is placed in any level.
bool Simp_Lisa_HUD::DoesCollectibleExistInGame(int iCollectible)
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
int Simp_Lisa_HUD::GetNumberOfValidCollectiblesInGame()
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
