#ifndef SIMP_SPECIALFX_H
#define SIMP_SPECIALFX_H
#include "Asura_StreamValueViews.h"
class Asura_Animation;
class Asura_Module_Handler;

// Special FX: cartoon outlines around environment, hierarchies and skins, their line IDs, glow colour, palette.
// Platform_ functions are the Wii side.
class Simp_SpecialFX {
public:
    static void Initialise();
    static void Shutdown();
    static void BeginGeometryLineRendering();
    static void RenderLines();
    static void RenderEnvironment(const Asura_Module_Handler *module);
    static void RenderHierarchy(const Asura_Animation *animation, unsigned int a, unsigned int b, const Asura_Vector_3 &position, float scale);
    static void RenderSkin(const Asura_Animation *animation, unsigned int a, unsigned int b, const Asura_Vector_3 &position, float scale);
    static unsigned int GetUniqueLineIDForPFX();
    static void GenerateUniqueLineID(Asura_Animation *animation);
    static unsigned int GetLineID(const Asura_Animation *animation);
    static void CopyLineID(Asura_Animation *destination, const Asura_Animation *source);
    static void SetAnimationProjectFlag(Asura_Animation *animation, unsigned int mask, bool enabled);
    static bool GetAnimationProjectFlag(const Asura_Animation *animation, unsigned int mask);
    static void GetGlowColour(Asura_RGBA &xColour) { xColour = s_xGlowColour; }

    static void Platform_Initialise();
    static void Platform_Shutdown();
    static void Platform_BeginGeometryLineRendering();
    static void Platform_RenderLines();
    static void Platform_PostLineRender();
    static void Platform_RenderEnvironment(const Asura_Module_Handler *);
    static void Platform_RenderHierarchy(const Asura_Animation *, unsigned int, unsigned int, const Asura_Vector_3 &, float);
    static void Platform_RenderSkin(const Asura_Animation *, unsigned int, unsigned int, const Asura_Vector_3 &, float);

    static bool s_bLineRenderingEnabled;
    static unsigned int s_uDynamicIDCounter;
    static unsigned int s_uTranslucentPass;
    static Asura_RGBA s_xGlowColour;
    static unsigned int s_auPalette[256];
};
#endif
