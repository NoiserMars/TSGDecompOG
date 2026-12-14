// Wii special effects layer. No platform work needed on Wii, so every hook is empty.
#include "Asura_MemoryManagement_System.h"

static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Asura_SpecialFX_System.h"
// DOES_NOTHING: the Wii build has no platform special effects work.
void Asura_SpecialFX_System::Platform_Initialise()
{
}

void Asura_SpecialFX_System::Platform_Update()
{
}

void Asura_SpecialFX_System::Platform_Render()
{
}

void Asura_SpecialFX_System::Platform_Reset()
{
}

void Asura_SpecialFX_System::Platform_Shutdown()
{
}
