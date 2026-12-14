// Development front end. Text menu for game mode, game type, level, player count and FMV. Asks
// "Enter proper menu flow?" the first time. Platform half fills the sorted level-file list.
#include "Simp_DevelopmentFrontEnd.h"
#include "Simp_Core_Prototype.h"
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"   // the inline operator new / delete (malloc / free)
#include "Asura_Bounding_Rectangle.h"
#include "Asura_CommandConsole.h"
#include "Asura_Font_System.h"
#include "Asura_Input.h"
#include "Asura_List.h"
#include "Asura_Music_System.h"
#include "Asura_Overlay_Quad.h"
#include "Asura_Render.h"
#include "Asura_Sound_System.h"
#include "Asura_String.h"
#include "Asura_StringUtil.h"
#include "Asura_Timers.h"
#include "Asura_UserInput.h"
#include "Asura_Viewport.h"
#include "Simp_Menus.h"

extern char *Asura_BuildTimeAndDate;
extern "C" int stricmp(const char *, const char *);   // MSL

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

static bool g_bLevelNamesInitialised;
static Asura_List<Asura_String> g_xLevelNames;
static int g_iCurrentLevel;

bool Simp_DevelopmentFrontEnd::s_bSetupComplete;
float Simp_DevelopmentFrontEnd::s_fIgnoreInputTimer;
SIMP_DFE_MENUMODE Simp_DevelopmentFrontEnd::s_eMenuMode;
SIMP_DFE_OPTIONS Simp_DevelopmentFrontEnd::s_eCurrentlyHighlitOption = SIMP_DFE_OPTION_LEVEL_SELECTION;
SIMP_DFE_GAMEMODES Simp_DevelopmentFrontEnd::s_eCurrentGameMode;
SIMP_GAMETYPES Simp_DevelopmentFrontEnd::s_eCurrentGameType;
int Simp_DevelopmentFrontEnd::s_iNumberOfPlayers = 1;
int Simp_DevelopmentFrontEnd::s_iFMVIndex;
int Simp_DevelopmentFrontEnd::s_iFMVAudioTrack;
bool Simp_DevelopmentFrontEnd::s_bQuitRequested;
bool Simp_DevelopmentFrontEnd::s_bUsingDevFE;

int Simp_DevelopmentFrontEnd::s_aaiMinMaxPlayers[SIMP_DFE_NUM_GAMEMODES][2] = {
    { 1, 2 },
};

const char *Simp_DevelopmentFrontEnd::s_aszGameModeNames[SIMP_DFE_NUM_GAMEMODES] = {
    "SP - LOAD LEVEL",
};

const bool Simp_DevelopmentFrontEnd::s_abGameModesAvailable[SIMP_DFE_NUM_GAMEMODES] = {
    true,
};

const char *Simp_DevelopmentFrontEnd::s_aszGameTypeNames[SIMP_NUM_GAMETYPES] = {
    "Normal",
    "Challenge - Time",
    "Challenge - Collection",
    "Challenge - No Death",
    "Challenge - Special",
    "Wii Moment - Super Food",
    "Wii Moment - Catapult",
    "Wii Moment - Bart Wings",
    "Wii Moment - Homer Bowling",
    "Free for all",
};

// Level name nothing refers to. Only its string stays in the build.
extern const char *const g_szTestLevelName = "Test Mission 1";

bool Simp_DevelopmentFrontEnd::s_abGameTypeAvailableSP[SIMP_NUM_GAMETYPES] = {
    true, true, true, true, true, true, true, true, true, false,
};

bool Simp_DevelopmentFrontEnd::s_abGameTypeAvailableMP[SIMP_NUM_GAMETYPES] = {
    false, false, false, false, false, false, false, false, false, true,
};

static bool g_bFirstTimeInDevFrontEnd = true;

static inline bool IsNetworkGameMode()
{
    switch (Simp_DevelopmentFrontEnd::s_eCurrentGameMode) {
    case SIMP_DFE_GAMEMODE_LOAD_SINGLE_ZONE:
        return false;
    }
    return true;
}

