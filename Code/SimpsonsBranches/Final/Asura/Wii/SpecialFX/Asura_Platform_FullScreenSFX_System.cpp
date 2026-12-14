// Wii full-screen effects layer. The fade is the render overlay quad over the whole viewport in the given colour,
// untextured (the white texture), translucent. No motion blur on Wii.
#include "Asura_MemoryManagement_System.h"
#include "Asura_FullScreenSFX_System.h"
#include "Asura_Render.h"
#include "Asura_Overlay_Quad.h"
#include "Asura_GX.h"
#include "Asura_Viewport.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

void Asura_FullScreenSFX_System::Platform_RenderFade(unsigned int uColour)
{
    Asura_Render::Overlay.Colour = uColour;
    Asura_Render::Overlay.TranslucencyMode = ASURA_TRANSLUCENCY_NORMAL;
    Asura_Render::Overlay.TextureIndex = Asura_GX::s_iWhiteTextureIndex;
    Asura_Render::Overlay.SetRectXY(0.0f, 0.0f, (float)Asura_Viewport::Width, (float)Asura_Viewport::Height);
    Asura_Render::Overlay.Render(true);
}

// DOES_NOTHING: the Wii build has no motion blur.
void Asura_FullScreenSFX_System::Platform_InitialiseMotionBlur()
{
}

void Asura_FullScreenSFX_System::Platform_RenderMotionBlur(unsigned char ucAmount)
{
}
