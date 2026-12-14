// Game-wide HUD. The score and hot-seat console variables the HUD pages read, the menus' set-up and update, and the
// Wii moment HUD pages (Bite Night and Bart Wings, each with a widescreen variant) with their gas bars.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
// NOTE: defined before the HUD tables of Simp_Platform_HUD_IDs.h are included, so it gets constructed first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Simp_Platform_HUD_IDs.h"
#include "Simp_HUD.h"
#include "Simp_Menus.h"
#include "Simp_Settings.h"
#include "Simp_Score_System.h"
#include "Simp_Game_Core.h"
#include "Simp_Bart_Moves.h"
#include "Asura_Maths.h"
#include "Asura_CommandConsole.h"
#include "Asura_GUIMenu_System.h"
#include "Asura_GUIMenu_Menu_Page.h"
#include "Asura_GUIMenu_MessagePump.h"
#include "Asura_GUIMenu_Widget_ProgressBar.h"
#include "Asura_ChunkLoading_System.h"
#include "Asura_Camera.h"
#include "Asura_Render.h"
#include "Asura_Timers.h"

// HUD state the pages read through the console variables.
bool Simp_HUD::m_bHUDOpened;
int Simp_HUD::s_iHotSeatPlayer;
int Simp_HUD::s_iActivePlayerScore;
int Simp_HUD::s_aiScore[2];
int Simp_HUD::s_aiGas[2];
bool Simp_HUD::s_bIsHotSeatGame;
bool Simp_HUD::s_bIsWiiMoment;
bool Simp_HUD::s_bIsQuickDraw;

// The two hot-seat Wii moments: Bart Wings and Heartburn.
static inline bool IsHotSeatGameType()
{
    return Simp_Settings::s_eGameType == SIMP_GAMETYPE_WIIMOMENT_BARTWINGS ||
           Simp_Settings::s_eGameType == SIMP_GAMETYPE_WIIMOMENT_HOMERBOWLING;
}