static inline void ApplySettings()
{
    Simp_Settings::s_bIsServer = true;
    Simp_Settings::s_bExternalNetwork = IsNetworkGameMode();
    Simp_Settings::s_bOnline = false;
    Simp_Settings::SetNumberOfLocalPlayers(Simp_DevelopmentFrontEnd::s_iNumberOfPlayers > 2 ? 2
                                                                                          : Simp_DevelopmentFrontEnd::s_iNumberOfPlayers);
    Simp_DevelopmentFrontEnd::s_bSetupComplete = true;
    Simp_Settings::s_eGameType = Simp_DevelopmentFrontEnd::s_eCurrentGameType;
    Simp_DevelopmentFrontEnd::s_bQuitRequested = false;
}

static inline bool IsOptionAvailable(SIMP_DFE_OPTIONS eOption)
{
    if (Simp_DevelopmentFrontEnd::s_eMenuMode == SIMP_DFE_MENUMODE_ASKABOUTPROPERFLOW) {
        switch (eOption) {
        case SIMP_DFE_OPTION_ACCEPT:
        case SIMP_DFE_OPTION_QUIT:
            return true;
        }
        return false;
    }
    switch (Simp_DevelopmentFrontEnd::s_eCurrentGameMode) {
    case SIMP_DFE_GAMEMODE_LOAD_SINGLE_ZONE:
        if ((unsigned int)eOption - SIMP_DFE_OPTION_SERVER_TO_JOIN <=
            SIMP_DFE_OPTION_FMV_AUDIO_TRACK - SIMP_DFE_OPTION_SERVER_TO_JOIN)
            return false;
        break;
    }
    return true;
}

static inline unsigned int GetOptionColour(SIMP_DFE_OPTIONS eOption)
{
    if (Simp_DevelopmentFrontEnd::s_eCurrentlyHighlitOption == eOption)
        return 0xffffffff;
    if (!IsOptionAvailable(eOption))
        return 0xff505050;
    return 0xffb0b0b0;
}

static inline unsigned int GetSelectionColour(SIMP_DFE_OPTIONS eOption)
{
    if (Simp_DevelopmentFrontEnd::s_eCurrentlyHighlitOption == eOption)
        return 0xffffffff;
    return 0xffb0b0b0;
}

// True if the front end's game type is a Wii moment.
static inline bool IsWiiMomentGameType()
{
    return (unsigned int)Simp_DevelopmentFrontEnd::s_eCurrentGameType - SIMP_GAMETYPE_WIIMOMENT_SUPERFOOD <=
        SIMP_GAMETYPE_WIIMOMENT_HOMERBOWLING - SIMP_GAMETYPE_WIIMOMENT_SUPERFOOD;
}

static inline bool IsKeyDown(int iKey)
{
    if (iKey < 533)
        return Asura_UserInput::CurrentInput[iKey] != 0;
    return false;
}

static inline bool IsKeyPressed(int iKey)
{
    bool bPressed = false;
    if (Asura_UserInput::CurrentInput[iKey] && !Asura_UserInput::PreviousInput[iKey])
        bPressed = true;
    return bPressed;
}

void Simp_DevelopmentFrontEnd::Initialise()
{
    s_bSetupComplete = false;
    s_fIgnoreInputTimer = 0.75f;
    if (g_bFirstTimeInDevFrontEnd) {
        s_eMenuMode = SIMP_DFE_MENUMODE_ASKABOUTPROPERFLOW;
        s_eCurrentlyHighlitOption = SIMP_DFE_OPTION_ACCEPT;
        g_bFirstTimeInDevFrontEnd = false;
    } else {
        s_eMenuMode = SIMP_DFE_MENUMODE_GAMESETUP;
        s_eCurrentlyHighlitOption = SIMP_DFE_OPTION_LEVEL_SELECTION;
    }
    s_iNumberOfPlayers = s_aaiMinMaxPlayers[s_eCurrentGameMode][0];
    if (!s_abGameTypeAvailableSP[s_eCurrentGameType])
        AlterGameType(true);
    Simp_Menus::s_bDevMode = true;
}

