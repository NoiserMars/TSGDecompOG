// Options menus. Brightness, audio volume, camera sensitivity and invert vars; Init / DeInit / Accept / Cancel
// commands for the audio, video and controls pages. DeInit cancels any unaccepted changes. All statics belong to
// Simp_Menus.cpp.
// NOTE: some help texts are copy-pasted (InitControls prints the video text, the three DeInits print the audio
// shutdown text). That's what the game prints.
#include "Asura_MemoryManagement_System.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Simp_Menus.h"
#include "Asura_CommandConsole.h"
#include "Asura_StringUtil.h"
#include "Asura_GUIMenu_System.h"

// Registers the options console variables.
void Simp_Menus::Options_RegisterConsoleVars()
{
    Asura_CommandConsole::AddVar(L"Menu.Options.AutoSave", &s_bAutosaveOn, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.Video.OffX", &s_fVideoOffsetX, 0.0f, 1.0f, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.Video.OffY", &s_fVideoOffsetY, 0.0f, 1.0f, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.Audio.SfxVolume", &s_fAudioSfxVolume, 0.0f, 1.0f, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.Audio.MusicVolume", &s_fAudioMusicVolume, 0.0f, 1.0f, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    // The voice volume's minimum, parsed from text.
    float fMinVoiceVolume;
    Asura_StringUtil::GetFloatValue(L"0.000500", &fMinVoiceVolume);
    Asura_CommandConsole::AddVar(L"Menu.Audio.VoiceVolume", &s_fAudioVoiceVolume, fMinVoiceVolume, 1.0f, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.Audio.SubsOn", &s_bSubtitlesOn, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.Control.VibrateOn", &s_bControlsCurrentControllerVibrateOn, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.Control.InvertX", &s_bControlsCurrentControllerInvertX, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.Control.InvertY", &s_bControlsCurrentControllerInvertY, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.Control.SensiX", &s_fControlsCurrentControllerSensiX, 0.0f, 1.0f, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.Control.SensiY", &s_fControlsCurrentControllerSensiY, 0.0f, 1.0f, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.OpenOptionsMenu", ConsoleCmd_OpenOptionsMenu, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.Audio.Init", ConsoleCmd_InitAudioOptions, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.Audio.DeInit", ConsoleCmd_DeInitAudioOptions, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.Video.Init", ConsoleCmd_InitVideoOptions, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.Video.DeInit", ConsoleCmd_DeInitVideoOptions, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.Controls.Init", ConsoleCmd_InitControlsOptions, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.Controls.DeInit", ConsoleCmd_DeInitControlsOptions, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.Audio.Accept", ConsoleCmd_AcceptAudioOptions, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.Audio.Cancel", ConsoleCmd_CancelAudioOptions, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.Video.Accept", ConsoleCmd_AcceptVideoOptions, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.Video.Cancel", ConsoleCmd_CancelVideoOptions, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.Controls.Accept", ConsoleCmd_AcceptControlsOptions, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.Controls.Cancel", ConsoleCmd_CancelControlsOptions, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
}

// Clamps a player's two camera sensitivities to 0.05 .. 1.0 and scales them by the invert sign and 2.
void Simp_Menus::Options_UpdateCameraMultipliers(unsigned int player)
{
    float fSensiX;
    float fSensiY;
    switch (player) {
    case 1: {
        fSensiX = GetControlSensiX(player);
        fSensiY = GetControlSensiY(player);
        if (fSensiX < 0.05f) fSensiX = 0.05f;
        if (fSensiX > 1.0f) fSensiX = 1.0f;
        if (fSensiY < 0.05f) fSensiY = 0.05f;
        if (fSensiY > 1.0f) fSensiY = 1.0f;
        s_fCameraP1HorzMultiplier = fSensiX * (IsInvertXOn(player) ? -1.0f : 1.0f) * 2.0f;
        s_fCameraP1VertMultiplier = fSensiY * (IsInvertYOn(player) ? -1.0f : 1.0f) * 2.0f;
        break;
    }
    case 2: {
        fSensiX = GetControlSensiX(player);
        fSensiY = GetControlSensiY(player);
        if (fSensiX < 0.05f) fSensiX = 0.05f;
        if (fSensiX > 1.0f) fSensiX = 1.0f;
        if (fSensiY < 0.05f) fSensiY = 0.05f;
        if (fSensiY > 1.0f) fSensiY = 1.0f;
        s_fCameraP2HorzMultiplier = fSensiX * (IsInvertXOn(player) ? -1.0f : 1.0f) * 2.0f;
        s_fCameraP2VertMultiplier = fSensiY * (IsInvertYOn(player) ? -1.0f : 1.0f) * 2.0f;
        break;
    }
    }
}

// Opens the options menu.
bool Simp_Menus::ConsoleCmd_OpenOptionsMenu(bool help)
{
    if (help) {
        Asura_CommandConsole::Printf(L"Menu.OpenOptionsMenu");
        Asura_CommandConsole::Printf(L"    used to specifically open the platform specific options menu");
    } else {
        Asura_GUIMenu_System::OpenMenuPage(2056663606u, true, true);   // 0x7a963236
    }
    return true;
}

// Backs up the audio settings when the audio options open.
bool Simp_Menus::ConsoleCmd_InitAudioOptions(bool help)
{
    if (help) Asura_CommandConsole::Printf("Setups up various audio data when opening the audio options menu.");
    else {
        ConsoleCmd_SetMenuTitle(SIMP_MENU_TITLE_AUDIO, false, false);
        s_fAudioSfxVolumeBackup = s_fAudioSfxVolume;
        s_fAudioMusicVolumeBackup = s_fAudioMusicVolume;
        s_fAudioVoiceVolumeBackup = s_fAudioVoiceVolume;
        s_bSubtitlesOnBackup = s_bSubtitlesOn;
        m_bOptionMenuCancelled = true;
    }
    return true;
}

// Closes the audio options, cancelling unaccepted changes.
bool Simp_Menus::ConsoleCmd_DeInitAudioOptions(bool help)
{
    if (help) Asura_CommandConsole::Printf("shutdown for audio options.");
    else if (m_bOptionMenuCancelled) ConsoleCmd_CancelAudioOptions(help);
    return true;
}

// Keeps the audio settings and applies the volumes.
bool Simp_Menus::ConsoleCmd_AcceptAudioOptions(bool help)
{
    if (help) Asura_CommandConsole::Printf("Accept and set the audio options.");
    else {
        m_bOptionMenuCancelled = false;
        ApplyAudioVolumes();
    }
    return true;
}

// Restores the backed-up audio settings.
bool Simp_Menus::ConsoleCmd_CancelAudioOptions(bool help)
{
    if (help) Asura_CommandConsole::Printf("Cancels the audio settings.");
    else {
        s_fAudioSfxVolume = s_fAudioSfxVolumeBackup;
        s_fAudioMusicVolume = s_fAudioMusicVolumeBackup;
        s_fAudioVoiceVolume = s_fAudioVoiceVolumeBackup;
        s_bSubtitlesOn = s_bSubtitlesOnBackup;
    }
    return true;
}

// Backs up the screen offsets when the video options open. They're applied live while the page is open.
bool Simp_Menus::ConsoleCmd_InitVideoOptions(bool help)
{
    if (help) Asura_CommandConsole::Printf("Setups up various video data when opening the video options menu.");
    else {
        ConsoleCmd_SetMenuTitle(SIMP_MENU_TITLE_DISPLAY, false, false);
        s_fVideoOffsetXBackup = s_fVideoOffsetX;
        s_fVideoOffsetYBackup = s_fVideoOffsetY;
        m_bOptionMenuCancelled = true;
        s_bUpdateVideoOptions = true;
    }
    return true;
}

// Closes the video options, cancelling unaccepted changes.
bool Simp_Menus::ConsoleCmd_DeInitVideoOptions(bool help)
{
    if (help) Asura_CommandConsole::Printf("shutdown for audio options.");
    else {
        s_bUpdateVideoOptions = false;
        if (m_bOptionMenuCancelled) ConsoleCmd_CancelVideoOptions(help);
    }
    return true;
}

bool Simp_Menus::ConsoleCmd_AcceptVideoOptions(bool help)
{
    if (help) Asura_CommandConsole::Printf("Accepts the Video settings.");
    else m_bOptionMenuCancelled = false;
    return true;
}

// Restores the backed-up screen offsets.
bool Simp_Menus::ConsoleCmd_CancelVideoOptions(bool help)
{
    if (help) Asura_CommandConsole::Printf("Cancels the Video settings.");
    else {
        s_fVideoOffsetX = s_fVideoOffsetXBackup;
        s_fVideoOffsetY = s_fVideoOffsetYBackup;
        Platform_Options_SetScreenOffsets(s_fVideoOffsetX, s_fVideoOffsetY);
    }
    return true;
}

// Applies the screen offsets while the video options are open.
void Simp_Menus::Options_UpdateVideo()
{
    if (s_bUpdateVideoOptions) Platform_Options_SetScreenOffsets(s_fVideoOffsetX, s_fVideoOffsetY);
}

// Reads the controls settings for whichever controller is using the menu (2 if player 2 paused the game, else 1).
bool Simp_Menus::ConsoleCmd_InitControlsOptions(bool help)
{
    if (help) Asura_CommandConsole::Printf("Setups up various video data when opening the video options menu.");
    else {
        ConsoleCmd_SetMenuTitle(SIMP_MENU_TITLE_CONTROLS, false, false);
        unsigned int uController = s_bIsPlayer2Pause ? 2 : 1;
        s_bControlsCurrentControllerVibrateOn = IsVibrateOn(uController);
        s_bControlsCurrentControllerInvertX = IsInvertXOn(uController);
        s_bControlsCurrentControllerInvertY = IsInvertYOn(uController);
        s_fControlsCurrentControllerSensiX = GetControlSensiX(uController);
        s_fControlsCurrentControllerSensiY = GetControlSensiY(uController);
        m_bOptionMenuCancelled = true;
    }
    return true;
}

// Closes the controls options. The cancel only prints.
bool Simp_Menus::ConsoleCmd_DeInitControlsOptions(bool help)
{
    if (help) Asura_CommandConsole::Printf("shutdown for audio options.");
    else if (m_bOptionMenuCancelled) ConsoleCmd_CancelControlsOptions(help);
    return true;
}

// Stores the controls settings for that controller, asks for an options autosave and updates the camera multipliers.
bool Simp_Menus::ConsoleCmd_AcceptControlsOptions(bool help)
{
    if (help) Asura_CommandConsole::Printf("Accept the controls settings.");
    else {
        m_bOptionMenuCancelled = false;
        unsigned int uController = s_bIsPlayer2Pause ? 2 : 1;
        if (uController >= 1 && uController <= 2) {
            SetVibrateOn(uController, s_bControlsCurrentControllerVibrateOn);
            SetInvertXOn(uController, s_bControlsCurrentControllerInvertX);
            SetInvertYOn(uController, s_bControlsCurrentControllerInvertY);
            SetControlSensiX(uController, s_fControlsCurrentControllerSensiX);
            SetControlSensiY(uController, s_fControlsCurrentControllerSensiY);
            s_bForceOptionsAutosave = true;
        }
        Options_UpdateCameraMultipliers(uController);
    }
    return true;
}

bool Simp_Menus::ConsoleCmd_CancelControlsOptions(bool help)
{
    if (help) Asura_CommandConsole::Printf("Cancels the controls settings.");
    return true;
}
