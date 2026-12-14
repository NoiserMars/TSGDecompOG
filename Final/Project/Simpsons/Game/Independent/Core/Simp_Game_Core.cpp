// Game core. Level load on the loading thread behind the load screen, then player and game system setup. Also
// per-camera screen fades, the game's requests (exit, win, fail, pause, checkpoints, restart), save/load, and
// player 2 drop-in/out.
// NOTE: the original is compiled with file-level inlining, so later functions can get inlined into earlier ones.
extern "C" void free(void *);
extern "C" void *malloc(unsigned long);
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_Game_Core.h"
#include "Asura_ProtoSaveBlock.h"
#include "Asura_SyncEvent.h"
#include "Simp_CoreEntityViews.h"
#include "Asura_Timers.h"
#include "Asura_HashedList.h"
#include "Simp_CoreRenderViews.h"
#include "Simp_CoreInitialiseViews.h"
#include "Asura_MemoryManagement_System.h"
#include "Asura_StreamValueViews.h"
#include "Simp_HUD_HashPair.h"

typedef char StartupVectorSize[sizeof(Asura_Vector_2) == 8 ? 1 : -1];
typedef char StartupColourSize[sizeof(Asura_RGBA) == 16 ? 1 : -1];

// Retail startup 0x80234010 supplies the values. The older prototype image array has twelve elements, retail
// has nineteen. Values are hashes, not pointers.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
// Module phase step 5: the original header Simp_Platform_HUD_IDs.h (prototype decl lines 103-109) replaces this
// file's copy of its file statics. HashPair comes from Simp_HUD_HashPair.h, included above.
#include "Simp_Platform_HUD_IDs.h"
static Asura_RGBA SIMP_OUTLINE_COLOUR(0.0f, 0.0f, 0.0f, 1.0f);
static Asura_RGBA SIMP_DARKEN_COLOUR(0.0f, 0.0f, 0.0f, 0.25f);

#include "Asura_Camera.h"
// Camera helpers that read and set the camera statics directly.
static inline void SetCoreCameraIndex(unsigned int index)
{
    if (index != Asura_Camera::s_uCameraIndex) {
        Asura_Camera::s_pxCurrentCamera = &Asura_Camera::s_axCameraStorage[index];
        Asura_Camera::s_uCameraIndex = index;
        Asura_Camera::s_ucCameraIndexBitFlag = 1 << index;
        Asura_Camera::s_bCameraHasChanged = true;
        Asura_Camera::s_xFrustumPlanes.m_bInvalid = true;
    }
}
// Puts every camera back to its defaults at the origin and selects camera 0.
static inline void ResetCoreCameras()
{
    for (int camera = 0; camera < Asura_Camera::s_iNumberOfCameras; ++camera) {
        SetCoreCameraIndex(camera);
        Asura_Camera::SetToDefaults();
        Asura_Camera::SetOrientation(Asura_Maths::ZeroEuler3);
        Asura_Camera::SetPosition(Asura_Maths::ZeroVector3);
    }
    SetCoreCameraIndex(0);
}
#include "Asura_GUIMenu_System.h"
#include "Simp_Menus.h"
#include "Asura_LoadAndSave.h"
#include "Simp_Settings.h"
// One player in a Wii moment, otherwise the number of local players.
inline unsigned int GetCoreNumberOfPlayers()
{
    if (Simp_Settings::IsWiiMoment()) return 1;
    return Simp_Settings::s_uNumberOfLocalPlayers;
}
// Clears the level's actual time in a player profile.
inline void ClearCoreLevelActualTime(Simp_PlayerProfile *pxProfile) { pxProfile->m_fLevelActualTime = 0.0f; }
#include "Simp_Score_System.h"
#include "Simp_Dialogue_Manager.h"
#include "Asura_Rumble_System.h"
#include "Simp_HUD.h"
#include "Simp_HUD_System.h"
#include "Asura_Module_System.h"
#include "Asura_Environment_System.h"
#include "Asura_CommandConsole.h"
#include "Simp_SortedRender.h"
#include "Simp_SpecialFX.h"
#include "Asura_SpecialFX_System.h"
#include "Simp_SpecialChars.h"
#include "Asura_Decal_System.h"
#include "Asura_Sound_System.h"
#include "Asura_Entity_System.h"
#include "Axon_System.h"
#include "Asura_ChunkLoading_System.h"
#include "Asura_StringUtil.h"
bool LoadAsuraFile(const char *);
#include "Asura_String.h"

// Loading and game-state flags shared with the loading thread.
static volatile bool g_bLoadFinished;
static bool g_bShowEntityStats;
static bool g_bFirstLoad = true;
static bool g_bForceEnableControls;
static bool g_bIsInitialising;
bool g_bIsLoadingCheckpointData;
enum PENDINGPLAYERCHANGE {
    PENDINGPLAYERCHANGE_NONE, PENDINGPLAYERCHANGE_DROPIN, PENDINGPLAYERCHANGE_DROPOUT
};
static PENDINGPLAYERCHANGE g_ePendingPlayerChange;
const char *g_szLevelToLoad;
// NOTE: volatile because the loading thread reads and writes it.
static volatile bool g_bLoadingThreadRunning;
static Asura_SyncEvent *g_pxLoadingEvent;

bool Simp_Game_Core::s_bRequestExit;
bool Simp_Game_Core::s_bRequestContinue;
bool Simp_Game_Core::s_bRequestWin;
bool Simp_Game_Core::s_bRequestFail;
bool Simp_Game_Core::s_bRequestDeathFail;
bool Simp_Game_Core::s_bRequestPause;
bool Simp_Game_Core::s_bRequestInterrupt;
bool Simp_Game_Core::s_bRequestCheckpointLoad;
bool Simp_Game_Core::s_bRequestCheckpointSave;
bool Simp_Game_Core::s_bRequestRestart;
bool Simp_Game_Core::s_bRequestObjectives;
bool Simp_Game_Core::s_bIsLevelFailed;
bool Simp_Game_Core::s_bIsLevelWon;
bool Simp_Game_Core::s_bRumblesStoppedForCutscene;
unsigned int Simp_Game_Core::s_uDevPauseItem;
unsigned int Simp_Game_Core::s_uDevPausePlayerIdx;
float Simp_Game_Core::s_fLevelTimer;
unsigned int Simp_Game_Core::s_uNumDeaths;
bool Simp_Game_Core::s_abFadingOut[2];
float Simp_Game_Core::s_afFade[2];
float Simp_Game_Core::s_afFadeTime[2];
bool Simp_Game_Core::s_bFadeAvailable = true;
float Simp_Game_Core::s_fDeathFailTimer;