bool Simp_DevelopmentFrontEnd::Update()
{
    Simp_Core::s_bStartedFromDevMenu = false;
    Asura_Music_System::Update();
    if (!g_bLevelNamesInitialised && s_eMenuMode != SIMP_DFE_MENUMODE_ASKABOUTPROPERFLOW) {
        Platform_GetLevelFiles();
        g_iCurrentLevel = 0;
        g_bLevelNamesInitialised = true;
        AlterLevelSelection(true);
    }
    Asura_Music_System::Update();
    switch (s_eMenuMode) {
    case SIMP_DFE_MENUMODE_GAMESETUP:
        Asura_Input::Update();
        Asura_CommandConsole::Update();
        if (!Asura_CommandConsole::IsConsoleDown())
            Update_KeyControls();
        Render();
        break;
    case SIMP_DFE_MENUMODE_STARTING_NETWORK: {
        bool bFinished = Platform_UpdateStartingNetworkMode();
        if (bFinished) {
            if (Platform_NeedToStartNetworkMode()) {
                s_eCurrentGameMode = SIMP_DFE_GAMEMODE_LOAD_SINGLE_ZONE;
                s_eMenuMode = SIMP_DFE_MENUMODE_GAMESETUP;
            } else {
                s_eMenuMode = SIMP_DFE_MENUMODE_GAMESETUP;
            }
        }
        Platform_RenderStartingNetworkMode();
        break;
    }
    case SIMP_DFE_MENUMODE_BUILD_FMV_LIST: {
        bool bFinished = Platform_UpdateBuildFMVList();
        if (bFinished) {
            if (Platform_NeedToBuildFMVList()) {
                s_eCurrentGameMode = SIMP_DFE_GAMEMODE_LOAD_SINGLE_ZONE;
                s_eMenuMode = SIMP_DFE_MENUMODE_GAMESETUP;
            } else {
                s_eMenuMode = SIMP_DFE_MENUMODE_GAMESETUP;
            }
        }
        Platform_RenderBuildFMVList();
        break;
    }
    case SIMP_DFE_MENUMODE_ASKABOUTPROPERFLOW:
        Asura_Input::Update();
        Update_KeyControls();
        Render();
        break;
    }
    Asura_Sound_System::Update();
    return s_bSetupComplete;
}

void Simp_DevelopmentFrontEnd::Shutdown()
{
    Asura_Music_System::Pause(true);
    Asura_List_It<Asura_String> xIt(g_xLevelNames);
    while (!xIt.Done()) {
        delete xIt.GetCurrent();
        xIt.Next();
    }
    g_xLevelNames.ClearList();
    g_bLevelNamesInitialised = false;
    if (!IsNetworkGameMode())
        Platform_ShutdownNetworkMode();
    Platform_ClearFMVList();
}

