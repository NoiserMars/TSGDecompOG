#ifndef SIMP_CORE_RENDER_VIEWS_H
#define SIMP_CORE_RENDER_VIEWS_H
// Declarations needed by the game core's fade rendering.
#include "Asura_Overlay_Quad.h"

// Rounds the fade alpha to the nearest whole number.
inline int RoundCoreFadeAlpha(float value)
{
    return (int)(value > 0.0f ? value + 0.5f : value - 0.5f);
}

typedef char CoreTranslucencyEnumSize[sizeof(ASURA_TRANSLUCENCY_MODE) == 4 ? 1 : -1];

typedef char CoreOverlaySize[sizeof(Asura_Overlay_Quad) == 96 ? 1 : -1];
#include "Asura_Viewport.h"
#include "Asura_Render.h"
#endif
