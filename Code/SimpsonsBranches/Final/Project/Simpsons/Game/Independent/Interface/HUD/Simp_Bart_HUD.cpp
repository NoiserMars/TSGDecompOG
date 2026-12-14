// Bart's HUD. Health/power from the player HUD; adds slingshot (catapult) and glide levels, visible ammo type and
// count, grapple prompt (+ sound) near a hook. Console vars registered at reset; HUD file loaded on request.
// Bart Wings Wii moment: parachutes and Bart on a height scale, plus an arrow to the next ring cloud when it's off
// screen. Tracks Bart's collectibles (Krusty Coupons) per level and shows the collected count for a while.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
// NOTE: defined before the HUD tables of Simp_Platform_HUD_IDs.h are included, so it gets constructed first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Simp_Platform_HUD_IDs.h"
#include "Simp_Bart_HUD.h"
#include "Simp_PlayerUpgrades.h"
#include "Simp_PlayerProfile.h"
#include "Simp_Settings.h"
#include "Simp_ClientEntity_Bart.h"
#include "Simp_ClientEntity_BartRing.h"
#include "Simp_ServerActor_Parachute.h"
#include "Asura_Attractor_EntityViews.h"
#include "Asura_HashedList.h"
#include "Asura_String.h"
#include "Asura_StringUtil.h"
#include "Asura_Timers.h"
#include "Asura_Camera.h"
#include "Asura_Render.h"
#include "Asura_TextureManagement.h"
#include "Asura_Vector_2.h"
#include "Asura_Vector_3.h"
#include "Asura_Sound_Event_System.h"
#include "MSL_math.h"
#include "Asura_CommandConsole.h"
#include "Asura_GUIMenu_Root.h"
#include "Asura_GUIMenu_System.h"
#include "Asura_GUIMenu_MessagePump.h"
#include "Asura_ChunkLoading_System.h"