void Simp_DevelopmentFrontEnd::Update_KeyControls()
{
    if (s_fIgnoreInputTimer >= 0.0f) {
        s_fIgnoreInputTimer -= Asura_Timers::s_fFrameTime;
        return;
    }
    if (Asura_UserInput::CurrentInput[274] && IsKeyPressed(371)) {
        Simp_Core::RequestState(SIMP_GAMESTATE_SHUTTING_DOWN);
        s_bSetupComplete = true;
        return;
    }
    if (s_eCurrentlyHighlitOption == SIMP_DFE_OPTION_QUIT && Asura_Input::IsDebouncedKeyPressed(0, s_aiDFEControls[4])) {
        if (s_eMenuMode == SIMP_DFE_MENUMODE_ASKABOUTPROPERFLOW) {
            s_eMenuMode = SIMP_DFE_MENUMODE_GAMESETUP;
            s_eCurrentlyHighlitOption = SIMP_DFE_OPTION_LEVEL_SELECTION;
        } else {
            s_bSetupComplete = true;
            s_bQuitRequested = true;
        }
        return;
    }
    if (s_eCurrentlyHighlitOption == SIMP_DFE_OPTION_ACCEPT && Asura_Input::IsDebouncedKeyPressed(0, s_aiDFEControls[4])) {
        if (s_eMenuMode == SIMP_DFE_MENUMODE_ASKABOUTPROPERFLOW) {
            Simp_Menus::s_bDevMode = false;
            char szBuffer[256];
            Asura_PrintfToBfr(szBuffer, "envs\\frontend.%s", 256, true, Platform_GetShortPlatformName());
            Simp_Settings::SetLevelName(szBuffer);
            ApplySettings();
        } else {
            OnAccept();
        }
        return;
    }
    if (Asura_Input::IsDebouncedKeyPressed(0, s_aiDFEControls[0])) {
        bool bFinalised = false;
        while (!bFinalised) {
            if (s_eCurrentlyHighlitOption == SIMP_DFE_OPTION_GAME_MODE)
                s_eCurrentlyHighlitOption = SIMP_DFE_NUM_OPTIONS;
            s_eCurrentlyHighlitOption = (SIMP_DFE_OPTIONS)(s_eCurrentlyHighlitOption - 1);
            bFinalised = IsOptionAvailable(s_eCurrentlyHighlitOption);
        }
    }
    if (Asura_Input::IsDebouncedKeyPressed(0, s_aiDFEControls[1])) {
        bool bFinalised = false;
        while (!bFinalised) {
            s_eCurrentlyHighlitOption = (SIMP_DFE_OPTIONS)(s_eCurrentlyHighlitOption + 1);
            if (s_eCurrentlyHighlitOption == SIMP_DFE_NUM_OPTIONS)
                s_eCurrentlyHighlitOption = SIMP_DFE_OPTION_GAME_MODE;
            bFinalised = IsOptionAvailable(s_eCurrentlyHighlitOption);
        }
    }
    if (Asura_Input::IsDebouncedKeyPressed(0, s_aiDFEControls[2]) ||
        Asura_Input::IsDebouncedKeyPressed(0, s_aiDFEControls[3])) {
        bool bIncrement = !Asura_Input::IsDebouncedKeyPressed(0, s_aiDFEControls[2]);
        switch (s_eCurrentlyHighlitOption) {
        case SIMP_DFE_OPTION_GAME_MODE: {
            SIMP_DFE_GAMEMODES eOldMode = s_eCurrentGameMode;
            SIMP_DFE_GAMEMODES eMode = eOldMode;
            do {
                if (bIncrement) {
                    eMode = (SIMP_DFE_GAMEMODES)(eMode + 1);
                    if (eMode == SIMP_DFE_NUM_GAMEMODES)
                        eMode = SIMP_DFE_GAMEMODE_LOAD_SINGLE_ZONE;
                } else {
                    if (eMode == SIMP_DFE_GAMEMODE_LOAD_SINGLE_ZONE)
                        eMode = SIMP_DFE_NUM_GAMEMODES;
                    eMode = (SIMP_DFE_GAMEMODES)(eMode - 1);
                }
            } while (!s_abGameModesAvailable[eMode]);
            s_eCurrentGameMode = eMode;
            if (eMode != eOldMode) {
                Asura_Music_System::Pause(true);
                s_iNumberOfPlayers = s_aaiMinMaxPlayers[s_eCurrentGameMode][0];
                if (!s_abGameTypeAvailableSP[s_eCurrentGameType])
                    AlterGameType(true);
            }
            break;
        }
        case SIMP_DFE_OPTION_GAME_TYPE:
            AlterGameType(bIncrement);
            break;
        case SIMP_DFE_OPTION_LEVEL_SELECTION: {
            int iStep = IsKeyDown(s_aiDFEControls[6]) ? 10 : 1;
            int iLevel = g_iCurrentLevel + iStep * (bIncrement ? 1 : -1);
            int iCount = g_xLevelNames.m_iNumEntries;
            if (iCount) {
                while (iLevel < 0)
                    iLevel += iCount;
                while (iLevel >= iCount)
                    iLevel -= iCount;
                g_iCurrentLevel = iLevel;
            } else {
                g_iCurrentLevel = 0;
            }
            AlterLevelSelection(bIncrement);
            break;
        }
        case SIMP_DFE_OPTION_NUM_PLAYERS: {
            int iMax;
            int iMin;
            iMin = s_aaiMinMaxPlayers[s_eCurrentGameMode][0];
            iMax = s_aaiMinMaxPlayers[s_eCurrentGameMode][1];
            if (bIncrement) {
                if (++s_iNumberOfPlayers > iMax)
                    s_iNumberOfPlayers = iMin;
            } else {
                if (--s_iNumberOfPlayers < iMin)
                    s_iNumberOfPlayers = iMax;
            }
            break;
        }
        case SIMP_DFE_OPTION_SERVER_TO_JOIN:
            break;
        case SIMP_DFE_OPTION_FMV_TO_PLAY:
            if (bIncrement)
                s_iFMVIndex++;
            else if (s_iFMVIndex > 0)
                s_iFMVIndex--;
            break;
        case SIMP_DFE_OPTION_FMV_AUDIO_TRACK:
            if (bIncrement)
                s_iFMVAudioTrack++;
            else if (s_iFMVAudioTrack > 0)
                s_iFMVAudioTrack--;
            break;
        }
    }
}

