#ifndef ASURA_WEATHER_SYSTEM_H
#define ASURA_WEATHER_SYSTEM_H

#include "Asura_Vector_3.h"

//-----------------------------------------------------------------------------
// Purpose: Weather and sky effects. Sun position and colour, sun glare, lens flare, horizon glare.
//-----------------------------------------------------------------------------
class Asura_Weather_System {
public:
    static void Initialise();
    static void Reset();
    static void Shutdown();
    static void Update();
    static void Render();
private:
    static void Platform_Initialise();
    static void Platform_Reset();
    static void Platform_Shutdown();
    static void Platform_RenderSunGlare();
    static void Platform_RenderLensFlare();
    static void Platform_RenderHorizonGlare();

public:
    static unsigned int s_uSunFlags;   // 1 sun glare, 2 lens flare, 4 horizon glare
    static Asura_Vector_3 s_xSunPos;
    static float s_fSunColourR;
    static float s_fSunColourG;
    static float s_fSunColourB;
    static float s_fHorizonGlareSizeDown;
    static float s_fHorizonGlareSizeUp;
};

#endif
