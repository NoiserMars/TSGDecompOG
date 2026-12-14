#ifndef ASURA_RENDER_H
#define ASURA_RENDER_H

#include "Asura_RenderStates.h"     // Asura_Render_States, Asura_Overlay_Quad

class Asura_Vector_3;
class Asura_Vector_2;
class Asura_String;

// Render systems that can be switched off individually (s_abSystemEnabled). Console name for each:
// "Render.Enable.<System>".
enum ASURA_RENDER_SYSTEMS {
    ASURA_RENDER_SYSTEM_SKYBOX = 0,
    ASURA_RENDER_SYSTEM_ENV = 1,
    ASURA_RENDER_SYSTEM_OBJECTS = 2,
    ASURA_RENDER_SYSTEM_BOTANICALS = 3,
    ASURA_RENDER_SYSTEM_CARPET = 4,
    ASURA_RENDER_SYSTEM_WATER = 5,
    ASURA_RENDER_SYSTEM_SHADOWS = 6,
    ASURA_RENDER_SYSTEM_BEAMS = 7,
    ASURA_RENDER_SYSTEM_DECALS = 8,
    ASURA_RENDER_SYSTEM_PHOTONS = 9,
    ASURA_RENDER_SYSTEM_PROJECTORS = 10,
    ASURA_RENDER_SYSTEM_PFX = 11,
    ASURA_RENDER_SYSTEM_CORONAS = 12,
    ASURA_RENDER_SYSTEM_LIGHTSHAFTS = 13,
    ASURA_RENDER_SYSTEM_FOG = 14,
    ASURA_RENDER_SYSTEM_FSFX = 15,
    ASURA_RENDER_SYSTEM_HUD = 16
};

//-----------------------------------------------------------------------------
// Purpose: Render service (static class).
//-----------------------------------------------------------------------------
// Start-up / shutdown, the frame, line rendering, shared overlay quad and render states, widescreen + mirrored
// rendering, render stats, per-system enable switches.
class Asura_Render {
public:
    static void Initialise();
    static void EarlyShutdown();
    static void LateShutdown();
    static void Reset();
    static void BeginFrame();
    static void EndFrame();
    static void RenderLine(const Asura_Vector_3 &xStart, const Asura_Vector_3 &xEnd, unsigned int uColour);
    static void SetReflectanceMapName(const char *pszName);
private:
    static void Platform_Initialise();
    static void Platform_EarlyShutdown();
    static void Platform_LateShutdown();
    static void Platform_Reset();
public:
    static void Platform_ApplyCameraSettings();
    static void Platform_AllowFullScreenRendering();
    static void Platform_ClearZBuffer();
private:
    static void Platform_BeginFrame();
    static void Platform_EndFrame();
public:
    static void Platform_FlushDisplay();
private:
    static void Platform_RenderLine(const Asura_Vector_3 &p1, const Asura_Vector_3 &p2, unsigned int uColour);
public:
    static bool GetCutsceneHasCameraControl() { return s_bCutsceneHasCameraControl; }
    static bool IsSystemEnabled(ASURA_RENDER_SYSTEMS eSystem) { return s_abSystemEnabled[eSystem]; }
    static void AddToSmoothSkinsRendered(unsigned int uNum) { s_uNumSmoothSkinsRendered += uNum; }
    static void AddToHierarchiesRendered(unsigned int uNum) { s_uNumHierarchiesRendered += uNum; }
    static void AddToParticlesRendered(unsigned int uNum) { s_uNumParticlesRendered += uNum; }
    static void ApplyCameraSettings() { Platform_ApplyCameraSettings(); }
    // Adds triangles to one renderer's count and the frame total.
    static void AddToTrianglesRendered(const int iNumberOfTriangles, const int iType)
    {
        s_aiNumberOfTrianglesRendered[iType] += iNumberOfTriangles;
        s_iNumTriPassesRendered += iNumberOfTriangles;
    }
    // Flushes the display when the setting changes.
    static void SetRenderForWidescreen(bool enabled)
    {
        if (s_bRenderForWidescreen != enabled) Platform_FlushDisplay();
        s_bRenderForWidescreen = enabled;
    }

    static Asura_Overlay_Quad Overlay;
    static Asura_Render_States CurrentStates;
    static bool s_bCutsceneHasCameraControl;
    static bool s_bEnableScreenClear;
    static bool s_bRenderMirrored;
    static bool s_bRenderForWidescreen;
    static bool s_bOffsetForWidescreen;
    static int s_aiNumberOfTrianglesRendered[11];
    static int s_iNumTriPassesRendered;
private:
    static int s_iNumberOfPatchesRendered;
    static bool s_bCurrentlyRendering;
    static unsigned int s_uNumParticlesRendered;
    static unsigned int s_uNumSmoothSkinsRendered;
    static unsigned int s_uNumHierarchiesRendered;
    static unsigned int s_uNumShapesRendered;
public:
    static int s_iReflectanceMapTextureIndex;
    static Asura_String s_xReflectanceMapTextureName;
private:
    static Asura_Vector_2 s_xSubPixelOffset;
public:
    static const Asura_Vector_2 &GetSubPixelOffset() { return s_xSubPixelOffset; }
    static bool s_abSystemEnabled[17];
private:
    // Console names for the enable switches.
    static const wchar_t *s_aszSystemEnableDVSName[17];
};

#endif
