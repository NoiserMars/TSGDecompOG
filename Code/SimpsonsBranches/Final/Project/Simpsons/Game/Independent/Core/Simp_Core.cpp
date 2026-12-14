// TSG game core: start-up, shutdown, and the main loop's game states (front end, in game, level transitions).
// Start-up clears the screen for two frames and installs the project hooks; late start-up sets the widescreen
// flag and loads the localised goals file. In game: exit/continue requests and the Wii Moments. Transitions
// recognise "wm" (Wii Moment) levels.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
// NOTE: it is defined before the HUD tables of Simp_Platform_HUD_IDs.h so that it is constructed first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Simp_Platform_HUD_IDs.h"
#include "Simp_Core.h"
#include "Asura_Render.h"
#include "Asura_Viewport.h"
#include "Asura_Camera.h"
#include "Asura_Font_System.h"
#include "Asura_LocalisedText.h"
#include "Asura_Chunk_Loaders.h"          // SetProjectSpecificChunkParser
#include "Asura_ChunkLoading_System.h"
#include "Simp_Chunk_Loaders.h"
#include "Asura_Entity_System.h"
#include "Asura_Project_Entity.h"         // Simp_Entity_System
#include "Asura_Teleport_System.h"
#include "Asura_ServerNode_GamesceneAttractor.h"
#include "Asura_StaticMessage_System.h"
#include "Simp_StaticMessage_System.h"
#include "Asura_Rumble_System.h"
#include "Simp_Rumble_System.h"
#include "Asura_Dynamic_Extents.h"
#include "Simp_Dynamic_Extents.h"
#include "Asura_Physics_Object.h"
#include "Simp_Physics.h"
#include "Simp_LoadAndSave.h"
#include "Simp_ThoughtBubble.h"
#include "Simp_HUD.h"
#include "Simp_Score_System.h"
#include "Simp_PlayerUpgrades.h"
#include "Simp_PlayerProfileLoadAndSave.h"
#include "Simp_Settings.h"
#include "Simp_Menus.h"
#include "Simp_ServerEntity_Player.h"
#include "Simp_Game_Core.h"
#include "Asura_Core.h"
#include "Asura_Network.h"
#include "Simp_Server.h"
#include "Simp_Client.h"
#include "Asura_Timers.h"
#include "Asura_StringUtil.h"
#include "Asura_String.h"                 // Asura_PrintfToBfr, strlen

// Not read anywhere in the game.
char *DefaultFileToLoad;

SIMP_GAMESTATE_ID Simp_Core::s_eGameState;
SIMP_GAMESTATE_ID Simp_Core::s_ePendingGameState;
bool Simp_Core::s_bReadyToQuit;

// Installs the chunk parser before platform start-up, clears the screen to black for two frames, then installs the
// project hooks (entity, static-message filter, rumble) and clears the font's platform Y scale.
void Simp_Core::EarlyInitialise()
{
    SetProjectSpecificChunkParser(Simp_ChunkLoading_System::ParseChunk);
    Platform_EarlyInitialise();
    Asura_LocalisedText::Initialise(Platform_GetLanguage());

    int iFrame = 2;
    while (iFrame--) {
        Asura_Render::BeginFrame();
        Asura_Render::Overlay.Colour = 0;
        Asura_Render::Overlay.TextureIndex = -1;
        Asura_Render::Overlay.TranslucencyMode = ASURA_TRANSLUCENCY_NORMAL;
        Asura_Render::Overlay.SetRectXY(0.0f, 0.0f, (float)Asura_Viewport::Width, (float)Asura_Viewport::Height);
        Asura_Render::Overlay.Render(true);
        Asura_Render::Platform_FlushDisplay();
        Asura_Render::EndFrame();
    }

    Asura_Entity_System::s_pfnProjectDeliverMessageToServerEntity = Simp_Entity_System::DeliverMessageToMetaGUID;
    Asura_Teleport_System::s_pfnProjectTeleportServerEntity = Simp_Entity_System::TeleportServerEntity;
    Asura_ServerNode_GamesceneAttractor::s_pfnProjectAttractServerEntity = Simp_Entity_System::SendAttractionPulseToMetaGUID;
    Asura_StaticMessage_System::SetMessageFilterCallback(Simp_StaticMessage_System::MessageFilterCallback);
    Asura_Rumble_System::s_pfnProjectIsRumbleActive = Simp_Rumble_System::IsRumbleActive;
    Asura_Rumble_System::s_pfnProjectGetRumblerPosition = Simp_Rumble_System::GetRumblerPosition;
    Asura_Font_System::s_bUsePlatformYScaleFactor = false;
}