// Loading thread entry point, defined at the end of the file.
static void ThreadFunc(const void *);


// Which load page to show. Bite Night and Bart Wings (Wii moments) have their own; else the platform override
// (Nintendo page on the first load), else the normal load page.
inline unsigned int Simp_Game_Core::GetLoadScreenHash()
{
    // NOTE: the game type is tested directly here rather than through IsWiiMoment.
    if ((unsigned int)(Simp_Settings::s_eGameType - SIMP_GAMETYPE_WIIMOMENT_SUPERFOOD) <=
        SIMP_GAMETYPE_WIIMOMENT_HOMERBOWLING - SIMP_GAMETYPE_WIIMOMENT_SUPERFOOD) {
        switch (Simp_Settings::s_eGameType) {
        case SIMP_GAMETYPE_WIIMOMENT_SUPERFOOD: return 0x8430c278U;   // "Wii_LoadScreen_SF"
        case SIMP_GAMETYPE_WIIMOMENT_BARTWINGS: return 0x8430c07aU;   // "Wii_LoadScreen_BW"
        }
    }
    unsigned int overridePage = Platform_GetLoadScreenOverrideHash(g_bFirstLoad);
    return overridePage ? overridePage : 0x63604e3aU;   // "WII_LoadScreen"
}

// Load page file, picked the same way as its hash.
const char *Simp_Game_Core::GetLoadScreenFile()
{
    // NOTE: the game type is tested directly here rather than through IsWiiMoment.
    if ((unsigned int)(Simp_Settings::s_eGameType - SIMP_GAMETYPE_WIIMOMENT_SUPERFOOD) <=
        SIMP_GAMETYPE_WIIMOMENT_HOMERBOWLING - SIMP_GAMETYPE_WIIMOMENT_SUPERFOOD) {
        switch (Simp_Settings::s_eGameType) {
        case SIMP_GAMETYPE_WIIMOMENT_SUPERFOOD: return "GUIMenu\\LoadPage_SF.guiBE";
        case SIMP_GAMETYPE_WIIMOMENT_BARTWINGS: return "GUIMenu\\LoadPage_BW.guiBE";
        }
    }
    const char *filename = Platform_GetLoadScreenOverrideFile(g_bFirstLoad);
    if (filename) return filename;
    return "GUIMenu\\loadpage.guiBE";
}

