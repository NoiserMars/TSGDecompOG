// Weather statics. Only s_uSunFlags is used here; sun position and colours are set elsewhere.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Weather_System.h"
#include "Asura_Fog.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

unsigned int Asura_Weather_System::s_uSunFlags;
Asura_Vector_3 Asura_Weather_System::s_xSunPos;
float Asura_Weather_System::s_fSunColourR;
float Asura_Weather_System::s_fSunColourG;
float Asura_Weather_System::s_fSunColourB;
float Asura_Weather_System::s_fHorizonGlareSizeDown;
float Asura_Weather_System::s_fHorizonGlareSizeUp;

void Asura_Weather_System::Initialise()
{
    s_uSunFlags = 0;
    Asura_Fog::Reset();
    Platform_Reset();
    Asura_Fog::Initialise();
    Platform_Initialise();
}

void Asura_Weather_System::Reset()
{
    Asura_Fog::Reset();
    Platform_Reset();
}

void Asura_Weather_System::Shutdown()
{
    Platform_Shutdown();
    Asura_Fog::Shutdown();
}

void Asura_Weather_System::Update()
{
}

void Asura_Weather_System::Render()
{
    if (s_uSunFlags & 4)
        Platform_RenderHorizonGlare();
    if (s_uSunFlags & 1)
        Platform_RenderSunGlare();
    if (s_uSunFlags & 2)
        Platform_RenderLensFlare();
}