void Simp_DevelopmentFrontEnd::Render()
{
    Asura_Render::BeginFrame();
    Asura_Render::Overlay.Colour = 0xff000000;
    Asura_Render::Overlay.TextureIndex = -1;
    Asura_Render::Overlay.TranslucencyMode = ASURA_TRANSLUCENCY_OFF;
    Asura_Render::Overlay.SetRectXY(0.0f, 0.0f, (float)Asura_Viewport::Width, (float)Asura_Viewport::Height);
    Asura_Render::Overlay.Render(true);
    Asura_Render::Platform_FlushDisplay();
    Asura_Font_System::SetFont(0);
    Asura_Font_System::SetFontScale(0, 1.0f);
    {
        float fFontSize = 0.0008f * (float)Asura_Viewport::Width;
        float fXPosition = 0.05f;
        float fYPosition = 0.08f;
        Asura_Font_System::Print(fXPosition, fYPosition, fFontSize, 0xffb0b0b0, 3, "DEVELOPER MENU");
        Asura_Font_System::Print(1.0f - fXPosition, fYPosition, fFontSize, 0xffb0b0b0, 9, Asura_BuildTimeAndDate);
        fYPosition += 0.075f;
        {
            char *szPlatformName = Platform_GetShortPlatformName();
            char *szBuildName = Platform_GetShortBuildName();
            char szSecondLine[32];
            Asura_PrintfToBfr(szSecondLine, "%s%s%s", 32, true, szPlatformName, *szBuildName ? " " : "", szBuildName);
            Asura_Font_System::Print(1.0f - fXPosition, fYPosition, fFontSize, 0xffb0b0b0, 9, szSecondLine);
        }
        fYPosition = 0.2f;
        if (s_eMenuMode == SIMP_DFE_MENUMODE_ASKABOUTPROPERFLOW) {
            fYPosition += 0.15f;
            Asura_Font_System::Print(fXPosition, fYPosition, fFontSize, 0xffb0b0b0, 3, "Enter proper menu flow?");
            fYPosition += 0.3f;
            Asura_Font_System::Print(fXPosition, fYPosition, fFontSize, GetSelectionColour(SIMP_DFE_OPTION_ACCEPT), 3, "OK THEN");
            fYPosition += 0.075f;
            Asura_Font_System::Print(fXPosition, fYPosition, fFontSize, GetSelectionColour(SIMP_DFE_OPTION_QUIT), 3, "NO WAY");
        } else {
            char szBuffer[256];
            Asura_PrintfToBfr(szBuffer, "Game Mode    : %s", 256, true, s_aszGameModeNames[s_eCurrentGameMode]);
            Asura_Font_System::Print(fXPosition, fYPosition, fFontSize, GetOptionColour(SIMP_DFE_OPTION_GAME_MODE), 3, szBuffer);
            fYPosition += 0.075f;
            Asura_PrintfToBfr(szBuffer, "Game Type : %s", 256, true, s_aszGameTypeNames[s_eCurrentGameType]);
            Asura_Font_System::Print(fXPosition, fYPosition, fFontSize, GetOptionColour(SIMP_DFE_OPTION_GAME_TYPE), 3, szBuffer);
            fYPosition += 0.075f;
            {
                const char *szMapName = "NULL";
                Asura_String *pxLevel = g_xLevelNames.GetEntryByIndex(g_iCurrentLevel);
                if (pxLevel)
                    szMapName = pxLevel->Buffer;
                static Asura_Bounding_Rectangle xBoundingBox(fXPosition, fYPosition, 0.96f, fYPosition + 0.15f);
                Asura_PrintfToBfr(szBuffer, "Map          : %s", 256, true, szMapName);
                PrintInRectangle(xBoundingBox, GetOptionColour(SIMP_DFE_OPTION_LEVEL_SELECTION), fFontSize, 387, szBuffer);
            }
            fYPosition += 0.15f + 0.075f;   // the box height plus one line
            Asura_PrintfToBfr(szBuffer, "Players      : %d", 256, true, s_iNumberOfPlayers);
            Asura_Font_System::Print(fXPosition, fYPosition, fFontSize, GetOptionColour(SIMP_DFE_OPTION_NUM_PLAYERS), 3, szBuffer);
            fYPosition += 0.075f;
            Asura_PrintfToBfr(szBuffer, "Server       : %s", 256, true, 0);
            Asura_Font_System::Print(fXPosition, fYPosition, fFontSize, GetOptionColour(SIMP_DFE_OPTION_SERVER_TO_JOIN), 3,
                                     szBuffer);
            fYPosition += 0.075f;
            Asura_Font_System::Print(fXPosition, fYPosition, fFontSize, GetSelectionColour(SIMP_DFE_OPTION_ACCEPT), 3, "ACCEPT");
            fYPosition += 0.075f;
            Asura_Font_System::Print(fXPosition, fYPosition, fFontSize, GetSelectionColour(SIMP_DFE_OPTION_QUIT), 3, "QUIT");
        }
    }
    Asura_CommandConsole::Render();
    Asura_Render::Platform_FlushDisplay();
    Asura_Render::EndFrame();
}