// Sets the widescreen flag. The goals file name carries the current language's two-character code.
void Simp_Core::LateInitialise()
{
    Platform_LateInitialise();
    Asura_Render::SetRenderForWidescreen(Asura_Camera::s_bIsWidescreen);
    Asura_Dynamic_Extents::SetExtentsHandler(Simp_Dynamic_Extents::GetCollisionObject_ExtentsHandler);
    Asura_Physics_Object::SetDefaultFlagsOfPolysToIgnoreCallback(Simp_Physics::GetDefaultFlagsOfPolysToIgnore);
    Simp_LoadAndSave::Initialise();

    char acBuffer[32];
    Asura_PrintfToBfr(acBuffer, "Misc\\Goals\\Goals_%s.asrBE", sizeof(acBuffer), true,
                      Asura_LocalisedText::GetTwoCharCodeForCurLang());
    Asura_ChunkLoading_System::LoadAsuraFile(acBuffer);
    Asura_ChunkLoading_System::LoadAsuraFile("Misc\\common.asr");

    Simp_ThoughtBubble::SetupStatics();
    Simp_HUD::Initialise();
    Simp_Score_System::AddConsoleVars();
    Simp_PlayerUpgrades::Initialise();
    Simp_Settings::Initialise();
}

// Shuts the load-and-save system down and stops the loading thread.
void Simp_Core::Shutdown()
{
    Simp_LoadAndSave::Shutdown();
    if (Asura_Network::IsNetworkInitialised())
        Asura_Network::Shutdown();
    Simp_HUD::Shutdown();
    Simp_Game_Core::ShutdownLoadingThread();
}

// Runs the current game state. The void state starts the front end as a single-player local server.
bool Simp_Core::MainLoop()
{
    CheckForStateChange();

    switch (s_eGameState) {
    case SIMP_GAMESTATE_VOID: {
        Simp_Menus::s_bDevMode = false;
        char acBuffer[256];
        Asura_PrintfToBfr(acBuffer, "envs\\frontend%s", sizeof(acBuffer), true, Platform_GetLevelExtension());
        Simp_Settings::SetLevelName(acBuffer);
        Simp_Settings::s_bIsServer = true;
        Simp_Settings::s_bExternalNetwork = false;
        Simp_Settings::s_bOnline = false;
        Simp_Settings::SetNumberOfLocalPlayers(1);
        Simp_Settings::s_eGameType = SIMP_GAMETYPE_NORMAL;
        s_ePendingGameState = SIMP_GAMESTATE_IN_GAME;
        break;
    }
    case SIMP_GAMESTATE_MENU_LOAD_LEVEL_REQUEST:
        s_ePendingGameState = SIMP_GAMESTATE_IN_GAME;
        break;
    case SIMP_GAMESTATE_IN_GAME:
        ExecuteState_InGame();
        break;
    case SIMP_GAMESTATE_SHUTTING_DOWN:
        s_bReadyToQuit = true;
        break;
    case SIMP_GAMESTATE_TRANSITION:
        ExecuteState_Transition();
        break;
    }

    Asura_Timers::HandlePrimaryTimer();
    return !s_bReadyToQuit;
}

void Simp_Core::RequestState(SIMP_GAMESTATE_ID eState)
{
    s_ePendingGameState = eState;
}

// A level-load request waits while a load or save is busy. Leaving the game shuts down the game core and the
// network; entering it resets the engine and starts the network with the project's server/client handlers.
void Simp_Core::CheckForStateChange()
{
    if (s_ePendingGameState == s_eGameState)
        return;
    if (s_ePendingGameState == SIMP_GAMESTATE_MENU_LOAD_LEVEL_REQUEST && Simp_LoadAndSave::IsBusy())
        return;

    if (s_eGameState == SIMP_GAMESTATE_IN_GAME) {
        Simp_Game_Core::Shutdown();
        if (Asura_Network::IsNetworkInitialised())
            Asura_Network::Shutdown();
    }
    if (s_ePendingGameState == SIMP_GAMESTATE_IN_GAME) {
        Asura_Core::Reset();
        Asura_Network::Initialise(false, true, Simp_Server::MessageHandler, Simp_Client::MessageHandler, 2, 2, 1, 0);
        Simp_Game_Core::Initialise();
    }
    s_eGameState = s_ePendingGameState;
}

// Clears the transition data member by member, same as Simp_TransitionData's ctor.
static inline void ResetTransitionData()
{
    Simp_Settings::s_xTransitionData.m_uFlags = 0;
    for (int i = 0; i < 6; ++i) Simp_Settings::s_xTransitionData.m_afPlayerResources[i] = 0.0f;
    for (int j = 0; j < 46; ++j) Simp_Settings::s_xTransitionData.m_auPlayerInventory[j] = 0;
    Simp_Settings::s_xTransitionData.m_fLevelTimer = 0.0f;
    Simp_Settings::s_xTransitionData.m_uNumDeaths = 0;
}

