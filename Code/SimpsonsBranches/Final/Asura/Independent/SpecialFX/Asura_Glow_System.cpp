// Glow. Tint is stored as RGB fractions after a round trip through packed ARGB, so each channel is quantised to
// 1/255. The glow level is the fourth parameter; nothing renders below a level of 0.0001. Reset sets every camera
// level back to 1.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Glow_System.h"
#include "Asura_RGBA_Packing.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

float Asura_Glow_System::s_afColorParams[4] = { 0.5f, 0.5f, 0.5f, 0.605f };
float Asura_Glow_System::s_afCameraLevel[4] = { 1.0f, 1.0f, 1.0f, 1.0f };

void Asura_Glow_System::Initialise()
{
    Platform_Initialise();
}

void Asura_Glow_System::Reset()
{
    for (int i = 0; i < 4; i++)
        s_afCameraLevel[i] = 1.0f;
}

void Asura_Glow_System::Shutdown()
{
    Platform_Shutdown();
}

void Asura_Glow_System::Render()
{
    if (s_afColorParams[3] < 0.0001f)
        return;
    Platform_Render(s_afColorParams[0], s_afColorParams[1], s_afColorParams[2], s_afColorParams[3]);
}

void Asura_Glow_System::SetGlowLevel(float fLevel)
{
    s_afColorParams[3] = fLevel;
}

void Asura_Glow_System::SetGlowTint(Asura_RGBA xTint)
{
    unsigned int uColour = PackColour(xTint);
    s_afColorParams[0] = ((uColour >> 16) & 0xff) / 255.0f;
    s_afColorParams[1] = ((uColour >> 8) & 0xff) / 255.0f;
    s_afColorParams[2] = (uColour & 0xff) / 255.0f;
}
