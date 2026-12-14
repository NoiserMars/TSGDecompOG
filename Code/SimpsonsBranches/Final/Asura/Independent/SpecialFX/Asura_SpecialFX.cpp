// Special effects. Each of the nine members calls the effect systems in turn. The fog's platform pass only runs
// while the fog render system is enabled and fog is on.
#include "Asura_MemoryManagement_System.h"
#include "Asura_SpecialFX_System.h"
#include "Asura_Sphere.h"
#include "Asura_Shard_System.h"
#include "Asura_Decal_System.h"
#include "Asura_Corona_System.h"
#include "Asura_Skybox.h"
#include "Asura_Weather_System.h"
#include "Asura_PFX_Effect.h"
#include "Asura_PerlinNoise_System.h"
#include "Asura_Beam_System.h"
#include "Asura_FullScreenSFX_System.h"
#include "Asura_DepthOfField_System.h"
#include "Asura_TextureAnimation.h"
#include "Asura_Render.h"
#include "Asura_Fog.h"
#include "Asura_Cutscene_System.h"
#include "Asura_Dialogue_System.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

void Asura_SpecialFX_System::Initialise()
{
    Generate_Sphere();
    Asura_Shard_System::Initialise();
    Asura_Decal_System::Initialise();
    Asura_Corona_System::Initialise();
    Asura_Skybox::Initialise();
    Asura_Weather_System::Initialise();
    Asura_PFX_System::Initialise();
    Asura_PerlinNoise_System::Initialise();
    Asura_Beam_System::Initialise();
    Asura_FullScreenSFX_System::Initialise();
    Asura_DepthOfField_System::Initialise();
    Platform_Initialise();
    Project_Initialise();
}

void Asura_SpecialFX_System::Shutdown()
{
    Project_Shutdown();
    Platform_Shutdown();
    Asura_DepthOfField_System::Shutdown();
    Asura_FullScreenSFX_System::Shutdown();
    Asura_Beam_System::Shutdown();
    Asura_Weather_System::Shutdown();
    Asura_Skybox::Shutdown();
    Asura_Corona_System::Shutdown();
    Asura_Decal_System::Shutdown();
    Asura_Shard_System::Shutdown();
    Asura_PFX_System::Shutdown();
}

void Asura_SpecialFX_System::Reset()
{
    Project_Reset();
    Platform_Reset();
    Asura_DepthOfField_System::Reset();
    Asura_FullScreenSFX_System::Reset();
    Asura_Beam_System::Reset();
    Asura_Weather_System::Reset();
    Asura_Skybox::Reset();
    Asura_Corona_System::Reset();
    Asura_Decal_System::Reset();
    Asura_Shard_System::Reset();
    Asura_PFX_System::Reset();
}

void Asura_SpecialFX_System::Update()
{
    Asura_Shard_System::Update();
    Asura_Weather_System::Update();
    Asura_Beam_System::Update();
    Asura_PFX_System::Update();
    Asura_FullScreenSFX_System::Update();
    Asura_DepthOfField_System::Update();
    Asura_TextureAnimation_System::s_xHandler.Update();
    Platform_Update();
    Project_Update();
}

void Asura_SpecialFX_System::RenderDecals()
{
    Asura_Decal_System::Render();
}

void Asura_SpecialFX_System::RenderSkyboxEffects()
{
    Asura_PFX_System::Render(ASURA_PFX_RENDER_SKYBOX);
    Asura_PFX_System::RenderHeatHaze();
}

void Asura_SpecialFX_System::RenderProjectEffects()
{
    Asura_PFX_System::Render(ASURA_PFX_RENDER_PROJECT);
}

void Asura_SpecialFX_System::Render()
{
    Project_Render();
    if (Asura_Render::s_abSystemEnabled[ASURA_RENDER_SYSTEM_FOG] && Asura_Fog::s_bFogIsEnabled)
        Asura_Fog::Platform_Render();
    Asura_Shard_System::Render();
    Asura_Corona_System::Render();
    Asura_Beam_System::Render();
    Platform_Render();
    Asura_PFX_System::Render(ASURA_PFX_RENDER_NORMAL);
    Asura_PFX_System::RenderHeatHaze();
    Project_RenderLate();
    Asura_DepthOfField_System::Render();
    Asura_FullScreenSFX_System::Render_Early();
    Asura_Weather_System::Render();
    Asura_FullScreenSFX_System::Render_Late();
}

void Asura_SpecialFX_System::Render2DEffects()
{
    Asura_FullScreenSFX_System::Render2DEffects();
    if (Asura_Cutscene_System::ShouldRenderWidescreenBars())
        Asura_Cutscene_System::RenderWidescreenBars();
    Asura_Cutscene_System::TraverseCurrentCutscenes(Asura_Cutscene_System::RenderSubtitles_Callback, true);
    Asura_Dialogue_System::RenderSubtitles();
}
