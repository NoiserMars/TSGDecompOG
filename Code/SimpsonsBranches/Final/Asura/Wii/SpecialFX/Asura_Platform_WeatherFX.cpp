// Wii weather layer. No sun glare, lens flare or horizon glare on Wii, so every platform hook is empty.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Weather_System.h"

static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// DOES_NOTHING: the Wii build has no platform weather effects.
void Asura_Weather_System::Platform_Initialise()
{
}

void Asura_Weather_System::Platform_Reset()
{
}

void Asura_Weather_System::Platform_Shutdown()
{
}

void Asura_Weather_System::Platform_RenderSunGlare()
{
}

void Asura_Weather_System::Platform_RenderLensFlare()
{
}

void Asura_Weather_System::Platform_RenderHorizonGlare()
{
}
