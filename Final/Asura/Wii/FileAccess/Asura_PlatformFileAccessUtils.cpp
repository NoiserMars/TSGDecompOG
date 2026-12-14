// Wii disc-error handling. While the drive reports a fatal error, no disc, wrong disc or retry: everything pauses
// (rumble, sound, an optional Bink movie's sound) and the project's error text shows in the system font (with the
// HOME button menu when available). Lasts until the drive is fine again.
#include "Asura_MemoryManagement_System.h"
#include "Asura_PlatformFileAccessUtils.h"
#include "Asura_Rumble_System.h"
#include "Asura_Sound_System.h"
#include "Asura_Wii_HomeButtonMenu.h"
#include "Asura_GX.h"
#include "Asura_Wii_ROMFont.h"
#include "Asura_Render.h"
#include "Asura_Input.h"
// The drive functions are declared from their use here.
extern "C" int DVDGetDriveStatus(void);
extern "C" void OSReport(const char *pcFormat, ...);
extern "C" void BinkSetSoundOnOff(BINK *pxBink, int iOnOff);
// The Wii disc drive states.
#define DVD_STATE_FATAL_ERROR   -1
#define DVD_STATE_END           0
#define DVD_STATE_BUSY          1
#define DVD_STATE_WAITING       2
#define DVD_STATE_COVER_CLOSED  3
#define DVD_STATE_NO_DISK       4
#define DVD_STATE_COVER_OPEN    5
#define DVD_STATE_WRONG_DISK    6
#define DVD_STATE_MOTOR_STOPPED 7
#define DVD_STATE_IGNORED       8
#define DVD_STATE_CANCELED      10
#define DVD_STATE_RETRY         11

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

bool Asura_PlatformFileAccessUtils::s_bAllowHomeButton;

// The drive state as a disc error, or -1 when the drive is usable.
static inline int GetDiscError()
{
    switch (DVDGetDriveStatus()) {
    case DVD_STATE_FATAL_ERROR:
        return ASURA_WII_DISC_ERROR_READ_ERROR;
    case DVD_STATE_NO_DISK:
        return ASURA_WII_DISC_ERROR_NO_DISC;
    case DVD_STATE_WRONG_DISK:
        return ASURA_WII_DISC_ERROR_WRONG_DISC;
    case DVD_STATE_RETRY:
        return ASURA_WII_DISC_ERROR_READ_ERROR;
    case DVD_STATE_END:
    case DVD_STATE_BUSY:
    case DVD_STATE_WAITING:
    case DVD_STATE_COVER_CLOSED:
    case DVD_STATE_COVER_OPEN:
    case DVD_STATE_MOTOR_STOPPED:
    case DVD_STATE_IGNORED:
    case 9:
    case DVD_STATE_CANCELED:
    case 12:
        return -1;
    default:
        return -1;
    }
}

// NOTE: the locals are declared together in this order, which the original build needs.
bool Asura_PlatformFileAccessUtils::CheckDiscStatus(BINK *pxBink)
{
    bool bHomeButtonMenu;
    bool bEnableScreenClear;
    int iError;
    bool bWasAllowed;
    iError = GetDiscError();
    if (iError != -1) {
        if (Asura_Rumble_System::s_bIsInitialised) {
            Asura_Rumble_System::s_bPaused = true;
            Asura_Rumble_System::Update();
        }
        Asura_Sound_System::PauseAllSystems(false);
        if (pxBink)
            BinkSetSoundOnOff(pxBink, 0);
        bHomeButtonMenu = Asura_Wii_HomeButtonMenu::s_bInitialised && Asura_GX::ReadyToDraw();
        bWasAllowed = false;
        if (bHomeButtonMenu && s_bAllowHomeButton) {
            bWasAllowed = Asura_Wii_HomeButtonMenu::IsAllowed();
            Asura_Wii_HomeButtonMenu::Allow(true);
        }
        Asura_Wii_ROMFont::SetSize(24, 0);
        Asura_GX::LockMutex();
        OSReport("Disc error detected.\n");
        bEnableScreenClear = Asura_Render::s_bEnableScreenClear;
        Asura_Render::s_bEnableScreenClear = true;
        Asura_Render::BeginFrame();
        Asura_Render::EndFrame();
        while (iError != -1 || DVDGetDriveStatus() == DVD_STATE_BUSY || Asura_Wii_HomeButtonMenu::IsActive()) {
            if (bHomeButtonMenu)
                Asura_Input::Update();
            Asura_Render::BeginFrame();
            Asura_Wii_ROMFont::RenderString(50, 175, 0, PlatformProject_GetDiscErrorString((ASURA_WII_DISC_ERROR)iError));
            if (bHomeButtonMenu)
                Asura_Wii_HomeButtonMenu::Render();
            Asura_Render::EndFrame();
            if (DVDGetDriveStatus() != DVD_STATE_BUSY)
                iError = GetDiscError();
        }
        Asura_Render::BeginFrame();
        Asura_Render::EndFrame();
        Asura_Render::BeginFrame();
        Asura_Render::EndFrame();
        Asura_Render::s_bEnableScreenClear = bEnableScreenClear;
        Asura_GX::UnlockMutex();
        OSReport("Disc error resolved.\n");
        Asura_Sound_System::UnpauseAllSystems();
        Asura_Rumble_System::s_bPaused = false;
        if (bHomeButtonMenu && s_bAllowHomeButton)
            Asura_Wii_HomeButtonMenu::Allow(bWasAllowed);
        return true;
    }
    return false;
}
