#ifndef ASURA_FOG_H
#define ASURA_FOG_H

// Distance fog: colour, near / far planes and far-plane value, skybox blend, optional graph shaping the fog curve.
#include "Asura_RGBA.h"
#include "Asura_Vector_2.h"
template <class T> class Asura_Graph;

// Static fog service. Keeps the settings and passes them to the platform when they change.
class Asura_Fog {
public:
    static bool s_bFogIsEnabled;   // Asura_SpecialFX::Render reads it
private:
    static Asura_RGBA s_xFogColour;
    static unsigned int s_uFogColourRGB;
    static float s_fFogNearPlane;
    static float s_fFogFarPlane;
    static float s_fFogValueAtFarPlane;
    static float s_fOneOverFogPlaneSeparation;
    static float s_fSkyboxFogBlendFactor;
    static bool s_bGraphFogEnabled;
    static Asura_Vector_2 s_xGraphFogExtraPoint;
    static Asura_Graph<float> *s_pxGraphFogGraph;
public:
    static void Initialise();
    static void Reset();
    static void Shutdown();
    static bool IsFogEnabled() { return s_bFogIsEnabled; }
    static float GetFogFarPlane() { return s_fFogFarPlane; }
    static float GetFogValueAtFarPlane() { return s_fFogValueAtFarPlane; }
    static float GetSkyboxFogBlendFactor() { return s_fSkyboxFogBlendFactor; }
    static bool IsGraphFogEnabled() { return s_bGraphFogEnabled; }
    static void EnableFog(bool bEnable);
    static void SetFogColour(const Asura_RGBA &xColour);
    static void SetFogNearPlane(float fNearPlane);
    static void SetFogFarPlane(float fFarPlane);
    static void SetFogValueAtFarPlane(float fValue);
    static void SetSkyboxFogBlendFactor(float fFactor);
    static void EnableGraphFog(bool bEnable);
    static void SetGraphFogPoint(const Asura_Vector_2 &xGraphPoint);
private:
    static void CalculateLerpConstant();
    static void Platform_UpdateForNewParameters();
public:
    static void Platform_Render();
};

#endif
