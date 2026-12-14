// Decals. Reset and Shutdown delete the handler's decal buffer before the platform hook; the decals render system
// gates rendering.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Decal_System.h"
#include "Asura_Decal_Handler.h"
#include "Asura_Render.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_Decal_Handler Asura_Decal_System::s_xHandler;

void Asura_Decal_System::Initialise()
{
    Project_SetupTemplates();
    Platform_Initialise();
}

void Asura_Decal_System::Reset()
{
    delete s_xHandler.m_pxFirstDecalBuffer;
    s_xHandler.m_pxFirstDecalBuffer = 0;
    Platform_Reset();
}

void Asura_Decal_System::Shutdown()
{
    delete s_xHandler.m_pxFirstDecalBuffer;
    s_xHandler.m_pxFirstDecalBuffer = 0;
    Platform_Shutdown();
}

void Asura_Decal_System::Render()
{
    if (Asura_Render::s_abSystemEnabled[ASURA_RENDER_SYSTEM_DECALS])
        s_xHandler.Platform_Render();
}