// Bart's collectibles per level: level name and collectible IDs (-1 = none). The last five records are unused.
Simp_CollectibleTracking Simp_Bart_HUD::s_axCollectibles[16] =
{
    { "02_BMB",  {  1,  2,  3,  4,  5, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "03_80B",  {  6,  7,  8,  9, 10, 11, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "04_TREE", { 13, 14, 15, 16, 17, 18, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "06_CCPE", { 20, 21, 22, 23, 24, 25, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "07_DOD",  { 27, 28, 29, 30, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "08_SHAD", { 32, 33, 34, 35, 36, 37, 38, 39, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "09_DSSS", { 41, 42, 43, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "10_BARG", { 45, 46, 47, 48, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "13_MOH",  { 50, 51, 52, 53, 54, 55, 56, 57, 58, -1, -1, -1, -1, -1, -1, -1 } },
    { "15_RWC",  { 60, 61, 62, 63, 64, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "16_MTP",  { 66, 67, 68, 69, 70, 71, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "",        { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "",        { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "",        { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "",        { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
    { "",        { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } }
};

// HUD state the menu page reads through its console variables.
bool Simp_Bart_HUD::s_bHUDVisible;
bool Simp_Bart_HUD::s_bHealthActive;
bool Simp_Bart_HUD::s_bNearHook;
bool Simp_Bart_HUD::s_bWasNearHook;
bool Simp_Bart_HUD::s_bCatapultVisible = true;
unsigned int Simp_Bart_HUD::s_uCatapultLevel = 1;
unsigned int Simp_Bart_HUD::s_uGlideLevel = 1;
bool Simp_Bart_HUD::s_bBartEggAmmoVisible;
bool Simp_Bart_HUD::s_bBartGeodeAmmoVisible;
bool Simp_Bart_HUD::s_bBartPillAmmoVisible;
bool Simp_Bart_HUD::s_bBartPineconeAmmoVisible;
bool Simp_Bart_HUD::s_bBartCorkAmmoVisible;
bool Simp_Bart_HUD::s_bBartBaseballAmmoVisible;
bool Simp_Bart_HUD::s_bBartM80AmmoVisible;
bool Simp_Bart_HUD::s_bBartGoldbrickAmmoVisible;
bool Simp_Bart_HUD::s_bBartAtomAmmoVisible;
bool Simp_Bart_HUD::s_bBartCoinAmmoVisible;
bool Simp_Bart_HUD::s_bBartTunaAmmoVisible;
bool Simp_Bart_HUD::s_bBartHaloAmmoVisible;
bool Simp_Bart_HUD::s_bBartman2WasAvailable;
bool Simp_Bart_HUD::s_bSlingshot2WasAvailable;
bool Simp_Bart_HUD::s_bGrappleWasAvailable;
float Simp_Bart_HUD::s_fNextRingX = 1.0e30f;
unsigned int Simp_Bart_HUD::s_xNextRingGuid = 999;
bool Simp_Bart_HUD::s_bIsCountingUp = true;
float Simp_Bart_HUD::s_fArrowSizeCounter = 96.0f;
bool Simp_Bart_HUD::s_bCameraActive;
bool Simp_Bart_HUD::s_bInvincible;
bool Simp_Bart_HUD::s_bInvincibleFlash;
bool Simp_Bart_HUD::s_bPowerBarVisible;
bool Simp_Bart_HUD::s_bShowPlayerCollectible;
unsigned int Simp_Bart_HUD::s_uNumCollectibles;
unsigned int Simp_Bart_HUD::s_uTotalCollectibles;
float Simp_Bart_HUD::s_fCollectibleTimeout;

// The wings HUD switch, registered as WiiMoments.BartWings.RenderHUD.
static bool dbg_bRenderBartWingsHUD = true;

// Registers the console variables and, if asked, loads Bart's HUD file.
void Simp_Bart_HUD::Initialise(bool bFlag)
{
    SetupStatics();

    if (bFlag) {
        char szFilename[256];
        Asura_PrintfToBfr(szFilename, "GUIMenu\\BartHUD.guiBE", 0xffffffff, true);
        Asura_ChunkLoading_System::LoadAsuraFile(szFilename);
    }
}

// Destroys Bart's HUD menu page.
void Simp_Bart_HUD::Shutdown()
{
    Asura_GUIMenu_System::DestroyMenuPage(0xf2bf4aae, false);    // "BartHUD_Wii"
}

// Registers the HUD's console variables (removed at reset).
void Simp_Bart_HUD::SetupStatics()
{
    Asura_CommandConsole::AddVar(L"HUD.Bart.Visible", &s_bHUDVisible, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Bart.HealthActive", &s_bHealthActive, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Bart.NearHook", &s_bNearHook, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Bart.CatapultOn", &s_bCatapultVisible, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Bart.CatapultLevel", &s_uCatapultLevel, 0, 100, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Bart.GlideLevel", &s_uGlideLevel, 0, 100, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Bart.EggAmmoVisible", &s_bBartEggAmmoVisible, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Bart.GeodeAmmoVisible", &s_bBartGeodeAmmoVisible,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Bart.PillAmmoVisible", &s_bBartPillAmmoVisible,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Bart.PineconeAmmoVisible", &s_bBartPineconeAmmoVisible,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Bart.CorkAmmoVisible", &s_bBartCorkAmmoVisible,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Bart.BaseballAmmoVisible", &s_bBartBaseballAmmoVisible,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Bart.M80AmmoVisible", &s_bBartM80AmmoVisible, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Bart.GoldbrickAmmoVisible", &s_bBartGoldbrickAmmoVisible,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Bart.AtomAmmoVisible", &s_bBartAtomAmmoVisible,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Bart.CoinAmmoVisible", &s_bBartCoinAmmoVisible,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Bart.TunaAmmoVisible", &s_bBartTunaAmmoVisible,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Bart.HaloAmmoVisible", &s_bBartHaloAmmoVisible,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Bart.CameraIconActive", &s_bCameraActive, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Bart.IsInvincible", &s_bInvincible, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Bart.IsInvincibilityBlinking", &s_bInvincibleFlash,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Bart.ShowCollectibleCount", &s_bShowPlayerCollectible,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HUD.Bart.PowerBarVisible", &s_bPowerBarVisible, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"WiiMoments.BartWings.RenderHUD", &dbg_bRenderBartWingsHUD,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
}

Simp_Bart_HUD::Simp_Bart_HUD(Simp_ClientEntity_PhysicalObject *pxActor)
    : Simp_Player_HUD(pxActor)
{
    Asura_GUIMenu_System::InitMenuPageData(0xf2bf4aae, false);    // "BartHUD_Wii"
    s_bHUDVisible = false;

    m_ePlayerCollectibleType = SIMP_PU_BARTCOUPON;

    s_fNextRingX = 1.0e30f;
    s_xNextRingGuid = 999;

    s_bBartman2WasAvailable = Simp_PlayerUpgrades::m_uBartGlideLevel == 2;
    s_bSlingshot2WasAvailable = Simp_PlayerUpgrades::m_uBartSlingshotLevel == 2;
    s_bGrappleWasAvailable = Simp_PlayerUpgrades::m_xFlags.m_bGrapplePermitted;
}

Simp_Bart_HUD::~Simp_Bart_HUD()
{
    Asura_GUIMenu_System::DeInitMenuPageData(0xf2bf4aae);    // "BartHUD_Wii"
}

void Simp_Bart_HUD::Update()
{
    Simp_Player_HUD::Update();

    Simp_ClientEntity_Bart *pxBart = (Simp_ClientEntity_Bart *)m_pxActor;
    if (pxBart) {
        s_bHUDVisible = pxBart->IsActive() && !Simp_Settings::IsWiiMoment();

        s_uCatapultLevel = Simp_PlayerUpgrades::m_uBartSlingshotLevel;
        s_bCatapultVisible = s_uCatapultLevel != 0;
        if (((pxBart->m_uBartFlags >> 27) & 1) || pxBart->m_bIsInDDRMode) {
            s_bCatapultVisible = false;
        }

        s_uGlideLevel = Simp_PlayerUpgrades::m_uBartGlideLevel;
        if (!Simp_PlayerUpgrades::m_xFlags.m_bBartmanPermitted || !pxBart->CanGlide() ||
            ((pxBart->m_uBartFlags >> 27) & 1)) {
            s_uGlideLevel = 0;
        }
        pxBart->SetCanGlide(false);

        SIMP_PROJECTILE eAmmoType = pxBart->GetAmmoType();
        unsigned int uAmmoCount = pxBart->GetAmmoCount(eAmmoType);

        s_bBartEggAmmoVisible = false;
        s_bBartGeodeAmmoVisible = false;
        s_bBartPillAmmoVisible = false;
        s_bBartPineconeAmmoVisible = false;
        s_bBartCorkAmmoVisible = false;
        s_bBartBaseballAmmoVisible = false;
        s_bBartM80AmmoVisible = false;
        s_bBartGoldbrickAmmoVisible = false;
        s_bBartAtomAmmoVisible = false;
        s_bBartCoinAmmoVisible = false;
        s_bBartTunaAmmoVisible = false;
        s_bBartHaloAmmoVisible = false;

        if (!pxBart->m_bIsInDDRMode) {
            switch (eAmmoType) {
            case SIMP_PROJECTILE_EGG:
                s_bBartEggAmmoVisible = true;
                break;
            case SIMP_PROJECTILE_GEODE:
                s_bBartGeodeAmmoVisible = true;
                break;
            case SIMP_PROJECTILE_PILL:
                s_bBartPillAmmoVisible = true;
                break;
            case SIMP_PROJECTILE_PINECONE:
                s_bBartPineconeAmmoVisible = true;
                break;
            case SIMP_PROJECTILE_BASEBALL:
                s_bBartBaseballAmmoVisible = true;
                break;
            case SIMP_PROJECTILE_M80:
                s_bBartM80AmmoVisible = true;
                break;
            case SIMP_PROJECTILE_GOLDBRICK:
                s_bBartGoldbrickAmmoVisible = true;
                break;
            case SIMP_PROJECTILE_ATOM:
                s_bBartAtomAmmoVisible = true;
                break;
            case SIMP_PROJECTILE_TUNATIN:
                s_bBartTunaAmmoVisible = true;
                break;
            case SIMP_PROJECTILE_HALO:
                s_bBartHaloAmmoVisible = true;
                break;
            case SIMP_PROJECTILE_ARCADEBULLET:
                s_bBartCoinAmmoVisible = true;
                break;
            default:
                uAmmoCount = 0;
                break;
            }
        }

        if (uAmmoCount) {
            Asura_GUIMenu_MessagePump::PostMessage(0x8e63a2a8, 0xffffffff, 0x10001,
                                                   Asura_GUIMenu_Root::ASURA_GUIMENU_TYPEID_WIDGET_NUMERIC, uAmmoCount);
        }

        if (pxBart->m_uBestGrappleAttractorID && Simp_PlayerUpgrades::m_xFlags.m_bGrapplePermitted &&
            !((pxBart->m_uBartFlags >> 27) & 1)) {
            s_bNearHook = true;
            if (!s_bWasNearHook) {
                const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x9a91bfc6, false);    // "hud_grapple_hook_toggle_on"
                if (pxEvent) {
                    Asura_Sound_Event_System::PlayEvent(pxEvent, 0, 0, 1.0f);
                }
                s_bWasNearHook = true;
            }
        } else {
            s_bNearHook = false;
            s_bWasNearHook = false;
        }
    }
}

// Draws the player HUD, then the wings HUD during the Bart Wings Wii moment.
void Simp_Bart_HUD::Render()
{
    Simp_Player_HUD::Render();

    if (Simp_Settings::s_eGameType == SIMP_GAMETYPE_WIIMOMENT_BARTWINGS && dbg_bRenderBartWingsHUD) {
        Render_BartWings();
    }
}

// Screen size the wings HUD lays itself out in.
// NOTE: the integer initialisers keep these as real objects that are read at run time, as in the original.
static const float fSCREEN_WIDTH = 640;
static const float fSCREEN_HEIGHT = 480;

// The ring cloud's position, by value.
static inline Asura_Vector_3 RingPosition(const Simp_ClientEntity_BartRing *pxRing) { return pxRing->m_xPosition; }
// Finds a ring cloud by Guid (Guid taken by reference).
static inline Simp_ClientEntity_BartRing *FindNextRingRef(const unsigned int &uGuid)
{
    return FindAttractorParent(Simp_ClientEntity_BartRing::s_xList, uGuid);
}

// Wings HUD draw. Parachute and Bart icons placed by height; nearest active ring cloud, if off screen, gets an
// arrow towards it that pulses in size.
void Simp_Bart_HUD::Render_BartWings()
{
    Simp_ClientEntity_Bart *pxBart = (Simp_ClientEntity_Bart *)m_pxActor;
    if (pxBart) {
        Asura_Render::Overlay.Colour = 0xffffffff;
        Asura_Render::Overlay.TranslucencyMode = ASURA_TRANSLUCENCY_NORMAL;
        Asura_Render::Overlay.SetRectUV(0.0f, 0.0f, 1.0f, 1.0f);

        float fBART_X = fSCREEN_WIDTH - 127.0f;
        float fPARACHUTE_X = fSCREEN_WIDTH - 114.0f;
        if (Asura_Camera::s_bIsWidescreen) {
            fBART_X += 110.0f;
            fPARACHUTE_X += 110.0f;
        }

        for (Asura_Hashed_List_It<Simp_ServerActor_Parachute> xIt(&Simp_ServerActor_Parachute::s_xList); !xIt.Done();
             xIt.Next()) {
            Simp_ServerActor_Parachute *pxParachute = xIt.GetCurrent();
            if (pxParachute->m_bIsActive) {
                float fParachuteHudPosY = (2140.0f - pxParachute->m_fParachuteGroundDistance) / 6.0f;
                Asura_Render::Overlay.TextureIndex = Asura_Texture_Management::GetIndexFromHashID(0x5bd5c81c);    // "/ui/Hud/Bartwings_Para"; "/ui/Hud/Bartwings_Para.tga"
                Asura_Render::Overlay.SetRectXY(fPARACHUTE_X, fParachuteHudPosY, 64.0f, 64.0f);
                Asura_Render::Overlay.Render(true);
            }
        }

        float fBartHudPosY = (2140.0f - (900.0f + pxBart->GetPlayerPosition().x)) / 6.0f;
        Asura_Render::Overlay.TextureIndex = Asura_Texture_Management::GetIndexFromHashID(0x5bcf6afd);    // "/ui/Hud/Bartwings_Bart"; "/ui/Hud/Bartwings_Bart.tga"
        Asura_Render::Overlay.SetRectXY(fBART_X, fBartHudPosY, 64.0f, 64.0f);
        Asura_Render::Overlay.Render(true);

        if (pxBart->GetCurrentPosition()->x - s_fNextRingX <= 0.0f) {
            s_xNextRingGuid = 999;
            float fNextRingDistance = 1.0e30f;
            for (Asura_Hashed_List_It<Simp_ClientEntity_BartRing> xIt(&Simp_ClientEntity_BartRing::s_xList); !xIt.Done();
                 xIt.Next()) {
                Simp_ClientEntity_BartRing *pxRing = xIt.GetCurrent();
                if (pxRing->m_bActive) {
                    float fDistance = pxBart->GetPlayerPosition().x - RingPosition(pxRing).x;
                    if (fDistance > 0.0f && fDistance <= fNextRingDistance) {
                        fNextRingDistance = fDistance;
                        s_xNextRingGuid = pxRing->Guid;
                        s_fNextRingX = RingPosition(pxRing).x;
                    }
                }
            }
        }

        if (s_xNextRingGuid != 999) {
            Simp_ClientEntity_BartRing *pxNextRing = FindNextRingRef(s_xNextRingGuid);
            if (pxNextRing) {
                Asura_Vector_3 xScreenPosition = pxNextRing->m_xPosition;
                bool bOnScreen = false;
                Asura_Camera::ProjectWorldCoordsToScreenSpace(xScreenPosition, false);
                if (xScreenPosition.x >= 0.1f && xScreenPosition.x <= 0.9f && xScreenPosition.y >= 0.1f &&
                    xScreenPosition.y <= 0.9f) {
                    bOnScreen = true;
                }
                if (!bOnScreen) {
                    Asura_Vector_2 xArrowDirectionVector(xScreenPosition.x - 0.5f, xScreenPosition.y - 0.5f);
                    Asura_Vector_3 xCameraToRing = RingPosition(pxNextRing) - Asura_Camera::GetPosition();
                    xCameraToRing.Normalise();
                    const Asura_Matrix_3x3 &xCameraOrientation = Asura_Camera::GetOrientation();
                    Asura_Vector_3 xCameraDirection(xCameraOrientation.e13, xCameraOrientation.e23,
                                                    xCameraOrientation.e33);
                    if (xCameraToRing * xCameraDirection < 0.0f) {
                        xArrowDirectionVector *= -1.0f;
                    }
                    float fArrowDirection = atan2(xArrowDirectionVector.x, -xArrowDirectionVector.y);

                    Asura_Render::Overlay.Colour = 0xffffffff;
                    Asura_Render::Overlay.TranslucencyMode = ASURA_TRANSLUCENCY_NORMAL;
                    Asura_Render::Overlay.TextureIndex = Asura_Texture_Management::GetIndexFromHashID(0x1e17974d);    // "/ui/Hud/Bartwings_arrow"; "/ui/Hud/Bartwings_arrow.tga"

                    if (s_bIsCountingUp) {
                        if (s_fArrowSizeCounter < 128.0f) {
                            s_fArrowSizeCounter += 128.0f * Asura_Timers::GetGameTimeSlice();
                            if (s_fArrowSizeCounter >= 128.0f) {
                                s_bIsCountingUp = false;
                            }
                        }
                    } else {
                        if (s_fArrowSizeCounter > 96.0f) {
                            s_fArrowSizeCounter -= 128.0f * Asura_Timers::GetGameTimeSlice();
                            if (s_fArrowSizeCounter <= 96.0f) {
                                s_bIsCountingUp = true;
                            }
                        }
                    }

                    xArrowDirectionVector.Normalise();
                    Asura_Render::Overlay.SetRotatedRectXY(fSCREEN_WIDTH * (0.5f + 0.35f * xArrowDirectionVector.x),
                                                           fSCREEN_HEIGHT * (0.5f + 0.35f * xArrowDirectionVector.y),
                                                           s_fArrowSizeCounter, s_fArrowSizeCounter, fArrowDirection);
                    Asura_Render::Overlay.SetRectUV(0.0f, 0.0f, 1.0f, 1.0f);
                    Asura_Render::Overlay.Render(true);
                }
            }
        } else {
            s_fArrowSizeCounter = 96.0f;
            s_bIsCountingUp = true;
        }
    }
}

unsigned int Simp_Bart_HUD::GetPlayerHudMenuID() const
{
    return 0xf2bf4aae;    // "BartHUD_Wii"
}

unsigned int Simp_Bart_HUD::GetPlayerHealthBarID() const
{
    return 0xf28abee4;
}

unsigned int Simp_Bart_HUD::GetPlayerPowerBarID() const
{
    return 0x9358a5a3;
}

bool Simp_Bart_HUD::PlayerHasCollectible(unsigned int uIndex)
{
    return Simp_PlayerProfile::IsBitSet(Simp_Settings::GetPlayerProfile(0)->m_aucBart, uIndex, 80);
}

void Simp_Bart_HUD::CheckForUpgrades()
{
    if (!Simp_Player_HUD::s_bCheckpointLoaded) {
        if (s_bBartman2WasAvailable != (Simp_PlayerUpgrades::m_uBartGlideLevel == 2)) {
            DisplayPowerupInterrupt(2);
        }

        if (s_bSlingshot2WasAvailable != (Simp_PlayerUpgrades::m_uBartSlingshotLevel == 2)) {
            DisplayPowerupInterrupt(3);
        }

        if (!s_bGrappleWasAvailable && Simp_PlayerUpgrades::m_xFlags.m_bGrapplePermitted == 1) {
            DisplayPowerupInterrupt(11);
        }
    }

    s_bBartman2WasAvailable = Simp_PlayerUpgrades::m_uBartGlideLevel == 2;
    s_bSlingshot2WasAvailable = Simp_PlayerUpgrades::m_uBartSlingshotLevel == 2;
    s_bGrappleWasAvailable = Simp_PlayerUpgrades::m_xFlags.m_bGrapplePermitted;

    Simp_Player_HUD::CheckForUpgrades();
}

// Returns a collectible's bit index by level number and slot, or -1.
int Simp_Bart_HUD::GetCollectibleBitIndex(int iLevel, int iCollectible)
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
int Simp_Bart_HUD::GetCollectibleBitIndex(char *pcLevelName, int iCollectible)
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

// Shows the soft lock while the slingshot is out.
bool Simp_Bart_HUD::ShouldShowSoftLock()
{
    Simp_ClientEntity_Bart *pxBart = (Simp_ClientEntity_Bart *)m_pxActor;
    if (pxBart) {
        return pxBart->m_pxSlingshotAnimation != 0;
    }
    return false;
}

// Shows the collected count with a timeout, or hides it if nothing's been collected.
void Simp_Bart_HUD::ShowPlayerCollectible(unsigned int uNumCollectibles, unsigned int uTotalCollectibles)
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
void Simp_Bart_HUD::UpdatePlayerCollectible()
{
    if (s_bShowPlayerCollectible) {
        if (0.0f != s_fCollectibleTimeout && Asura_Timers::GetLocalScaledTime() < s_fCollectibleTimeout) {
            s_bShowPlayerCollectible = true;
            Asura_GUIMenu_MessagePump::PostMessage(0x6b53fa20, 0xffffffff, 0x10001,
                                                   Asura_GUIMenu_Root::ASURA_GUIMENU_TYPEID_WIDGET_NUMERIC,
                                                   s_uNumCollectibles);
            Asura_GUIMenu_MessagePump::PostMessage(0x7894dc3d, 0xffffffff, 0x10001,
                                                   Asura_GUIMenu_Root::ASURA_GUIMENU_TYPEID_WIDGET_NUMERIC,
                                                   s_uTotalCollectibles);
        } else {
            s_fCollectibleTimeout = 0.0f;
            s_bShowPlayerCollectible = false;
        }
    }
}

// True if the collectible is placed in any level.
bool Simp_Bart_HUD::DoesCollectibleExistInGame(int iCollectible)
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
int Simp_Bart_HUD::GetNumberOfValidCollectiblesInGame()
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
