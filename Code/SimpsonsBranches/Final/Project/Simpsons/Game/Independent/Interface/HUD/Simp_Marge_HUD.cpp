// Marge's HUD. Health/power from the player HUD (power bar hidden while Maggie is out). Adds bullhorn, target and
// orders prompts; icon for what the mob would do to the locked target (destroy, build, wait), or an NPC icon for a
// locked NPC, plus mob counts; interrupt when mob level 2 becomes available. Console vars registered at reset; HUD
// file loaded on request. Tracks Marge's collectibles (Try-N-Save coupons) per level, shows the count for a
// while.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
// NOTE: defined before the HUD tables of Simp_Platform_HUD_IDs.h are included, so it gets constructed first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Simp_Platform_HUD_IDs.h"
#include "Simp_Marge_HUD.h"
#include "Simp_PlayerUpgrades.h"
#include "Simp_PlayerProfile.h"
#include "Simp_Settings.h"
#include "Simp_ClientEntity_Marge.h"
#include "Simp_ServerEntity_Marge.h"
#include "Simp_ServerActor_NPC.h"
#include "Simp_ClientEntity_DestructibleObject.h"
#include "Simp_ServerEntity_DestructibleObject.h"
#include "Asura_Attractor_EntityViews.h"
#include "Asura_String.h"
#include "Asura_StringUtil.h"
#include "Asura_Timers.h"
#include "Asura_CommandConsole.h"
#include "Asura_GUIMenu_Root.h"
#include "Asura_GUIMenu_System.h"
#include "Asura_GUIMenu_MessagePump.h"
#include "Asura_ChunkLoading_System.h"