// Clears the scores and gas, initialises the menus and registers the HUD's console variables.
void Simp_HUD::Initialise()
{
    m_bHUDOpened = false;
    s_iActivePlayerScore = 0;
    for (int i = 0; i < 2; i++) {
        s_aiScore[i] = 0;
        s_aiGas[i] = 0;
    }
    s_bIsHotSeatGame = false;

    Simp_Menus::Initialise();

    // The full int range.
    Asura_CommandConsole::AddVar(L"HUD.Score.Player1", &s_aiScore[0], -2147483647 - 1, 2147483647,
                                 Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"HUD.Score.Player2", &s_aiScore[1], -2147483647 - 1, 2147483647,
                                 Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"HUD.Score.ActivePlayer", &s_iActivePlayerScore, -2147483647 - 1, 2147483647,
                                 Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"HUD.HotSeatPlayer", &s_iHotSeatPlayer, -2147483647 - 1, 2147483647,
                                 Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"HUD.IsHotSeatGame", &s_bIsHotSeatGame, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"HUD.BartWings.Boosting", &Simp_Bart_Move_Wings::s_fStaticSpeedBoost, 0.0f, 1.0e30f,
                                 Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"HUD.IsQuickDraw", &s_bIsQuickDraw, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"HUD.IsWiiMoment", &s_bIsWiiMoment, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
}

// Shuts the menus down.
void Simp_HUD::Shutdown()
{
    Simp_Menus::Shutdown();
}

// Opens the Wii moment HUD once.
void Simp_HUD::StartHUD()
{
    if (!m_bHUDOpened) {
        StartStopWiiMomentHUD(true);
        m_bHUDOpened = true;
    }
}

// Closes the Wii moment HUD if it's open.
void Simp_HUD::StopHUD()
{
    if (m_bHUDOpened == true) {
        StartStopWiiMomentHUD(false);
        m_bHUDOpened = false;
    }
}

// The Wii moment's HUD page for the current screen shape, or 0 outside the Bite Night and Bart Wings moments.
static inline unsigned int GetWiiMomentHUDID()
{
    bool bWidescreen = Asura_Camera::s_bIsWidescreen;
    unsigned int uHudID;
    switch (Simp_Settings::s_eGameType) {
    case SIMP_GAMETYPE_WIIMOMENT_SUPERFOOD:
        uHudID = bWidescreen ? 0x57FD6290u : 0xCA07710Bu;   // "SF_HUD_WS", "SF_HUD"
        break;
    case SIMP_GAMETYPE_WIIMOMENT_BARTWINGS:
        uHudID = bWidescreen ? 0x267AB424u : 0x7241A7F7u;   // "BartWings_HUD_Wii_WS", "BartWings_HUD_Wii"
        break;
    default:
        uHudID = 0;
        break;
    }
    return uHudID;
}

// Loads and opens the Wii moment's HUD page, or closes and destroys it.
// NOTE: the original calls this function out of line; automatic inlining is off around it.
#pragma auto_inline off
void Simp_HUD::StartStopWiiMomentHUD(bool bStart)
{
    unsigned int uHudID = GetWiiMomentHUDID();

    if (uHudID) {
        const char *szFilename = 0;
        switch (Simp_Settings::s_eGameType) {
        case SIMP_GAMETYPE_WIIMOMENT_SUPERFOOD:
            szFilename = "GUIMenu\\Superfood_HUD.guiBE";
            break;
        case SIMP_GAMETYPE_WIIMOMENT_BARTWINGS:
            szFilename = "GUIMenu\\BartWings_HUD.guiBE";
            break;
        }

        if (bStart) {
            if (szFilename)
                Asura_ChunkLoading_System::LoadAsuraFile(szFilename, 0);
            Asura_GUIMenu_System::InitMenuPageData(uHudID, false);
        } else {
            Asura_GUIMenu_System::DeInitMenuPageData(uHudID);
            Asura_GUIMenu_System::DestroyMenuPage(uHudID, false);
        }
    }
}
#pragma auto_inline reset

// Updates the menus. In a Wii moment, also both players' scores and gas, the active player's score and the hot-seat
// state.
void Simp_HUD::Update()
{
    Simp_Menus::Update();

    s_bIsQuickDraw = Simp_Score_System::s_bIsQuickDraw;
    s_bIsWiiMoment = Simp_Settings::IsWiiMoment();

    if (Simp_Settings::IsWiiMoment()) {
        for (int i = 0; i < 2; i++) {
            bool bPlayer2 = i == 1;

            int iScore = Simp_Score_System::GetScore(bPlayer2 ? 1001 : 1000);
            if (i >= 0 && i < 2 && s_aiScore[i] != iScore)
                s_aiScore[i] = iScore;

            SetPlayerGas(Simp_Score_System::GetGas(bPlayer2 ? 1001 : 1000), i);
        }

        s_iActivePlayerScore = Simp_Score_System::GetScoreForActivePlayer();
        s_iHotSeatPlayer = Simp_Score_System::s_iCurrentHotSeatPlayer;
        s_bIsHotSeatGame = IsHotSeatGameType() && Simp_Settings::s_uNumberOfLocalPlayers > 1;
    }
}

// Draws the Wii moment's HUD page while the game isn't paused.
void Simp_HUD::Render()
{
    if (Simp_Settings::IsWiiMoment() && !Simp_Game_Core::IsPaused()) {
        unsigned int uHudID = GetWiiMomentHUDID();

        Asura_GUIMenu_Menu_Page *pxMenuPage = Asura_GUIMenu_System::GetMenuPageByID(uHudID);
        if (pxMenuPage) {
            Asura_Camera::SetCameraIndex(0);
            Asura_Render::Platform_ApplyCameraSettings();
            pxMenuPage->Update(Asura_Timers::s_fFrameTime);
            pxMenuPage->Render(0);
            Asura_Render::Platform_FlushDisplay();
        }
    }
}

// Sets a player's gas and moves the matching gas bar (Bite Night only), clamped to 0..100.
// NOTE: the original calls this function out of line; automatic inlining is off around it.
#pragma auto_inline off
void Simp_HUD::SetPlayerGas(int iGas, int iPlayer)
{
    if (Simp_Settings::s_eGameType == SIMP_GAMETYPE_WIIMOMENT_SUPERFOOD) {
        if (iPlayer >= 0 && iPlayer < 2 && s_aiGas[iPlayer] != iGas) {
            s_aiGas[iPlayer] = iGas;

            unsigned int uWidgetID;
            if (Asura_Camera::s_bIsWidescreen)
                uWidgetID = iPlayer == 0 ? 0xE1F64001u : 0xD2C74760u;
            else
                uWidgetID = iPlayer == 0 ? 0x3633ECFCu : 0x2704F45Bu;

            if (uWidgetID) {
                float fGas = 100.0f * Asura_Maths::ClampToRange((float)iGas / 100.0f, 0.0f, 1.0f);
                int iPosition = (int)(fGas > 0.0f ? 0.5f + fGas : fGas - 0.5f);
                Asura_GUIMenu_MessagePump::PostMessage(
                    uWidgetID, 0xffffffff,
                    (ASURA_GUIMENU_PROGRESSBAR_SETPOSITION << 16) | ASURA_GUIMENU_UI_MSG_ON_DATA_CHANGE,
                    Asura_GUIMenu_Root::ASURA_GUIMENU_TYPEID_WIDGET_PROGRESSBAR, iPosition);
            }
        }
    }
}
#pragma auto_inline reset
