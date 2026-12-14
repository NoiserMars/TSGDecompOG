// Wii glow layer. No glow rendered on Wii; every hook is empty.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Glow_System.h"

static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// DOES_NOTHING: the Wii build has no platform glow pass; initialisation always succeeds.
bool Asura_Glow_System::Platform_Initialise()
{
    return true;
}

void Asura_Glow_System::Platform_Shutdown()
{
}

void Asura_Glow_System::Platform_Render(float, float, float, float)
{
}
