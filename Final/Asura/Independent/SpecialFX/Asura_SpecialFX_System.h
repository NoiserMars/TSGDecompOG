#ifndef ASURA_SPECIALFX_SYSTEM_H
#define ASURA_SPECIALFX_SYSTEM_H

//-----------------------------------------------------------------------------
// Purpose: Special-effects system. Updates / renders decals, skybox, project and 2D effects. Platform_ members are
//          the Wii side, Project_ members the game's own.
//-----------------------------------------------------------------------------
class Asura_SpecialFX_System {
public:
    static void Initialise();
    static void Shutdown();
    static void Reset();
    static void Update();
    static void RenderDecals();
    static void RenderSkyboxEffects();
    static void RenderProjectEffects();
    static void Render();
    static void Render2DEffects();
private:
    static void Platform_Initialise();
    static void Platform_Update();
    static void Platform_Render();
    static void Platform_Reset();
    static void Platform_Shutdown();
    static void Project_Initialise();
    static void Project_Shutdown();
    static void Project_Reset();
    static void Project_Update();
    static void Project_Render();
    static void Project_RenderLate();
};

#endif
