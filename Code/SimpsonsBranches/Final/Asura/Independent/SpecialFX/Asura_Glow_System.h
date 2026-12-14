#ifndef ASURA_GLOW_SYSTEM_H
#define ASURA_GLOW_SYSTEM_H

#include "Asura_RGBA.h"

// Screen glow (static system). Glow level and tint, applied by the platform's glow render.
class Asura_Glow_System {
public:
    static void Initialise();
    static void Reset();
    static void Shutdown();
    static void Render();
    static void SetGlowLevel(float fLevel);
    static void SetGlowTint(Asura_RGBA xTint);
protected:
    static bool Platform_Initialise();
    static void Platform_Shutdown();
    static void Platform_Render(float, float, float, float);

    static float s_afColorParams[4];                // r, g, b tint and glow level
    static float s_afCameraLevel[4];
};

#endif
