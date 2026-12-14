// Wii environment system layer; reset, shutdown and update pass through to the GX environment.
#include "Asura_MemoryManagement_System.h"

static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Asura_Environment_System.h"
#include "Asura_GX_Environment.h"
void Asura_Environment_System::Platform_Initialise()
{
}

void Asura_Environment_System::Platform_Reset()
{
    Asura_GX_Environment::Reset();
}

void Asura_Environment_System::Platform_Shutdown()
{
    Asura_GX_Environment::Shutdown();
}

void Asura_Environment_System::Platform_Update()
{
    Asura_GX_Environment::Update();
}
