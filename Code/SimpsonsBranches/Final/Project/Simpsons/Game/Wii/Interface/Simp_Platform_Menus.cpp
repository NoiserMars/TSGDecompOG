// Wii half of the TSG menus: level file list, startup profile check (early and late halves), Wii error screens
// (controller/nunchuk disconnect, NAND corruption), the menus' Wii console commands, screen offsets, cheat key
// sequences.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"   // the inline operator new / delete (malloc / free)
#include "Simp_Menus.h"
#include "Asura_String.h"
#include "Asura_StringUtil.h"
#include "Asura_CommandConsole.h"
#include "Asura_HashedLocalisedText.h"
#include "Asura_GUIMenu_System.h"
#include "Asura_Input.h"
#include "Asura_Wii_Input.h"   // Asura_Wii_Controller, Asura_Wii_Input, Asura_Wii_HomeButtonMenu, Asura_Timers
#include "Asura_Wii_NAND.h"
#include "Simp_Settings.h"
#include "Simp_Credits_System.h"
#include "Simp_FMV.h"
#include "Simp_LoadAndSave.h"
#include "Simp_PlayerProfileLoadAndSave.h"
#include "MSL_wstring.h"
#include "RVL_DVD.h"
#include "RVL_GX.h"   // _GXColor
#include "RVL_OS.h"   // OSFatal

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Name format for the scan-line elements the menu background prints.
char *g_pcScanLineID = "WII_MenuBackground/ScanLine_Group/scanline_%d";

// Error-screen switches and state.
static bool g_bErrorScreensEnabled = true;
static bool g_bConnectNunchuk1;
static bool g_bConnectNunchuk2;
static float g_fReconnectTimer;
static float g_fDisconnectTimer;
static unsigned int g_uLastFocusedMenuHash;
static unsigned int g_uCurrentErrorMenuHash;

// NAND corruption screen. Localised message (page 0x1cbd7, the "system/sys" text page) converted to a narrow
// string and shown by OSFatal, white on black. Buffer never freed since OSFatal doesn't return.
static void OpenCorruptScreen()
{
    wchar_t *pwszMessage = Asura_HashedLocalisedText::GetString(0x0001cbd7, 0x800cecbd);    // "wii_nand_memory_corrupt"; "WII"
    unsigned int uLength = wcslen(pwszMessage) + 1;
    char *pcMessage = new char[uLength];
    Asura_PrintfToBfr(pcMessage, "%S", uLength, true, pwszMessage);
    GXColor xForeground = {255, 255, 255, 0};
    GXColor xBackground = {0, 0, 0, 0};
    OSFatal(xForeground, xBackground, pcMessage);
}

// The menus' Wii console commands, registered by Platform_Initialise.
static bool ConsoleCmd_EnableErrorScreen(bool bEnable, bool bQuery, bool bHelp)
{
    if (bQuery || bHelp)
    {
        Asura_CommandConsole::Printf("Enables the remote and nunchuk disconnected error messages");
    }
    else
    {
        g_bErrorScreensEnabled = bEnable;
    }
    return true;
}

static bool ConsoleCmd_StrapReminderInit(bool bHelp)
{
    if (bHelp)
    {
        Asura_CommandConsole::Printf("Performs initialisation for Wii Strap Reminder screen");
    }
    else
    {
        g_bErrorScreensEnabled = false;
        Asura_Wii_HomeButtonMenu::SetEnabled(false);
    }
    return true;
}