// NOTE: the original keeps OnAccept out of line but inlines AlterGameType, so auto-inlining is off here.
#pragma auto_inline off
void Simp_DevelopmentFrontEnd::OnAccept()
{
    s_bUsingDevFE = true;
    if (g_xLevelNames.m_iNumEntries) {
        Simp_Settings::SetLevelName(g_xLevelNames.GetEntryByIndex(g_iCurrentLevel)->Buffer);
        Simp_Settings::s_bIsServer = true;
        Simp_Settings::s_bExternalNetwork = IsNetworkGameMode();
        Simp_Settings::s_bOnline = false;
        Simp_Settings::SetNumberOfLocalPlayers(s_iNumberOfPlayers > 2 ? 2 : s_iNumberOfPlayers);
        s_bSetupComplete = true;
        Simp_Settings::s_eGameType = s_eCurrentGameType;
        s_bQuitRequested = false;
    }
}

#pragma auto_inline reset

void Simp_DevelopmentFrontEnd::AlterGameType(bool bIncrement)
{
    if (bIncrement) {
        s_eCurrentGameType = (SIMP_GAMETYPES)(s_eCurrentGameType + 1);
        if (s_eCurrentGameType == SIMP_NUM_GAMETYPES)
            s_eCurrentGameType = SIMP_GAMETYPE_NORMAL;
    } else {
        if (s_eCurrentGameType == SIMP_GAMETYPE_NORMAL)
            s_eCurrentGameType = SIMP_NUM_GAMETYPES;
        s_eCurrentGameType = (SIMP_GAMETYPES)(s_eCurrentGameType - 1);
    }
    if (!s_abGameTypeAvailableSP[s_eCurrentGameType])
        AlterGameType(bIncrement);
    AlterLevelSelection(true);
}

