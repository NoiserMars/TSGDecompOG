// Platform-independent render service. Per-system enable flags registered as console variables, per-frame stats
// cleared at the start of each frame, and the reflectance (sphere) map loaded by name with a default.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Render.h"
#include "Asura_StringView.h"
#include "Asura_Vector_2.h"
#include "Asura_CommandConsole.h"
#include "Asura_Texture_Management.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_Overlay_Quad Asura_Render::Overlay;
Asura_Render_States Asura_Render::CurrentStates;
bool Asura_Render::s_bCutsceneHasCameraControl;
bool Asura_Render::s_bEnableScreenClear = true;
bool Asura_Render::s_bRenderMirrored;
bool Asura_Render::s_bRenderForWidescreen;
bool Asura_Render::s_bOffsetForWidescreen;
int Asura_Render::s_aiNumberOfTrianglesRendered[11];
int Asura_Render::s_iNumTriPassesRendered;
int Asura_Render::s_iNumberOfPatchesRendered;
bool Asura_Render::s_bCurrentlyRendering;
unsigned int Asura_Render::s_uNumParticlesRendered;
unsigned int Asura_Render::s_uNumSmoothSkinsRendered;
unsigned int Asura_Render::s_uNumHierarchiesRendered;
unsigned int Asura_Render::s_uNumShapesRendered;
int Asura_Render::s_iReflectanceMapTextureIndex = -1;
Asura_String Asura_Render::s_xReflectanceMapTextureName;
Asura_Vector_2 Asura_Render::s_xSubPixelOffset(0.0f, 0.0f);
bool Asura_Render::s_abSystemEnabled[17];
const wchar_t *Asura_Render::s_aszSystemEnableDVSName[17] = {
    L"Render.Enable.Skybox",  L"Render.Enable.Env",       L"Render.Enable.Objects", L"Render.Enable.Botanicals",
    L"Render.Enable.Carpet",  L"Render.Enable.Water",     L"Render.Enable.Shadows", L"Render.Enable.Beams",
    L"Render.Enable.Decals",  L"Render.Enable.Photons",   L"Render.Enable.Projectors", L"Render.Enable.PFX",
    L"Render.Enable.Coronas", L"Render.Enable.LightShafts", L"Render.Enable.Fog",   L"Render.Enable.FSFX",
    L"Render.Enable.HUD"};

void Asura_Render::Initialise()
{
    s_bCutsceneHasCameraControl = false;
    Platform_Initialise();
    for (int i = 0; i < 17; i++) {
        s_abSystemEnabled[i] = true;
        Asura_CommandConsole::AddVar(s_aszSystemEnableDVSName[i], &s_abSystemEnabled[i],
                                     Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    }
}

void Asura_Render::EarlyShutdown()
{
    Platform_EarlyShutdown();
}

void Asura_Render::LateShutdown()
{
    Platform_LateShutdown();
}

void Asura_Render::Reset()
{
    Platform_Reset();
    s_iReflectanceMapTextureIndex = -1;
    s_xReflectanceMapTextureName.Clear();
}

void Asura_Render::BeginFrame()
{
    for (int i = 0; i < 11; i++)
        s_aiNumberOfTrianglesRendered[i] = 0;
    s_iNumTriPassesRendered = 0;
    s_iNumberOfPatchesRendered = 0;
    s_uNumParticlesRendered = 0;
    s_uNumSmoothSkinsRendered = 0;
    s_uNumHierarchiesRendered = 0;
    s_uNumShapesRendered = 0;
    s_bCurrentlyRendering = true;
    Platform_BeginFrame();
}

void Asura_Render::EndFrame()
{
    Platform_EndFrame();
    s_bCurrentlyRendering = false;
}

void Asura_Render::RenderLine(const Asura_Vector_3 &xStart, const Asura_Vector_3 &xEnd, unsigned int uColour)
{
    Platform_RenderLine(xStart, xEnd, uColour);
}

void Asura_Render::SetReflectanceMapName(const char *pszName)
{
    s_xReflectanceMapTextureName = pszName;
    const char *pcTextureName = s_xReflectanceMapTextureName.Buffer;
    bool bEmpty = pcTextureName ? *pcTextureName == 0 : true;
    if (bEmpty)
        pcTextureName = "\\specialfx\\spheremap1.bmp";
    s_iReflectanceMapTextureIndex = Asura_Texture_Management::AddTextureWithResetGroup(
        pcTextureName, Asura_Texture_Management::s_uCurResetGroup, 0);
}
