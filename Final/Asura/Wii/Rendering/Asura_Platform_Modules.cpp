// Wii module handler layer. Rendering draws the GX environment; the other hooks are empty.
#include "Asura_MemoryManagement_System.h"

static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Asura_Module_System.h"
#include "Asura_GX_Environment.h"
void Asura_Module_Handler::Platform_BeginRender()
{
}

void Asura_Module_Handler::Platform_Render()
{
    Asura_GX_Environment::Render();
}

void Asura_Module_Handler::Platform_EndRender()
{
}

void Asura_Module_Handler::Platform_Initialise()
{
}

void Asura_Module_Handler::Platform_Shutdown()
{
}