void Simp_DevelopmentFrontEnd::AlterLevelSelection(bool bIncrement)
{
    bool bWiiMoment = IsWiiMomentGameType();
    int iCount = g_xLevelNames.m_iNumEntries;
    const char *szStart;
    if (!iCount)
        return;
    switch (s_eCurrentGameType) {
    case SIMP_GAMETYPE_WIIMOMENT_SUPERFOOD:
        szStart = "envs\\wm_sf";
        break;
    case SIMP_GAMETYPE_WIIMOMENT_CATAPULT:
        szStart = "envs\\wm_cat";
        break;
    case SIMP_GAMETYPE_WIIMOMENT_BARTWINGS:
        szStart = "envs\\wm_bw";
        break;
    case SIMP_GAMETYPE_WIIMOMENT_HOMERBOWLING:
        szStart = "envs\\wm_hb";
        break;
    default:
        szStart = "envs\\wm_";
        break;
    }
    for (int i = 0; i < iCount; i++) {
        int iTest = (iCount + g_iCurrentLevel + i * (bIncrement ? 1 : -1)) % iCount;
        if (iTest >= 0 && iTest < iCount) {
            Asura_String *pxName = g_xLevelNames.GetEntryByIndex(iTest);
            if (pxName && Asura_StringUtil::StartsWith(pxName->Buffer, szStart, true) == bWiiMoment) {
                g_iCurrentLevel = iTest;
                return;
            }
        }
    }
}

void Simp_DevelopmentFrontEnd::PrintInRectangle(const Asura_Bounding_Rectangle &xRect, unsigned int uColour, float fFontSize,
                                                unsigned int uFlags, const char *szText)
{
    Asura_Font_System::Print(xRect, 0.0f, 0.0f, 1.0f, fFontSize, uColour, uFlags, szText);
}

void Simp_DevelopmentFrontEnd::AddLevelFile(Asura_String *pxFile)
{
    Asura_List_Node<Asura_String> *pxNode;
    ++g_xLevelNames.m_iNumEntries;
    pxNode = (!g_xLevelNames.m_pMemSupplyFuncPtr ? (Asura_List_Node<Asura_String> *)malloc(sizeof(Asura_List_Node<Asura_String>))
                                                 : (Asura_List_Node<Asura_String> *)g_xLevelNames.m_pMemSupplyFuncPtr());
    pxNode->m_pxObject = pxFile;
    pxNode->m_pxNext = 0;
    pxNode->m_pxPrev = 0;
    for (Asura_List_Node<Asura_String> *pxAt = g_xLevelNames.m_pxHead; pxAt; pxAt = pxAt->m_pxNext) {
        if (stricmp(pxNode->m_pxObject->Buffer, pxAt->m_pxObject->Buffer) <= 0) {
            pxNode->m_pxPrev = pxAt->m_pxPrev;
            pxNode->m_pxNext = pxAt;
            if (pxAt->m_pxPrev)
                pxAt->m_pxPrev->m_pxNext = pxNode;
            pxAt->m_pxPrev = pxNode;
            if (pxAt == g_xLevelNames.m_pxHead)
                g_xLevelNames.m_pxHead = pxNode;
            return;
        }
        if (!pxAt->m_pxNext || stricmp(pxNode->m_pxObject->Buffer, pxAt->m_pxNext->m_pxObject->Buffer) <= 0) {
            pxNode->m_pxPrev = pxAt;
            pxNode->m_pxNext = pxAt->m_pxNext;
            if (pxAt->m_pxNext)
                pxAt->m_pxNext->m_pxPrev = pxNode;
            else
                g_xLevelNames.m_pxTail = pxNode;
            pxAt->m_pxNext = pxNode;
            return;
        }
    }
    g_xLevelNames.m_pxHead = pxNode;
    g_xLevelNames.m_pxTail = pxNode;
}