// Marge's collectibles per level: level name and collectible IDs (-1 = none). The last thirteen records are unused.
Simp_CollectibleTracking Simp_Marge_HUD::s_axCollectibles[16] =
{
    { "05_MOB",  {  1,  2,  3,  4,  5, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "11_NEVQ", {  7,  8,  9, 10, 11, 12, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "12_GTS",  { 14, 15, 16, 17, 18, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "",        { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "",        { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "",        { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "",        { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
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
bool Simp_Marge_HUD::s_bHUDVisible;
bool Simp_Marge_HUD::s_bHealthActive;
bool Simp_Marge_HUD::s_bMaggieActive;
bool Simp_Marge_HUD::s_bBullhornOn = true;
bool Simp_Marge_HUD::s_bOrdersOn = true;
bool Simp_Marge_HUD::s_bTargetOn;
bool Simp_Marge_HUD::s_bShowBuildIcon;
bool Simp_Marge_HUD::s_bShowDestroyIcon;
bool Simp_Marge_HUD::s_bShowWaitIcon;
bool Simp_Marge_HUD::s_bShowNPCIcon;
bool Simp_Marge_HUD::s_bShowItemCounter;
bool Simp_Marge_HUD::s_bShowGlobalCounter;
bool Simp_Marge_HUD::s_bMargeMob2WasAvailable;
bool Simp_Marge_HUD::s_bCameraActive;
bool Simp_Marge_HUD::s_bInvincible;
bool Simp_Marge_HUD::s_bInvincibleFlash;
bool Simp_Marge_HUD::s_bPowerBarVisible;
bool Simp_Marge_HUD::s_bShowPlayerCollectible;
unsigned int Simp_Marge_HUD::s_uNumCollectibles;
unsigned int Simp_Marge_HUD::s_uTotalCollectibles;
float Simp_Marge_HUD::s_fCollectibleTimeout;

// Registers the console variables and, if asked, loads Marge's HUD file.
void Simp_Marge_HUD::Initialise(bool bFlag)
{
    SetupStatics();

    if (bFlag) {
        char szFilename[256];
        Asura_PrintfToBfr(szFilename, "GUIMenu\\MargeHUD.guiBE", 0xffffffff, true);
        Asura_ChunkLoading_System::LoadAsuraFile(szFilename);
    }
}

// Destroys Marge's HUD menu page.
void Simp_Marge_HUD::Shutdown()
{
    Asura_GUIMenu_System::DestroyMenuPage(0x683c1e53, false);    // "MargeHUD_Wii"
}

// Registers the HUD's console variables (removed at reset).
void Simp_Marge_HUD::SetupStatics()
{
    Asura_CommandConsole::AddVar(L"HUD.Marge.Visible", &s_bHUDVisible, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Marge.HealthActive", &s_bHealthActive, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Marge.MaggieActive", &s_bMaggieActive, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Marge.BullhornOn", &s_bBullhornOn, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Marge.OrdersOn", &s_bOrdersOn, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Marge.TargetOn", &s_bTargetOn, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Marge.BuildIconOn", &s_bShowBuildIcon, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Marge.DestroyIconOn", &s_bShowDestroyIcon, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Marge.WaitIconOn", &s_bShowWaitIcon, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Marge.NPCIconOn", &s_bShowNPCIcon, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Marge.ItemCounterOn", &s_bShowItemCounter, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Marge.GlobalCounterOn", &s_bShowGlobalCounter, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Marge.CameraIconActive", &s_bCameraActive, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Marge.IsInvincible", &s_bInvincible, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Marge.IsInvincibilityBlinking", &s_bInvincibleFlash,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Marge.ShowCollectibleCount", &s_bShowPlayerCollectible,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Marge.PowerBarVisible", &s_bPowerBarVisible, Asura_CommandConsole::REMOVE_AT_RESET, 0);
}

Simp_Marge_HUD::Simp_Marge_HUD(Simp_ClientEntity_PhysicalObject *pxActor)
    : Simp_Player_HUD(pxActor)
{
    Asura_GUIMenu_System::InitMenuPageData(0x683c1e53, false);    // "MargeHUD_Wii"
    s_bHUDVisible = false;

    m_ePlayerCollectibleType = SIMP_PU_MARGEHAIR;

    s_bMargeMob2WasAvailable = Simp_PlayerUpgrades::m_uMargeMobLevel == 2;
}

Simp_Marge_HUD::~Simp_Marge_HUD()
{
    Asura_GUIMenu_System::DeInitMenuPageData(0x683c1e53);    // "MargeHUD_Wii"
}

// Prompts, target icon and mob counts from Marge's state. Target object: members needed / attracted. Locked NPC:
// targeters. Then mob size and free members (not on an order, not dazed).
void Simp_Marge_HUD::Update()
{
    Simp_Player_HUD::Update();

    Simp_ClientEntity_Marge *pxMarge = (Simp_ClientEntity_Marge *)m_pxActor;
    Simp_ServerEntity_Marge *pxServerMarge = FindAttractorParent(Simp_ServerEntity_Marge::s_xList, pxMarge->Guid);
    Asura_List<Simp_ServerActor_NPC> *pxMobMembers = &pxServerMarge->m_xMobList;
    unsigned int uMembers = pxMobMembers->m_iNumEntries;

    s_bHUDVisible = pxMarge->IsActive();
    s_bBullhornOn = Simp_PlayerUpgrades::m_xFlags.m_bMargMobPermitted;
    s_bTargetOn = pxMarge->m_uTargetGuid != pxMarge->m_uLockedGuid;
    s_bOrdersOn = s_bTargetOn ? false : uMembers != 0;

    if (pxMarge->m_eMaggieState == SIMP_MARGE_MAGGIE_DEPLOYED) {
        s_bMaggieActive = true;
        SetPowerBarVisible(false);
    } else {
        s_bMaggieActive = false;
    }

    s_bShowBuildIcon = false;
    s_bShowDestroyIcon = false;
    s_bShowWaitIcon = false;
    s_bShowNPCIcon = false;

    Simp_ClientEntity_DestructibleObject *pxTarget =
        FindAttractorParent(Simp_ClientEntity_DestructibleObject::s_xList, pxMarge->m_uTargetGuid);
    if (pxTarget && pxMarge->m_uLockedGuid == pxMarge->m_uTargetGuid) {
        switch (pxTarget->m_uMobTargetType) {
        case 0:
            s_bShowDestroyIcon = true;
            break;
        case 1:
            s_bShowBuildIcon = true;
            break;
        case 3:
            s_bShowBuildIcon = true;
            break;
        case 2:
            s_bShowWaitIcon = true;
            break;
        }

        Simp_ServerEntity_DestructibleObject *pxServerTarget =
            Simp_ServerEntity_DestructibleObject::FindEntity(pxMarge->m_uTargetGuid);
        // NOTE: the attractor count is read before the first message is posted, as in the original.
        unsigned int uNumberOfMobAttractors = pxServerTarget->m_uNumberOfMobAttractors;
        Asura_GUIMenu_MessagePump::PostMessage(0x7c6f0bfe, 0xffffffff, 0x10001,
                                               Asura_GUIMenu_Root::ASURA_GUIMENU_TYPEID_WIDGET_NUMERIC,
                                               pxServerTarget->m_uNumberOfAssignedMobAttractors);
        Asura_GUIMenu_MessagePump::PostMessage(0xaf32ee9b, 0xffffffff, 0x10001,
                                               Asura_GUIMenu_Root::ASURA_GUIMENU_TYPEID_WIDGET_NUMERIC,
                                               uNumberOfMobAttractors);
    } else {
        Simp_ServerActor_NPC *pxNPC = Simp_ServerActor_NPC::FindEntity(pxMarge->m_uTargetGuid);
        if (pxNPC && pxMarge->m_uLockedGuid == pxMarge->m_uTargetGuid && !pxNPC->m_bIsMobable) {
            unsigned int uTargeters = pxNPC->m_uMobTargeterCount;
            s_bShowNPCIcon = true;
            Asura_GUIMenu_MessagePump::PostMessage(0x7c6f0bfe, 0xffffffff, 0x10001,
                                                   Asura_GUIMenu_Root::ASURA_GUIMENU_TYPEID_WIDGET_NUMERIC,
                                                   uTargeters);
            Asura_GUIMenu_MessagePump::PostMessage(0xaf32ee9b, 0xffffffff, 0x10001,
                                                   Asura_GUIMenu_Root::ASURA_GUIMENU_TYPEID_WIDGET_NUMERIC, 4);
        }
    }

    unsigned int uAvailableMembers = uMembers;
    Asura_GUIMenu_MessagePump::PostMessage(0xc527ad62, 0xffffffff, 0x10001,
                                           Asura_GUIMenu_Root::ASURA_GUIMENU_TYPEID_WIDGET_NUMERIC, uMembers);

    for (int i = 0; i < uMembers; i++) {
        Simp_ServerActor_NPC *pxMember = pxMobMembers->GetEntryByIndex(i);
        if (pxMember->IsCarringOutMobOrder() || pxMember->m_bIsDazed) {
            uAvailableMembers--;
        }
    }

    Asura_GUIMenu_MessagePump::PostMessage(0x3842d085, 0xffffffff, 0x10001,
                                           Asura_GUIMenu_Root::ASURA_GUIMENU_TYPEID_WIDGET_NUMERIC, uAvailableMembers);
}

unsigned int Simp_Marge_HUD::GetPlayerHudMenuID() const
{
    return 0x683c1e53;    // "MargeHUD_Wii"
}

unsigned int Simp_Marge_HUD::GetPlayerHealthBarID() const
{
    return 0x9d7c21b3;
}

unsigned int Simp_Marge_HUD::GetPlayerPowerBarID() const
{
    return 0x40c5dde5;
}

// Puts the target indicator at the centre of the target's screen rectangle, relative to the switch widget. With
// bShow set, the four icons get cleared first.
void Simp_Marge_HUD::RenderPlayerSpecificTarget(float fLeft, float fRight, float fTop, float fBottom, bool bShow)
{
    Asura_GUIMenu_Root *pxIndicator = Asura_GUIMenu_System::FindRootObjectByID(0x1b79c1c9);
    Asura_GUIMenu_Root *pxSwitch = Asura_GUIMenu_System::FindRootObjectByID(0x286c551b);

    if (bShow) {
        s_bShowBuildIcon = false;
        s_bShowDestroyIcon = false;
        s_bShowNPCIcon = false;
        s_bShowWaitIcon = false;
    }

    if (pxIndicator && pxSwitch) {
        float fX, fY, fZ;
        pxSwitch->GetWorldPos(fX, fY, fZ);
        fX = (fRight + fLeft) / 2.0f - fX - 50.0f;
        fY = (fBottom + fTop) / 2.0f - fY - 30.0f;
        pxIndicator->SetLocalPos(fX, fY, fZ);
        pxIndicator->m_uFlags = pxIndicator->GetFlags() | 0x4000;
    }
}

bool Simp_Marge_HUD::PlayerHasCollectible(unsigned int uIndex)
{
    return Simp_PlayerProfile::IsBitSet(Simp_Settings::GetPlayerProfile(0)->m_aucMarge, uIndex, 32);
}

// Shows a powerup interrupt when the second mob level became available (not right after a checkpoint load).
void Simp_Marge_HUD::CheckForUpgrades()
{
    if (!Simp_Player_HUD::s_bCheckpointLoaded) {
        if (s_bMargeMob2WasAvailable != (Simp_PlayerUpgrades::m_uMargeMobLevel == 2)) {
            DisplayPowerupInterrupt(7);
        }
    }

    s_bMargeMob2WasAvailable = Simp_PlayerUpgrades::m_uMargeMobLevel == 2;

    Simp_Player_HUD::CheckForUpgrades();
}

// Returns a collectible's bit index by level number and slot, or -1.
int Simp_Marge_HUD::GetCollectibleBitIndex(int iLevel, int iCollectible)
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
int Simp_Marge_HUD::GetCollectibleBitIndex(char *pcLevelName, int iCollectible)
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

// Shows the soft lock while the bullhorn is out.
bool Simp_Marge_HUD::ShouldShowSoftLock()
{
    Simp_ClientEntity_Marge *pxMarge = (Simp_ClientEntity_Marge *)m_pxActor;
    if (pxMarge) {
        return pxMarge->m_pxHornAnimation != 0;
    }
    return false;
}

// Shows the collected count with a timeout, or hides it if nothing's been collected.
void Simp_Marge_HUD::ShowPlayerCollectible(unsigned int uNumCollectibles, unsigned int uTotalCollectibles)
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
void Simp_Marge_HUD::UpdatePlayerCollectible()
{
    if (s_bShowPlayerCollectible) {
        if (0.0f != s_fCollectibleTimeout && Asura_Timers::GetLocalScaledTime() < s_fCollectibleTimeout) {
            s_bShowPlayerCollectible = true;
            Asura_GUIMenu_MessagePump::PostMessage(0x6b684a9e, 0xffffffff, 0x10001,
                                                   Asura_GUIMenu_Root::ASURA_GUIMENU_TYPEID_WIDGET_NUMERIC,
                                                   s_uNumCollectibles);
            Asura_GUIMenu_MessagePump::PostMessage(0xc4d7053b, 0xffffffff, 0x10001,
                                                   Asura_GUIMenu_Root::ASURA_GUIMENU_TYPEID_WIDGET_NUMERIC,
                                                   s_uTotalCollectibles);
        } else {
            s_fCollectibleTimeout = 0.0f;
            s_bShowPlayerCollectible = false;
        }
    }
}

// True if the collectible is placed in any level.
bool Simp_Marge_HUD::DoesCollectibleExistInGame(int iCollectible)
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
int Simp_Marge_HUD::GetNumberOfValidCollectiblesInGame()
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