// Sets up the platform, the NAND corruption callback and the console commands.
void Simp_Menus::Platform_Initialise()
{
    s_ePlatform = SIMP_MENU_PLATFORM_WII;
    Asura_Wii_NAND::s_pfnNANDCorruptCallback = OpenCorruptScreen;
    Asura_CommandConsole::AddVar(L"Menu.Wii.ConnectNunchuk1", &g_bConnectNunchuk1,
                                 Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.Wii.ConnectNunchuk2", &g_bConnectNunchuk2,
                                 Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.Wii.EnableErrorScreen", ConsoleCmd_EnableErrorScreen,
                                 Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.Wii.StrapReminderInit", ConsoleCmd_StrapReminderInit,
                                 Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
}

// Wii error page pick. Controller page if fewer controllers than local players (after 0.1 s, and for 0.5 s after
// reconnect). Else nunchuk page while a player's nunchuk is missing (only player 1's if both). Suppressed while
// error screens are disabled or the HOME button menu is up. Open saves the focused page, close restores it.
// Credits system disabled while open.
void Simp_Menus::Platform_Update()
{
    unsigned int uNumPlayers = Simp_Settings::s_uNumberOfLocalPlayers;
    unsigned int uErrorMenuHash = 0;

    if (uNumPlayers > Asura_Wii_Input::GetNumConnectedControllers())
    {
        g_fDisconnectTimer += Asura_Timers::GetActualFrameTime();
        if (g_fDisconnectTimer > 0.1f)
        {
            uErrorMenuHash = 0x8a0d81a3;    // "wii_disconnected"
        }
        g_fReconnectTimer = 0.5f;
    }
    else if (g_fReconnectTimer > 0.0f)
    {
        uErrorMenuHash = 0x8a0d81a3;    // "wii_disconnected"
        g_fReconnectTimer -= Asura_Timers::GetActualFrameTime();
    }
    else
    {
        g_fDisconnectTimer = 0.0f;
        for (unsigned int uController = 0; uController < uNumPlayers; uController++)
        {
            Asura_Wii_Controller *pxController =
                static_cast<Asura_Wii_Controller *>(Asura_Input::GetController(uController));
            (uController != 0 ? g_bConnectNunchuk2 : g_bConnectNunchuk1) =
                !pxController->m_bNunchuckAttached;
        }
        if (g_bConnectNunchuk1 || g_bConnectNunchuk2)
        {
            if (g_bConnectNunchuk1 && g_bConnectNunchuk2)
            {
                g_bConnectNunchuk2 = false;
            }
            uErrorMenuHash = 0xf9814f05;    // "wii_connect_nunchuk"
        }
    }

    if (!g_bErrorScreensEnabled || Asura_Wii_HomeButtonMenu::IsActive())
    {
        uErrorMenuHash = 0;
    }

    if (uErrorMenuHash == 0)
    {
        Asura_GUIMenu_System::CloseMenuPage(g_uCurrentErrorMenuHash);
        g_uCurrentErrorMenuHash = 0;
        if (g_uLastFocusedMenuHash)
        {
            Asura_GUIMenu_System::SetFocusedMenuByID(g_uLastFocusedMenuHash);
            g_uLastFocusedMenuHash = 0;
        }
        Simp_Credits_System::s_bSystemDisabled = false;
    }
    else
    {
        if (uErrorMenuHash != g_uCurrentErrorMenuHash)
        {
            if (g_uCurrentErrorMenuHash == 0)
            {
                g_uLastFocusedMenuHash = Asura_GUIMenu_System::GetFocusedMenuByID();
            }
            Asura_GUIMenu_System::CloseMenuPage(g_uCurrentErrorMenuHash);
            Asura_GUIMenu_System::OpenMenuPage(uErrorMenuHash, true, false);
            g_uCurrentErrorMenuHash = uErrorMenuHash;
        }
        else
        {
            unsigned int uFocusedMenuHash = Asura_GUIMenu_System::GetFocusedMenuByID();
            if (uFocusedMenuHash != g_uCurrentErrorMenuHash)
            {
                g_uLastFocusedMenuHash = uFocusedMenuHash;
                Asura_GUIMenu_System::SetFocusedMenuByID(g_uCurrentErrorMenuHash);
            }
        }
        Simp_Credits_System::s_bSystemDisabled = true;
    }
}

// DOES_NOTHING: the Wii loads no extra menus with a level.
void Simp_Menus::Platform_LoadMenusOnLevelLoad()
{
}

const char *Simp_Menus::Platform_GetLevelExtension()
{
    return "wii";
}

// The level files are the .wii files under Envs.
void Simp_Menus::Platform_GetLevelFiles()
{
    FindFiles("Envs", ".wii", AddLevelFile);
}

// Finds the files matching a wildcard in a folder and its subfolders.
// NOTE: the recursive call passes szDir where szFileWildcard belongs, so files in subfolders get matched against
// the parent folder's name. Kept as the game has it.
void Simp_Menus::FindFiles(const char *szDir, const char *szFileWildcard, void (*pfnAddFileCallback)(Asura_String *))
{
    char szCurrentPath[256];
    bool bWhileOk = true;
    DVDDir xDirectory;

    if (!DVDOpenDir(szDir, &xDirectory))
    {
        return;
    }

    while (bWhileOk)
    {
        DVDDirEntry xDirectoryEntry;

        bWhileOk = DVDReadDir(&xDirectory, &xDirectoryEntry);
        if (bWhileOk)
        {
            Asura_PrintfToBfr(szCurrentPath, "%s\\%s", 256, true, szDir, xDirectoryEntry.name);
            if (xDirectoryEntry.isDir)
            {
                FindFiles(szCurrentPath, szDir, pfnAddFileCallback);
            }
            else if (xDirectoryEntry.name)
            {
                Asura_String *pxFile = new Asura_String(szCurrentPath);
                if (Asura_StringUtil::EndsWith(pxFile->Buffer, szFileWildcard, true))
                {
                    pfnAddFileCallback(pxFile);
                }
                else
                {
                    delete pxFile;
                }
            }
        }
    }
    DVDCloseDir(&xDirectory);
}

// Big-endian UTF-16 character from a narrow one.
void Simp_Menus::Platform_ConvertCharToUnicode(unsigned short *puOut, char cIn)
{
    char *pcOut = reinterpret_cast<char *>(puOut);

    pcOut[0] = 0;
    pcOut[1] = cIn;
}

// Early half of the startup profile check command.
bool Simp_Menus::Platform_ConsoleCmd_ProfileStartupCheck_Early(bool bHelp)
{
    if (bHelp)
    {
        Asura_CommandConsole::Printf("This triggers the memcard read at game startup.");
    }
    else
    {
        s_bMemCardStartup_Early = true;
    }
    return true;
}

// Plays the three logo movies and opens the start page, backing up the seven option settings first.
void Simp_Menus::Platform_Profile_ProcessStartupCheck_Early()
{
    if (s_bMemCardStartup_Early)
    {
        s_bMemCardStartup_Early = false;
        g_bErrorScreensEnabled = false;
        Asura_GUIMenu_System::CloseMenuPage(0x03805925);    // "Profile_StartupCheck_Early"
        Simp_FMV::PlayFMV("EA", 0, false, false);
        Simp_FMV::PlayFMV("FOX", 0, false, false);
        Simp_FMV::PlayFMV("Gracie", 0, false, false);
        Asura_GUIMenu_System::OpenMenuPage(0xb2fb88b2, true, true);    // "Legal_Screen"
        s_bAutosaveOnBackup = s_bAutosaveOn;
        s_bSubtitlesOnBackup = s_bSubtitlesOn;
        s_fVideoOffsetXBackup = s_fVideoOffsetX;
        s_fVideoOffsetYBackup = s_fVideoOffsetY;
        s_fAudioSfxVolumeBackup = s_fAudioSfxVolume;
        s_fAudioMusicVolumeBackup = s_fAudioMusicVolume;
        s_fAudioVoiceVolumeBackup = s_fAudioVoiceVolume;
    }
}

// Late half of the startup profile check command. Shares the early half's help text.
bool Simp_Menus::Platform_ConsoleCmd_ProfileStartupCheck_Late(bool bHelp)
{
    if (bHelp)
    {
        Asura_CommandConsole::Printf("This triggers the memcard read at game startup.");
    }
    else
    {
        Simp_LoadAndSave::DoMemCardStartup();
        s_bMemCardStartup_Late = true;
    }
    return true;
}

// Waits for the memory card to go idle. Loaded profile -> sets the start level (its checkpoint level, or the hub
// to return to) and opens the main menu. None -> profile page, starts editing a new profile.
void Simp_Menus::Platform_Profile_ProcessStartupCheck_Late()
{
    if (s_bMemCardStartup_Late)
    {
        if (!Simp_LoadAndSave::IsBusy())
        {
            s_bMemCardStartup_Late = false;
            if (Simp_PlayerProfileLoadAndSave::s_iProfileSlotIndex != -1)
            {
                char acBuffer[128];

                s_iActiveProfileIndex = Simp_PlayerProfileLoadAndSave::s_iProfileSlotIndex;
                strcpy(acBuffer, Simp_LoadAndSave::s_szLevelFileName);
                if (!Simp_LoadAndSave::s_bSaveReturnsToCheckpoint)
                {
                    Asura_PrintfToBfr(acBuffer, "%s.%s", 128, true, GetHubToReturnTo(acBuffer),
                                      Platform_GetLevelExtension());
                }
                SetStartLevelName(acBuffer);
                OpenMainMenu();
            }
            else
            {
                Asura_GUIMenu_System::OpenMenuPage(0xa3501935, false, false);    // "Wii_MenuBackground"
                s_iActiveProfileIndex = 0;
                s_iActiveProfileIndexBackup = 0;
                StartProfileEditing(true);
            }
        }
    }
}

// DOES_NOTHING: the Wii doesn't move the screen.
void Simp_Menus::Platform_Options_SetScreenOffsets(float fOffsetX, float fOffsetY)
{
}

// The four cheat key sequences, six keys each, read by Simp_Menus::UpdateCheatSequences.
static const Simp_CheatKeySequence axSEQUENCES[4] = {
    {{9, 6, 9, 7, 8, 2}, 6},
    {{6, 9, 7, 8, 7, 3}, 6},
    {{7, 6, 9, 9, 8, 2}, 6},
    {{8, 6, 7, 8, 9, 3}, 6},
};

const Simp_CheatKeySequence *Simp_Menus::Platform_GetCheatKeySequenceInfo()
{
    return axSEQUENCES;
}