// Starts a level: load page up while the loading thread loads, create local players, then game systems,
// console variables and saved checkpoint. With one local player, every player-controlled character except one
// type goes back to the AI.
void Simp_Game_Core::Initialise()
{
    unsigned int count, index;
    g_bIsInitialising = true;
    Asura_Rumble_System::Initialise();
    Simp_Rumble_System::Initialise();
    s_bFadeAvailable = true;
    ResetCoreCameras();
    Simp_Dialogue_Manager::ResetForNewLevel();
    Platform_InitialiseBeforeLoad();
    Simp_Menus::SafeResetGameMenuVars();
    Simp_HUD::StopHUD();

    unsigned int loadPage = GetLoadScreenHash();
    if (!g_bFirstLoad || Platform_GetLoadScreenOverrideHash(g_bFirstLoad)) {
        {
            for (unsigned int frame = 0; frame < 2; ++frame) {
                Asura_Render::BeginFrame();
                Asura_Render::Overlay.Colour = 0xff000000U;
                Asura_Render::Overlay.TextureIndex = -1;
                Asura_Render::Overlay.TranslucencyMode = ASURA_TRANSLUCENCY_OFF;
                Asura_Render::Overlay.SetRectXY(0.0f, 0.0f, (float)Asura_Viewport::Width, (float)Asura_Viewport::Height);
                Asura_Render::Overlay.Render(true);
                Asura_Render::Platform_FlushDisplay();
                Asura_Render::EndFrame();
            }
        }
        const char *szFilename = GetLoadScreenFile();
        if (szFilename) {
            Asura_ChunkLoading_System::LoadAsuraFile(szFilename);
            Asura_GUIMenu_System::OpenMenuPage(loadPage, false, false);
        }
    }
    g_bLoadFinished = false;
    if (!Platform_DoLoad(ThreadFunc, Simp_Settings::s_acLevelName)) {
        if (!g_bLoadingThreadRunning) {
            g_pxLoadingEvent = new Asura_SyncEvent;
            g_bLoadingThreadRunning = true;
            Asura_Thread_System::Platform_CreateThread("loading thread", ThreadFunc, 0);
        }
        g_szLevelToLoad = Simp_Settings::s_acLevelName;
        g_pxLoadingEvent->SetSignal();
        while (!g_bLoadFinished) {
            Asura_GUIMenu_System::Update();
            Asura_Input::Update();
            Asura_Timers::HandlePrimaryTimer();
            Asura_Render::BeginFrame();
            Asura_GUIMenu_System::Render();
            Asura_Render::EndFrame();
            Asura_Thread_System::Platform_YieldCurrentThread();
        }
        g_szLevelToLoad = 0;
    }
    Asura_GUIMenu_System::CloseMenuPage(loadPage);
    Asura_GUIMenu_System::DestroyMenuPage(loadPage, false);
    {
        for (unsigned int frame = 0; frame < 2; ++frame) {
            Asura_Render::BeginFrame();
            Asura_Render::Overlay.Colour = 0xff000000U;
            Asura_Render::Overlay.TextureIndex = -1;
            Asura_Render::Overlay.TranslucencyMode = ASURA_TRANSLUCENCY_OFF;
            Asura_Render::Overlay.SetRectXY(0.0f, 0.0f, (float)Asura_Viewport::Width, (float)Asura_Viewport::Height);
            Asura_Render::Overlay.Render(true);
            Asura_Render::Platform_FlushDisplay();
            Asura_Render::EndFrame();
        }
    }
    Platform_InitialiseAfterLoad();
    if (Asura_Network::s_pfnProject_ServerMessageHandler) Simp_ServerEntity_StartPoint::CreatePlayers();
    count = Simp_Settings::s_uNumberOfLocalPlayers;
    for (index = 0; index < count; ++index) {
        Simp_Player *player = new Simp_Player(index + 1000);
        player->SetLocalPlayerIndex(index);
        player->SendPlayerConnectedMsg();
    }
    if (count == 1) {
        Simp_ServerEntity_Player *player = Simp_ServerEntity_Player::FindPlayerControlledBy(1001);
        if (player) player->SetUnderHumanControl(999, 0, false);
    }
    Asura_Entity_System::PostLoadInitialise();
    Axon_System::PostLoadInitialise();
    s_fLevelTimer = 0.0f;
    s_uNumDeaths = 0;
    ClearCoreLevelActualTime(Simp_Settings::GetPlayerProfile(0));
    Simp_Settings::s_xTransitionData.LoadData();
    Asura_Module_System::Initialise();
    Asura_Network::StartGame();
    s_bRequestExit = false;
    s_bRequestContinue = false;
    s_bRequestWin = false;
    s_bRequestFail = false;
    s_bRequestDeathFail = false;
    s_bRequestPause = false;
    s_bRequestInterrupt = false;
    s_bRequestObjectives = false;
    s_bIsLevelFailed = false;
    s_bIsLevelWon = false;
    s_bRumblesStoppedForCutscene = false;
    s_fDeathFailTimer = 0.0f;
    g_bForceEnableControls = false;
    Asura_CommandConsole::AddVar(L"Checkpoint.BackToCheckpoint", &s_bRequestCheckpointLoad, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"Debug.ShowEntityStats", &g_bShowEntityStats, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"WiiMoments.ForceEnableControls", &g_bForceEnableControls, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"DDR.ForceEnableControls", &g_bForceEnableControls, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Simp_ClientEntity_Actor::AddConsoleCommands();
    Simp_ClientEntity_Player::AddConsoleCommands();
    Simp_ClientEntity_HandOfBuddha::AddConsoleCommands();
    Simp_ServerEntity_PhysicalObject::AddConsoleCommands();
    Simp_ServerEntity_Homer::AddConsoleCommands();
    Simp_ClientEntity_Homer::AddConsoleCommands();
    Simp_ClientEntity_Bart::AddConsoleCommands();
    Simp_Homer_Homerball::AddConsoleCommands();
    Simp_ServerEntity_Marge::AddConsoleCommands();
    Simp_ClientEntity_Marge::AddConsoleCommands();
    Simp_ServerEntity_Player::AddConsoleCommands();
    Simp_ServerEntity_Actor::AddConsoleCommands();
    Simp_ServerEntity_PickupObject::AddConsoleCommands();
    Axon_Project_Sense_Vision::AddConsoleCommands();
    Simp_ServerActor_NPC::AddConsoleCommands();
    Simp_ServerEntity_PhysicsObject::AddConsoleCommands();
    Simp_ServerEntity_Projectile::AddConsoleCommands();
    Simp_Material_Sound_System::PostLoad_Initialise();
    Asura_String levelName(Simp_Settings::s_acLevelName);
    if (!Asura_StringUtil::StartsWith(levelName.Buffer, "envs\\frontend", true))
        Simp_LoadAndSave::DoSave(false, true, false);
    Simp_HUD::StartHUD();
    Simp_Menus::Start();
    Simp_Score_System::Initialise();
    Simp_LoadAndSave::DoRestoreCheckpoint();
    g_bIsInitialising = false;
    g_bFirstLoad = false;
    if (Simp_Settings::s_uNumberOfLocalPlayers < 2) {
        for (Asura_Hashed_List_ConstIt<Simp_ClientEntity_Player> it(&Simp_ClientEntity_Player::s_xList); !it.Done(); it.Next()) {
            const Simp_ClientEntity_Player *player = it.GetCurrent();
            if (player->GetCharacterType() != 6) {
                // NOTE: the guid is read again after the client lookup, which may change the entity's state.
                unsigned int guid;
                const Asura_Entity_Client *clientBase = player;
                guid = clientBase->Guid;
                Asura_Entity_Client *client = Asura_Entity_Client::s_xUpdateableList.FindEntity(guid);
                if (client && player->GetOwnerGuid() != 1000) {
                    guid = player->Guid;
                    Simp_ServerEntity_Player *server = Simp_ServerEntity_Player::FindEntity(guid);
                    if (server) server->SetUnderHumanControl(999, 0, false);
                }
            }
        }
    }
    for (unsigned int camera = 0; camera < 2; ++camera) {
        s_abFadingOut[camera] = false;
        s_afFade[camera] = 0.0f;
        s_afFadeTime[camera] = 1.0f;
    }
}

// Starts fading a camera out over the given time (when fades are available).
void Simp_Game_Core::FadeOut(unsigned int camera, float duration)
{
    if (s_bFadeAvailable) {
        s_abFadingOut[camera] = true;
        s_afFadeTime[camera] = duration;
    }
}
void Simp_Game_Core::FadeIn(unsigned int camera, float duration)
{
    s_abFadingOut[camera] = false;
    s_afFadeTime[camera] = duration;
}
// True once the fade has reached black (fading out) or clear (fading in).
bool Simp_Game_Core::FadeFinished(unsigned int camera)
{
    if (s_abFadingOut[camera]) return s_afFade[camera] >= 1.0f;
    return s_afFade[camera] <= 0.0f;
}
bool Simp_Game_Core::FadingOut(unsigned int camera) { return s_abFadingOut[camera]; }
// Camera index of a player's game camera, or 0.
unsigned int Simp_Game_Core::GetCameraIDFromGuid(unsigned int guid)
{
    const Simp_ClientEntity_Player *player = Simp_ClientEntity_Player::FindEntity(guid);
    if (player && player->GetGameCamera()) return player->GetGameCamera()->GetCameraIndex();
    return 0;
}
// Turning fades off clears every camera's fade.
void Simp_Game_Core::SetFadeAvailable(bool available)
{
    if (!available) {
        for (unsigned int camera = 0; camera < Asura_Camera::GetNumberOfCameras(); ++camera) {
            s_abFadingOut[camera] = false;
            s_afFadeTime[camera] = 0.0f;
        }
    }
    s_bFadeAvailable = available;
}
// Draws each camera's fade as a black overlay over its half (or all) of the screen.
void Simp_Game_Core::RenderFade()
{
    bool widescreen = Asura_Render::s_bRenderForWidescreen;
    Asura_Render::SetRenderForWidescreen(false);
    Asura_Render::Platform_AllowFullScreenRendering();
    unsigned int camera;
    for (camera = 0; camera < GetCoreNumberOfPlayers(); ++camera) {
        Asura_Render::Overlay.Colour = (unsigned int)RoundCoreFadeAlpha(255.0f * s_afFade[camera]) << 24;
        Asura_Render::Overlay.TranslucencyMode = ASURA_TRANSLUCENCY_NORMAL;
        Asura_Render::Overlay.TextureIndex = -1;
        float width = (float)Asura_Viewport::Width;
        float height = (float)Asura_Viewport::Height;
        if (GetCoreNumberOfPlayers() == 2)
            Asura_Render::Overlay.SetRectXY(camera == 0 ? 0.0f : width / 2.0f,
                0.0f, width / 2.0f, height);
        else Asura_Render::Overlay.SetRectXY(0.0f, 0.0f, width, height);
        Asura_Render::Overlay.Render(true);
    }
    Asura_Render::Platform_FlushDisplay();
    Asura_Render::SetRenderForWidescreen(widescreen);
}
bool Simp_Game_Core::IsInitialising() { return g_bIsInitialising; }
bool Simp_Game_Core::IsLoadingCheckpointData() { return g_bIsLoadingCheckpointData; }
void Simp_Game_Core::SetLoadingCheckpointData(bool loading) { g_bIsLoadingCheckpointData = loading; }

#include "Asura_Message.h"
#include "Asura_Network.h"
typedef char CoreMessageSize[sizeof(Asura_Message) == 32 ? 1 : -1];
typedef char CoreDisconnectPayloadSize[sizeof(Asura_MsgData_PlayerDisconnected) == 8 ? 1 : -1];
#include "Simp_ServerEntity_InteractionTrigger.h"
static void ProcessPlayerChange();
inline bool Simp_Game_Core::IsCheckpointSaveRequested() { return s_bRequestCheckpointSave; }
inline bool Simp_Game_Core::IsCheckpointLoadRequested() { return s_bRequestCheckpointLoad; }
inline bool Simp_Game_Core::IsDeathFailRequested() { return s_bRequestDeathFail; }
inline float Simp_Game_Core::GetLevelTimer() { return s_fLevelTimer; }
#include "Simp_CoreCombinedUpdateViews.h"
// NOTE: inlining is off for Update, which calls even the small accessors.
#pragma dont_inline on
#include "Simp_Game_Core.h"
#include "Simp_CoreCombinedUpdateViews.h"
#include "Simp_Entity_Classification.h"

static bool g_bDoRenderableAnalysis;
extern bool g_bIsLoadingCheckpointData;

void Simp_Game_Core::Update()
{
    Simp_Menus::ApplyAudioVolumes();
    if (g_bDoRenderableAnalysis) {
        g_bDoRenderableAnalysis = false;
        int engineCounts[77];
        int gameCounts[39];
        for (unsigned int i = 0; i < 77; ++i) engineCounts[i] = 0;
        for (unsigned int i = 0; i < 39; ++i) gameCounts[i] = 0;
        Asura_Classified_List_It<Asura_Entity_Renderable> it(Asura_Entity_Renderable::GetRenderableList());
        while (!it.Done()) {
            Asura_Entity_Renderable *entity = it.GetCurrent();
            it.Next();
            if (!entity->IsDestroyed()) {
                if (entity->GetClassification() < 77)
                    ++engineCounts[entity->GetClassification()];
                else if (entity->GetClassification() >= SIMP_ENTITYCLASS_ACTOR && entity->GetClassification() <= SIMP_ENTITYCLASS_BARTRING)
                    ++gameCounts[entity->GetClassification() - SIMP_ENTITYCLASS_ACTOR];
            }
        }
        for (unsigned int i = 0; i < 77; ++i)
            if (engineCounts[(unsigned short)i]) Asura_Network::GetEntityClassificationDesc((unsigned short)i);
        for (unsigned int i = 0; i < 39; ++i) {
            unsigned short classification = i + SIMP_ENTITYCLASS_ACTOR;
            if (gameCounts[(unsigned short)i]) Asura_Network::GetEntityClassificationDesc(classification);
        }
    }
    UpdateLevelTimer();
    if (IsCheckpointSaveRequested()) {
        s_bRequestCheckpointSave = false;
        Simp_LoadAndSave::DoSave(true, true, true);
    }
    if (IsCheckpointLoadRequested() && !Simp_Menus::IsPauseMenuOn()) {
        if (!Simp_Settings::IsWiiMoment() && !Asura_GUIMenu_System::IsMenuPageHashActive(0x433ab237)) {
            SetFadeAvailable(false);
            Asura_GUIMenu_System::OpenMenuPage(0x433ab237, true, true);
            s_bRequestCheckpointLoad = false;
        } else if (Simp_Settings::IsWiiMoment()) {
            s_bRequestCheckpointLoad = false;
            bool checkpoint = !Simp_Settings::IsWiiMoment();
            g_bIsLoadingCheckpointData = true;
            Simp_LoadAndSave::DoLoad(checkpoint);
            Simp_Player_HUD::NotifyHUDOfCheckpointLoaded(true);
            g_bIsLoadingCheckpointData = false;
        }
    }
    if (IsDeathFailRequested()) {
        s_fDeathFailTimer += Asura_Timers::GetGameTimeSlice();
        if (s_fDeathFailTimer > 1.0f) RequestCheckpointLoad();
    }
    if (s_bRequestRestart) {
        s_bRequestRestart = false;
        Simp_Score_System::RequestRestart();
        g_bIsLoadingCheckpointData = true;
        Simp_LoadAndSave::DoLoad(false);
        g_bIsLoadingCheckpointData = false;
    }
    if (g_ePendingPlayerChange) ProcessPlayerChange();
    if (IsPaused()) Asura_Timers::SetGameTimeScale(0.0f);
    else if (Asura_Timers::GetGameTimeScale() <= 0.0f) Asura_Timers::SetGameTimeScale(1.0f);
    Asura_Input::Update();
    Asura_ControlManager::Update();
    Asura_Network::Update();
    Asura_Rumble_System::Update();
    Simp_Rumble_System::Update();
    if (Asura_Render::GetCutsceneHasCameraControl()) {
        if (!s_bRumblesStoppedForCutscene) {
            Asura_Rumble_System::StopAllRumbling();
            s_bRumblesStoppedForCutscene = true;
        }
        for (Asura_Hashed_List_ConstIt<Simp_Player> it(Simp_Player::GetList()); !it.Done(); it.Next(true)) {
            if (it.GetCurrent()->IsMappingActive(Simp_Player::MAPPING_MENU_OK) &&
                Asura_Cutscene_System::CheckAndRequestSkipCutscenes(1.0f)) {
                Asura_ControlManager::ResetAllControlMapValues();
                Asura_Dialogue_System::StopAll();
            }
        }
    } else if (s_bRumblesStoppedForCutscene) s_bRumblesStoppedForCutscene = false;
    if (Asura_Timers::GetGameTimeScale() > 0.0f) Asura_Cutscene_System::Update();
    Asura_Entity_System::Update();
    Simp_ServerEntity_Player::UpdatePlayerSwitch();
    Axon_System::Update();
    Asura_SpecialFX_System::Update();
    Asura_Physics_System::Update();
    Simp_PlayerProfileLoadAndSave::Update();
    Asura_GUIMenu_System::Update();
    Simp_HUD::Update();
    Simp_HUD_System::Update();
    for (unsigned int camera = 0; camera < 2; ++camera) {
        if (s_abFadingOut[camera]) {
            if (s_afFade[camera] < 1.0f)
                s_afFade[camera] = Asura_Maths::Min(1.0f,
                    s_afFade[camera] + Asura_Timers::GetGameTimeSlice() / Asura_Maths::Max(0.0001f, s_afFadeTime[camera]));
        } else if (s_afFade[camera] > 0.0f)
            s_afFade[camera] = Asura_Maths::Max(0.0f,
                s_afFade[camera] - Asura_Timers::GetGameTimeSlice() / Asura_Maths::Max(0.0001f, s_afFadeTime[camera]));
    }
    if (!Simp_Player::GetList()->IsEmpty()) {
        Asura_Network::BeginClientToServerUpdates();
        {
            for (Asura_Hashed_List_It<Simp_Player> it(Simp_Player::GetList(), true); !it.Done(); it.Next(true))
                it.GetCurrent()->Update();
        }
        Asura_Network::EndClientToServerUpdates();
    }
    if ((s_bRequestWin || s_bRequestFail) && Simp_Settings::IsWiiMoment()) {
        if (Simp_Score_System::RequestWinFail(s_bRequestWin)) Simp_Menus::OpenWiiMomentGameOverMenu();
        else Simp_Menus::OpenWiiMomentNextPlayerMenu();
        s_bRequestWin = false;
        s_bRequestFail = false;
        s_bRequestPause = false;
        if (Simp_Menus::IsPauseMenuOn()) Simp_Menus::ShutdownPauseMenu();
    }
    if (!Simp_Menus::IsPauseMenuOn()) {
        if (s_bRequestWin && !Simp_Settings::IsWiiMoment() && !s_bIsLevelWon && !s_bIsLevelFailed) {
            const Asura_Sound_Event *event = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xf2fd8270, false);   // "hud_newspaper_spin"
            if (event) Asura_Sound_Event_System::PlayEvent(event, 0, 0, 1.0f);
            s_bIsLevelWon = true;
            Simp_PlayerProfile *profile = Simp_Settings::GetPlayerProfile(0);
            if (profile->GetLevelActualTime() == 0.0f) profile->SetLevelActualTime(GetLevelTimer());
            Simp_Menus::OpenEpisodeCompleteMenu();
        }
        if (s_bRequestFail && !Simp_Settings::IsWiiMoment() && !s_bIsLevelWon && !s_bIsLevelFailed) {
            const Asura_Sound_Event *event = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xf2fd8270, false);   // "hud_newspaper_spin"
            if (event) Asura_Sound_Event_System::PlayEvent(event, 0, 0, 1.0f);
            s_bIsLevelFailed = true;
            RequestCheckpointLoad();
        }
        s_bRequestWin = false;
        s_bRequestFail = false;
    }
    if (!Simp_Menus::IsPauseMenuOpen()) {
        s_bRequestPause = false;
        bool allowPause = true;
        if (Simp_Menus::IsWiiMomentMenuOpen()) allowPause = false;
        for (unsigned int camera = 0; camera < 2; ++camera)
            if (!FadeFinished(camera)) allowPause = false;
        if (IsDeathFailRequested()) allowPause = false;
        if (allowPause) {
            for (Asura_Hashed_List_ConstIt<Simp_Player> it(Simp_Player::GetList()); !it.Done(); it.Next(true)) {
                const Simp_Player *player = it.GetCurrent();
                if ((player->GetControlData()->m_uControlFlags >> 5) & 1) {
                    RequestPause(player->GetLocalPlayerIndex());
                    Simp_ServerEntity_InteractionTrigger::ClientTrigger(SIMP_INTERACTION_GAME_PAUSE);
                }
            }
        }
    }
    s_bRequestObjectives = false;
    if (!IsDeathFailRequested()) {
        for (Asura_Hashed_List_ConstIt<Simp_Player> it(Simp_Player::GetList()); !it.Done(); it.Next(true)) {
            const Simp_Player *player = it.GetCurrent();
            if (player->GetControlData()->m_uExtraControlFlags >> 31) RequestObjectives(player->GetLocalPlayerIndex());
        }
    }
    Asura_CommandConsole::Update();
    Simp_DebugInfo_System::Update();
    Asura_Network::EndOfFrameUpdate();
    Render();
    {
        for (Asura_Hashed_List_ConstIt<Simp_ClientEntity_Player> it(Simp_ClientEntity_Player::GetList()); !it.Done(); it.Next(true)) {
            const Simp_ClientEntity_Player *player = it.GetCurrent();
            Simp_GameCamera *camera = player->GetGameCamera();
            if (player->IsActive() && (camera->IsStaticCameraActive() || camera->IsFixedCameraActive())) {
                Simp_CameraMode *mode = camera->GetCameraMode();
                if (mode) {
                    const Simp_ClientEntity_CameraVolume *volume = Simp_ClientEntity_CameraVolume::FindEntity(mode->GetCameraVolumeGuid());
                    if (volume) {
                        Simp_CameraVolumeData data(volume->GetProperty());
                        Simp_CameraVolumeData::ChunkData_Shared shared = data.GetProperties_Shared();
                        if (shared.m_uFlags & 0x100) Asura_Sound_System::SetUseAutomaticSoundCentre(false);
                    }
                }
            }
        }
    }
    if (!Asura_Sound_System::GetUseAutomaticSoundCentre()) {
        int soundCentre = 0;
        for (int cameraIndex = 0; cameraIndex < Asura_Camera::GetNumberOfCameras(); ++cameraIndex) {
            Asura_Camera::SetCameraIndex(cameraIndex);
            if (Asura_Camera::IsCameraActive()) {
                {
                    for (Asura_Hashed_List_ConstIt<Simp_ClientEntity_Player> it(Simp_ClientEntity_Player::GetList()); !it.Done(); it.Next(true)) {
                        const Simp_ClientEntity_Player *player = it.GetCurrent();
                        if (player->IsActive()) {
                            Simp_GameCamera *camera = player->GetGameCamera();
                            if (cameraIndex == camera->GetCameraIndex()) {
                                Simp_CameraMode *mode = camera->GetCameraMode();
                                if (mode) {
                                    const Simp_ClientEntity_CameraVolume *volume = Simp_ClientEntity_CameraVolume::FindEntity(mode->GetCameraVolumeGuid());
                                    if (volume) {
                                        Simp_CameraVolumeData data(volume->GetProperty());
                                        Asura_Matrix_3x3 orientation(Asura_Camera::GetOrientation());
                                        Asura_Vector_3 forward(&orientation.Element[2][0]);
                                        Asura_Vector_3 right = forward ^ Asura_Vector_3(0.0f, 1.0f, 0.0f);
                                        Asura_Matrix_3x3 soundOrientation(right.GetX(), right.GetY(), right.GetZ(),
                                            0.0f, 1.0f, 0.0f, forward.GetX(), forward.GetY(), forward.GetZ());
                                        if (data.IsOverridingSoundPosition()) {
                                            Asura_Sound_System::SetSoundCentre(soundCentre, player->GetPlayerPosition(), soundOrientation);
                                            break;
                                        }
                                        if (player->GetCharacterType() == 3) {
                                            const Simp_ClientEntity_Lisa *lisa = static_cast<const Simp_ClientEntity_Lisa *>(player);
                                            if (lisa && lisa->IsUsingHOB()) break;
                                        }
                                        Asura_Sound_System::SetSoundCentre(soundCentre, Asura_Camera::GetPosition(), soundOrientation);
                                        break;
                                    }
                                }
                            }
                        }
                    }
                }
                ++soundCentre;
            }
        }
    }
    Asura_Sound_System::Update();
    if (!Asura_Sound_System::GetUseAutomaticSoundCentre()) Asura_Sound_System::SetUseAutomaticSoundCentre(true);
}
#include "Asura_Guid.h"
#pragma dont_inline off
// NOTE: the copy ctor is written out and defined after Update (its first user), which is where the original has it.
inline Simp_CameraVolumeData::Simp_CameraVolumeData(const Simp_CameraVolumeData &other)
    : m_xShared(other.m_xShared), m_xFixedAngle(other.m_xFixedAngle),
      m_xStaticCam(other.m_xStaticCam), m_xRailCam(other.m_xRailCam)
{
    m_auInterpolateFromGuid[0] = other.m_auInterpolateFromGuid[0];
    m_auInterpolateFromGuid[1] = other.m_auInterpolateFromGuid[1];
    m_auInterpolateFromGuid[2] = other.m_auInterpolateFromGuid[2];
    m_auInterpolateFromGuid[3] = other.m_auInterpolateFromGuid[3];
}
static inline void DeleteCorePlayers()
{
    for (Asura_Hashed_List_It<Simp_Player> it(&Simp_Player::s_xList);
         !it.Done(); it.Next()) delete it.GetCurrent();
}
void Simp_Game_Core::Shutdown()
{
    DeleteCorePlayers();
    Simp_Score_System::Shutdown();
    Simp_Dialogue_Manager::Shutdown();
    // NOTE: the pause flag is cleared directly.
    Asura_Rumble_System::s_bPaused = false;
    Asura_Rumble_System::Shutdown();
    Simp_HUD::StopHUD();
    Simp_HUD_System::Shutdown();
    Asura_GUIMenu_System::DestroyAllMenuPages();
    Platform_Shutdown();
}
static inline void ResetCoreRenderTextures()
{
    for (int texture = 0; texture < 4; ++texture)
        Asura_Render::CurrentStates.SetTextureIndex(texture, -1);
}
void Simp_Game_Core::Render()
{
    if (Asura_Render::s_bCutsceneHasCameraControl) {
        Asura_Camera::SetNumberOfCameras(1);
        Asura_Camera::SetCameraIndex(0);
        Asura_Camera::SetViewingArea(1.0f, 1.0f, 0.0f, 0.0f);
        Asura_Camera::SetEntityToIgnore(0);
        for (unsigned int camera = 0; camera < GetCoreNumberOfPlayers(); ++camera) {
            if (s_afFade[camera] > 0.0f) {
                FadeIn(camera, 0.0f);
            }
        }
        Asura_Module_System::Update(0, 0);
    } else if (Simp_ClientEntity_Player::GetChatCamHasCameraControl()) {
        Asura_Camera::SetNumberOfCameras(GetCoreNumberOfPlayers());
        int fullscreenCamera = -1;
        for (Asura_Hashed_List_It<Simp_ClientEntity_Player> it(&Simp_ClientEntity_Player::s_xList);
             !it.Done(); it.Next()) {
            Simp_ClientEntity_Player *player = it.GetCurrent();
            if (player && player->IsActive()) {
                player->UpdateCamera();
                Asura_Module_System::Update(0, 0);
                if (player->IsFullscreenChatCamActive()) {
                    Simp_GameCamera *camera = player->GetGameCamera();
                    if (camera && fullscreenCamera) fullscreenCamera = camera->GetCameraIndex();
                }
            }
        }
        if (fullscreenCamera == -1) fullscreenCamera = 0;
        Asura_Camera::SetCameraIndex(fullscreenCamera);
        if (Simp_ClientEntity_Player::GetChatCamHasCameraControl())
            Asura_Camera::SetNumberOfCameras(1);
    } else {
        Asura_Camera::SetNumberOfCameras(GetCoreNumberOfPlayers());
        for (Asura_Hashed_List_It<Simp_ClientEntity_Player> it(&Simp_ClientEntity_Player::s_xList);
             !it.Done(); it.Next()) {
            Simp_ClientEntity_Player *player = it.GetCurrent();
            if (player->IsActive()) {
                player->UpdateCamera();
                Asura_Module_System::Update(0, 0);
                if (GetCoreNumberOfPlayers() == 1) break;
            }
        }
    }
    Asura_Environment_System::Update();
    Asura_Render::BeginFrame();
    ResetCoreRenderTextures();
    Asura_Render::CurrentStates.SetWireFrameMode(false);
    Asura_Render::CurrentStates.SetDitheringMode(true);
    Asura_Render::CurrentStates.SetZBufferEnabled(true);
    Asura_Render::CurrentStates.SetZBufferCompareMode(ASURA_ZBUFFERCMP_LESSEQUAL);
    Asura_Render::CurrentStates.SetZBufferWriteEnabled(true);
    Asura_Render::CurrentStates.SetAlphaBlending(false);
    Asura_Render::CurrentStates.SetTranslucencyMode(ASURA_TRANSLUCENCY_OFF);
    Asura_Render::CurrentStates.SetTextureOpMode(ASURA_TEXTUREOP_SINGLE_PASS);
    Asura_Render::CurrentStates.SetAlphaTest(true);
    Asura_Render::CurrentStates.SetDynamicLights(false);
    Asura_Render::CurrentStates.SetCullMode(ASURA_CULLMODE_NONE);
    Asura_Render::CurrentStates.m_iAlphaTestRef = 10;
    Simp_SortedRender::BeginFrame();
    Simp_SpecialFX::BeginGeometryLineRendering();
    Asura_Module_System::Render();
    Asura_SpecialFX_System::RenderDecals();
    Simp_SortedRender::RenderEntities();
    Asura_SpecialFX_System::RenderProjectEffects();
    Simp_SortedRender::RenderTranslucentEntitiesEarly();
    Simp_SpecialFX::RenderLines();
    Simp_SortedRender::RenderTranslucentEntitiesLate();
    for (Asura_Hashed_List_It<Simp_Player> it(&Simp_Player::s_xList);
         !it.Done(); it.Next()) it.GetCurrent()->Render();
    Asura_SpecialFX_System::Render();
    Asura_SpecialFX_System::Render2DEffects();
    Simp_HUD::Render();
    Simp_HUD_System::Render();
    Simp_Score_System::Render();
    Asura_GUIMenu_System::Render();
    Simp_Menus::Credits_Render();
    Asura_CommandConsole::Render();
    Simp_SortedRender::EndFrame();
    Asura_Render::EndFrame();
}
void Simp_Game_Core::RequestPause(unsigned int player)
{
    if (!Asura_GUIMenu_System::GetMenuPageByID(0xde1052e6U)) {   // "WII_StartScreen"
        s_bRequestPause = true;
        s_uDevPauseItem = 0;
        s_uDevPausePlayerIdx = player;
        if (!Asura_GUIMenu_System::IsMenuPageHashActive(0xd95f2efdU))   // "Episode_Complete"
            Simp_Menus::BeginPauseSequence(s_uDevPausePlayerIdx);
    }
}
void Simp_Game_Core::RequestObjectives(unsigned int player)
{
    s_bRequestObjectives = true;
    Simp_Menus::UpdateMoHMapAvailable();
    Simp_Menus::OpenObjectivesMenu(player);
}
bool Simp_Game_Core::IsPaused()
{
    return Asura_GUIMenu_System::ShouldPause() || s_bRequestFail || s_bRequestWin
        || s_bRequestPause || s_bRequestInterrupt || s_bRequestObjectives;
}
bool Simp_Game_Core::SaveToBlock(Asura_ProtoSaveBlock *pxBlock)
{
    pxBlock->Clear(true);
    return Asura_LoadAndSave::SaveToBuffer(*pxBlock);
}
// Creates the local players, numbered from guid 1000.
static inline void CreateCoreLocalPlayers(unsigned int count)
{
    unsigned int index;
    for (index = 0; index < count; ++index) {
        Simp_Player *player = new Simp_Player(index + 1000);
        player->SetLocalPlayerIndex(index);
        player->SendPlayerConnectedMsg();
    }
}
// Loads a saved game from a block. Resets decals, sound, cameras and players, then loads and recreates the local
// players.
bool Simp_Game_Core::LoadFromBlock(const Asura_ProtoSaveBlock *pxBlock)
{
    if (pxBlock->m_uSpaceUsed <= 24) return false;
    Asura_Decal_System::Reset();
    Asura_Sound_System::PauseAllSystems(true);
    Asura_Sound_System::UnpauseAllSystems();
    ResetCoreCameras();
    DeleteCorePlayers();
    unsigned int count;
    bool bSuccess = Asura_LoadAndSave::LoadFromBuffer(*pxBlock, true);
    count = Simp_Settings::s_uNumberOfLocalPlayers;
    CreateCoreLocalPlayers(count);
    if (count == 1) {
        Simp_ServerEntity_Player *player = Simp_ServerEntity_Player::FindPlayerControlledBy(1001);
        if (player) player->SetUnderHumanControl(999, 0, false);
    }
    s_bIsLevelFailed = false;
    s_bIsLevelWon = false;
    Asura_Entity_System::PostLoadInitialise();
    Axon_System::PostLoadInitialise();
    Asura_Rumble_System::StopAllRumbling();
    return bSuccess;
}
bool Simp_Game_Core::IsForcingEnableControls() { return g_bForceEnableControls; }
void Simp_Game_Core::ResetForceEnableControls() { g_bForceEnableControls = false; }
void Simp_Game_Core::UpdateLevelTimer() { s_fLevelTimer += Asura_Timers::GetGameTimeSlice(); }
void Simp_Game_Core::IncrementDeaths()
{
    ++s_uNumDeaths;
    if (Simp_Settings::s_eGameType == SIMP_GAMETYPE_CHALLENGE_NODEATH) s_bRequestFail = true;
}
void Simp_Game_Core::RequestDropIn() { g_ePendingPlayerChange = PENDINGPLAYERCHANGE_DROPIN; }
void Simp_Game_Core::RequestDropOut() { g_ePendingPlayerChange = PENDINGPLAYERCHANGE_DROPOUT; }
static void ProcessPlayerChange()
{
    if (g_ePendingPlayerChange == PENDINGPLAYERCHANGE_DROPIN) {
        if (Simp_Game_Core::CanPlayer2DropIn()) {
            Simp_Player *player = new Simp_Player(1001);
            player->SetLocalPlayerIndex(1);
            player->SendPlayerConnectedMsg();
            Simp_Settings::SetNumberOfLocalPlayers(2);
            Simp_ServerEntity_InteractionTrigger::Trigger(SIMP_INTERACTION_GAME_SWITCHTOCOOP);
        }
    } else if (Simp_Game_Core::CanPlayer2DropOut()) {
        Simp_Player *player = Simp_Player::FindEntity(1001);
        Asura_Message *message = Asura_Network::CreateMessage(ASURA_MSG_PLAYERDISCONNECTED, 8, 0, 0);
        if (message) {
            Asura_MsgData_PlayerDisconnected *data = (Asura_MsgData_PlayerDisconnected *)message->m_pData;
            data->PlayerGuid = player->Guid;
            data->m_eReason = ASURA_NDR_UNKNOWN;
            message->To = ASURA_GUID_SERVER;
            message->m_uFlags |= 0x80000000U;
            Asura_Network::Send(message, true, true);
        }
        delete player;
        Simp_Settings::SetNumberOfLocalPlayers(1);
        Simp_ServerEntity_InteractionTrigger::Trigger(SIMP_INTERACTION_GAME_SWITCHTOSINGLE);
    }
    g_ePendingPlayerChange = PENDINGPLAYERCHANGE_NONE;
}
bool Simp_Game_Core::CanPlayer2DropOut()
{
    if ((unsigned int)(Simp_Settings::s_eGameType - SIMP_GAMETYPE_WIIMOMENT_SUPERFOOD) <=
        SIMP_GAMETYPE_WIIMOMENT_HOMERBOWLING - SIMP_GAMETYPE_WIIMOMENT_SUPERFOOD) return false;
    if (Simp_Settings::s_uNumberOfLocalPlayers < 2) return false;
    if (s_bRequestDeathFail) return false;
    for (Asura_Hashed_List_ConstIt<Simp_ClientEntity_Player> it(&Simp_ClientEntity_Player::s_xList);
         !it.Done(); it.Next()) {
        if (it.GetCurrent()->GetCharacterType() != 6 &&
            it.GetCurrent()->GetOwnerGuid() == 1001 && it.GetCurrent()->CanSwitch())
            return true;
    }
    return false;
}
bool Simp_Game_Core::CanPlayer2DropIn()
{
    if (Simp_ServerEntity_Player::s_ePlayerSwitchState) return false;
    if (Simp_Settings::s_uNumberOfLocalPlayers > 1) return false;
    if (s_bRequestDeathFail) return false;
    for (Asura_Hashed_List_ConstIt<Simp_ServerActor_NPC> it(&Simp_ServerActor_NPC::s_xBuddies);
         !it.Done(); it.Next()) {
        if (it.GetCurrent()->IsActive() && it.GetCurrent()->CanSwitch())
            return true;
    }
    return false;
}
void Simp_Game_Core::RequestCheckpointLoad()
{
    s_bRequestCheckpointLoad = true;
    s_bRequestDeathFail = false;
    s_fDeathFailTimer = 0.0f;
}
void Simp_Game_Core::RequestDeathFail()
{
    if (s_bRequestDeathFail) return;
    s_bRequestDeathFail = true;
    s_fDeathFailTimer = 0.0f;
    SetFadeAvailable(false);
}
void Simp_Game_Core::ShutdownLoadingThread()
{
    if (g_pxLoadingEvent) {
        g_bLoadingThreadRunning = false;
        g_pxLoadingEvent->SetSignal();
        if (g_pxLoadingEvent) delete g_pxLoadingEvent;
        g_pxLoadingEvent = 0;
    }
}