// Exit request: back to the front end, leaving a Wii Moment first. If the profile save was cancelled the request is
// dropped. Continue request: loads the next level, keeping the players' last characters only in a two-player game.
// Both wait while a load or save is busy.
// NOTE: the later block's buffer is declared later, as in the original.
void Simp_Core::ExecuteState_InGame()
{
    Simp_Game_Core::Update();

    if (Simp_Game_Core::s_bRequestExit && !Simp_LoadAndSave::IsBusy()) {
        if (Simp_PlayerProfileLoadAndSave::s_eResult == SIMP_LOADSAVE_CANCELLED) {
            Simp_Game_Core::s_bRequestExit = false;
            return;
        }
        if (Simp_Settings::IsWiiMoment()) {
            Simp_Settings::s_eGameType = SIMP_GAMETYPE_NORMAL;
            Simp_Settings::SetPendingLevelName("");
        }
        Simp_Settings::SetNumberOfLocalPlayers(1);
        ResetTransitionData();
        Simp_ServerEntity_Player::s_uPlayer0LastCharacterType = Simp_ServerEntity_Player::s_uPlayer1LastCharacterType = 0;
        char acBuffer[128];
        Asura_PrintfToBfr(acBuffer, "envs\\Frontend%s", sizeof(acBuffer), true, Platform_GetLevelExtension());
        Simp_Settings::SetLevelName(acBuffer);
        s_ePendingGameState = SIMP_GAMESTATE_MENU_LOAD_LEVEL_REQUEST;
    }

    if (Simp_Game_Core::s_bRequestContinue && !Simp_LoadAndSave::IsBusy()) {
        ResetTransitionData();
        if (Simp_Settings::s_uNumberOfLocalPlayers == 1)
            Simp_ServerEntity_Player::s_uPlayer0LastCharacterType = Simp_ServerEntity_Player::s_uPlayer1LastCharacterType = 0;
        char acBuffer[128];
        Asura_PrintfToBfr(acBuffer, "%s%s", sizeof(acBuffer), true,
                          Simp_Menus::GetLevelToGotoNext(Simp_Settings::s_acLevelName), Platform_GetLevelExtension());
        Simp_Settings::SetLevelName(acBuffer);
        s_ePendingGameState = SIMP_GAMESTATE_MENU_LOAD_LEVEL_REQUEST;
    }
}

// The old level's file name is the bit of its full name between the first backslash and the next '.'. A "wm" target
// is a Wii Moment: the old level becomes the pending level and the fourth character picks the game type. Coming back
// from a Wii Moment reloads the saved checkpoint.
// NOTE: the locals are declared in this order, as the original build needs.
void Simp_Core::ExecuteState_Transition()
{
    char szNewFileName[64];
    char szNewFileFullName[256];
    char szOldFileFullName[256];

    Asura_PrintfToBfr(szNewFileName, "%s", sizeof(szNewFileName), true, Simp_Settings::s_szPendingLevelName);
    Asura_PrintfToBfr(szOldFileFullName, "%s", sizeof(szOldFileFullName), true, Simp_Settings::s_acLevelName);

    char szOldFileName[64];
    szOldFileName[0] = 0;
    for (unsigned int u = 0; u < strlen(szOldFileFullName); u++) {
        if (szOldFileFullName[u] == '\\') {
            for (unsigned int v = u + 1; v < strlen(szOldFileFullName); v++) {
                if (szOldFileFullName[v] == '.')
                    break;
                szOldFileName[v - u - 1] = szOldFileFullName[v];
                szOldFileName[v - u] = 0;
            }
            break;
        }
    }

    Asura_PrintfToBfr(szNewFileFullName, "envs\\%s%s", sizeof(szNewFileFullName), true, szNewFileName,
                      Platform_GetLevelExtension());
    Simp_Settings::SetLevelName(szNewFileFullName);

    if (Asura_StringUtil::StartsWith(szNewFileName, "wm", true)) {
        Simp_Settings::SetPendingLevelName(szOldFileName);
        if (strlen(szNewFileName) >= 4) {
            switch (szNewFileName[3]) {
            case 'b':
                Simp_Settings::s_eGameType = SIMP_GAMETYPE_WIIMOMENT_BARTWINGS;
                break;
            case 'c':
                Simp_Settings::s_eGameType = SIMP_GAMETYPE_WIIMOMENT_CATAPULT;
                break;
            case 'h':
                Simp_Settings::s_eGameType = SIMP_GAMETYPE_WIIMOMENT_HOMERBOWLING;
                break;
            case 's':
                Simp_Settings::s_eGameType = SIMP_GAMETYPE_WIIMOMENT_SUPERFOOD;
                break;
            }
        }
    } else if (Asura_StringUtil::StartsWith(szOldFileName, "wm", true)) {
        Simp_LoadAndSave::s_bIsLoadingSavedCheckpoint = true;
        Simp_Settings::s_eGameType = SIMP_GAMETYPE_NORMAL;
        Simp_Settings::SetPendingLevelName("");
    } else {
        Simp_Settings::SetPendingLevelName("");
    }

    s_ePendingGameState = SIMP_GAMESTATE_IN_GAME;
}
