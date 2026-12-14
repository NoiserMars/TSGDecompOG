// Wii engine core. Start-up: record the main thread, start the disc and NAND systems, install the reset / power button
// callbacks, set up the fast integer casts. Shutdown closes NAND.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Core.h"
#include "Asura_GX.h"
#include "Asura_Wii_NAND.h"
#include "Asura_WiiThreadTypes.h"
#include "RVL_OS.h"
#include "RVL_OSFastCast.h"
#include "RVL_DVD.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

static OSThread *g_pxMainThread;

// The buttons only raise flags; the main loop acts on them.
static void ResetCallback()
{
    Asura_GX::s_bResetHasBeenPressed = true;
}

static void PowerCallback()
{
    Asura_GX::s_bPowerHasBeenPressed = true;
}

void Asura_Core::PlatformInitialise()
{
    g_pxMainThread = OSGetCurrentThread();
    DVDInit();
    Asura_Wii_NAND::Initialise();
    OSSetResetCallback(ResetCallback);
    OSSetPowerCallback(PowerCallback);
    OSInitFastCast();
}

void Asura_Core::PlatformShutdown()
{
    Asura_Wii_NAND::Shutdown();
}

void Asura_Core::PlatformReset()
{
}

bool Asura_Core::Platform_IsMainThread()
{
    return g_pxMainThread == OSGetCurrentThread();
}