// Loading thread. Waits for a level load, then loads buttons, level, HUD and menus (+ Wii moment and credits
// menus when needed) and marks the load finished.
static void ThreadFunc(const void *)
{
    char levelFile[256];
    levelFile[0] = 0;
    do {
        if (g_pxLoadingEvent) {
            g_pxLoadingEvent->WaitForSignal();
            if (!g_bLoadingThreadRunning) return;
            g_pxLoadingEvent->ClearSignal();
        }
        LoadAsuraFile("graphics\\buttons.asrBE");
        Simp_SpecialCharSystem::SetupTileHandles();
        if (g_szLevelToLoad) Asura_ChunkLoading_System::LoadAsuraFile(g_szLevelToLoad);
        Simp_HUD_System::Initialise();
        Simp_HUD_System::BeginLevel();
        Simp_Menus::LoadBackgroundLayouts();
        Simp_Menus::LoadPauseMenu();
        Simp_Menus::LoadEpisodeCompleteMenus();
        if (Simp_Settings::IsWiiMoment()) Simp_Menus::LoadWiiMomentMenus();
        Asura_PrintfToBfr(levelFile, "%s", 255, true, g_szLevelToLoad);
        Asura_StringUtil::MakeLowercase(levelFile);
        if (Asura_StringUtil::Contains(levelFile, "frontend") == true ||
            Asura_StringUtil::Contains(levelFile, "mtpc") == true)
            Simp_Menus::LoadCreditsMenus();
        Simp_Menus::Platform_LoadMenusOnLevelLoad();
        g_bLoadFinished = true;
    } while (g_bLoadingThreadRunning);
}
