// Memory manager start-up object. Its ctor runs the platform memory initialisation once and registers the platform
// shutdown with atexit; every file's Asura_MMS_InitialiserObject calls it at start-up.
#include "Asura_MemoryManagement_System.h"
#include "MSL_stdlib.h"

// NOTE: this file's own object is never used, so the build drops it.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_MemoryManagement_System::Asura_MemoryManagement_System()
{
    static bool bOnce = true;

    if (!bOnce)
        return;

    bOnce = false;
    Platform_Initialise();
    atexit(Platform_Shutdown);
}
