// Wii renderer layer: start-up (Wii debug console switches), reset, frames, overlay quad, debug lines. Every frame
// and overlay entry point checks first that GX is ready to draw. For widescreen output the overlay offsets and
// squeezes its X coordinates.
#include "Asura_MemoryManagement_System.h"
#include "Asura_GX_SmoothSkinRenderer.h"
#include "Asura_GX_ShapeRenderer.h"
#include "Asura_GX_HierarchyRenderer.h"
#include "Asura_RenderStates.h"
#include "Asura_GX.h"
#include "Asura_Viewport.h"
#include "Asura_Render.h"
#include "Asura_Font_System.h"
#include "Asura_Fog.h"
#include "Asura_DisplayLimits.h"
#include "Asura_CommandConsole.h"
#include "Asura_Overlay_Quad.h"
#include "Asura_Vector_3.h"
#include "RVL_GX.h"
#include "RVL_OS.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

static bool dvs_bShowFPS;
static bool dvs_bShowDebugInfo;
static bool dvs_bShowQAInfo;

void Asura_Render::Platform_Initialise()
{
    s_bCutsceneHasCameraControl = false;

    Asura_GX::Initialise();

    Asura_CommandConsole::AddVar(L"Wii.ShowFPS", &dvs_bShowFPS, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Wii.ShowDebugInfo", &dvs_bShowDebugInfo, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Wii.ShowQAInfo", &dvs_bShowQAInfo, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
}

void Asura_Render::Platform_EarlyShutdown()
{
}

void Asura_Render::Platform_LateShutdown()
{
    Asura_GX::Shutdown();
}

void Asura_Render::Platform_Reset()
{
    OSReport("Calling Asura_Render::Reset\n");
    Asura_GX_ShapeRenderer::Reset();
    Asura_GX_HierarchyRenderer::Reset();
    Asura_GX_SmoothSkinRenderer::Reset();
}

void Asura_Render::Platform_ApplyCameraSettings()
{
    Asura_GX::SetViewingArea();
}

// Sets the scissor to the whole viewport when GX is ready to draw.
void Asura_Render::Platform_AllowFullScreenRendering()
{
    if (Asura_GX::ReadyToDraw())
        GXSetScissor(0, 0, Asura_Viewport::Width, Asura_Viewport::Height);
}

void Asura_Render::Platform_ClearZBuffer()
{
    Asura_GX::ClearZBuffer();
}

void Asura_Render::Platform_BeginFrame()
{
    s_bCurrentlyRendering = true;
    Asura_GX::BeginFrame();

    if (!Asura_GX::ReadyToDraw())
        return;

    CurrentStates.RequestTranslucencyMode(ASURA_TRANSLUCENCY_OFF);
    CurrentStates.RequestZBufferCompareMode(ASURA_ZBUFFERCMP_LESSEQUAL);
    CurrentStates.RequestZBufferWriteEnabled(true);
    CurrentStates.RequestCullMode(ASURA_CULLMODE_NONE);
    GXSetCullMode(GX_CULL_NONE);
}

// Flushes and ends the frame.
void Asura_Render::Platform_EndFrame()
{
    if (!Asura_GX::ReadyToDraw())
        return;

    Asura_GX::FlushFrame();
    Asura_GX::EndFrame();
    s_bCurrentlyRendering = false;
}

void Asura_Render::Platform_FlushDisplay()
{
    Asura_GX::FlushFrame();
}

// Overlay widescreen offset. With both widescreen flags set: left of 256 -> 80 pixels further left, right of 384 ->
// 80 pixels further right.
static inline float GetWidescreenXOffset(float fCentreX)
{
    if (Asura_Render::s_bOffsetForWidescreen && Asura_Render::s_bRenderForWidescreen) {
        if (fCentreX < 256.0f)
            return -80.0f;
        if (fCentreX > 384.0f)
            return 80.0f;
    }
    return 0.0f;
}

// Full-screen-width quad (640) keeps its X. Otherwise, rendering for widescreen, each X is squeezed about the screen
// centre, then offset.
// NOTE: the white texture index is read through this accessor, as the original build needs.
static inline int GetWhiteTextureIndex()
{
    return Asura_GX::s_iWhiteTextureIndex;
}

void Asura_Overlay_Quad::Platform_Render()
{
    if (!Asura_GX::ReadyToDraw())
        return;

    Asura_GX::SetZBufferMode(false, ASURA_ZBUFFERCMP_ALWAYS, false);

    Asura_GX::Set3DProjection(false, false);

    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_REG, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);

    Asura_Render::CurrentStates.RequestTextureIndex(0, TextureIndex);
    if (TextureIndex == -1 || !Asura_GX::s_cTexturesLoaded)
        Asura_Render::CurrentStates.RequestTextureIndex(0, GetWhiteTextureIndex());

    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);

    GXSetNumChans(1);
    GXSetTevSwapModeTable(GX_TEV_SWAP0, GX_CH_RED, GX_CH_GREEN, GX_CH_BLUE, GX_CH_ALPHA);
    GXSetTevSwapMode(GX_TEVSTAGE0, GX_TEV_SWAP0, GX_TEV_SWAP0);

    GXSetNumTexGens(1);
    GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY, GX_FALSE, 125);

    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    if (Asura_GX::s_cTexturesLoaded)
    {
        if (Asura_GX::s_cTexturesLoaded == 2)
        {
            GXSetNumTevStages(2);

            GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
            GXSetTevOrder(GX_TEVSTAGE1, GX_TEXCOORD0, GX_TEXMAP1, GX_COLOR0A0);

            GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_TEXC, GX_CC_RASC, GX_CC_ZERO);
            GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
            GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO);
            GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);

            GXSetTevSwapMode(GX_TEVSTAGE1, GX_TEV_SWAP0, GX_TEV_SWAP1);
            GXSetTevColorIn(GX_TEVSTAGE1, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_CPREV);
            GXSetTevColorOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
            GXSetTevAlphaIn(GX_TEVSTAGE1, GX_CA_ZERO, GX_CA_RASA, GX_CA_TEXA, GX_CA_ZERO);
            GXSetTevAlphaOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
        }
        else
        {
            GXSetNumTevStages(1);

            GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_TEXC, GX_CC_RASC, GX_CC_ZERO);
            GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
            GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_TEXA, GX_CA_RASA, GX_CA_ZERO);
            GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
            GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
        }
    }
    else
    {
        return;
    }

    Asura_Render::CurrentStates.RequestTranslucencyMode(TranslucencyMode);
    Asura_Render::CurrentStates.RequestCullMode(ASURA_CULLMODE_NONE);
    Asura_Render::CurrentStates.RequestAlphaTest(TranslucencyMode == ASURA_TRANSLUCENCY_NORMAL, 10);

    float fXOffset = GetWidescreenXOffset(0.5f * (X[1] + X[0]));
    bool bFullScreenWidth = X[1] - X[0] == 640.0f;
    unsigned int uColour = (Colour << 8) | (Colour >> 24);
    GXBegin(GX_QUADS, GX_VTXFMT2, 4);

    for (int i = 0; i < 4; i++)
    {
        float fX = X[i];
        if (Asura_Render::s_bRenderForWidescreen)
        {
            fX -= 320.0f;
            fX *= 0.75f;
            fX += 320.0f;
        }
        fX = fXOffset + fX;
        GXPosition2f32(bFullScreenWidth ? X[i] : fX, Y[i]);
        GXColor1u32(uColour);
        GXTexCoord2f32(U[i], V[i]);
    }

    Asura_GX::SetZBufferMode(true, ASURA_ZBUFFERCMP_LESSEQUAL, true);
}

// GX colours are RGBA; the engine's are ARGB.
// NOTE: the colour is converted through this inline, as the original build needs.
static inline unsigned int ToGXColour(unsigned int uColour)
{
    return (uColour << 8) | (uColour >> 24);
}

void Asura_Render::Platform_RenderLine(const Asura_Vector_3 &p1, const Asura_Vector_3 &p2, unsigned int uColour)
{
    GXSetNumChans(1);
    GXSetNumTexGens(1);
    GXSetNumTevStages(1);

    GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY, GX_FALSE, 125);

    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_TEXC, GX_CC_RASC, GX_CC_ZERO);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_2, GX_TRUE, GX_TEVPREV);

    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_RASA);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);

    GXSetTevSwapMode(GX_TEVSTAGE0, GX_TEV_SWAP0, GX_TEV_SWAP0);

    GXSetChanCtrl(GX_COLOR0, GX_FALSE, GX_SRC_REG, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);

    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);

    Asura_GX::Set3DProjection(true, false);
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetTevOp(GX_TEVSTAGE0, GX_PASSCLR);

    CurrentStates.RequestZBufferCompareMode(ASURA_ZBUFFERCMP_LESSEQUAL);
    CurrentStates.RequestZBufferEnabled(true);
    CurrentStates.RequestZBufferWriteEnabled(true);
    CurrentStates.RequestTextureIndex(0, -1);
    CurrentStates.RequestTranslucencyMode(ASURA_TRANSLUCENCY_NORMAL);
    CurrentStates.RequestAlphaTest(false, 10);
    CurrentStates.RequestCullMode(ASURA_CULLMODE_NONE);

    uColour = ToGXColour(uColour);

    GXBegin(GX_LINES, GX_VTXFMT3, 2);
    GXPosition3f32(p1.x, p1.y, p1.z);
    GXColor1u32(uColour);
    GXPosition3f32(p2.x, p2.y, p2.z);
    GXColor1u32(uColour);
}

void Asura_Fog::Platform_UpdateForNewParameters()
{
}

void Asura_Fog::Platform_Render()
{
}

// NOTE: the constructor's arguments are converted right to left, as in the original.
Asura_Bounding_Rectangle Asura_DisplayLimits::Platform_GetBoundingRectangle()
{
    return Asura_Bounding_Rectangle(0.0f, 0.0f, Asura_Viewport::Width, Asura_Viewport::Height);
}

float Asura_Font_System::GetPlatformYScaleFactor()
{
    return 1.0f;
}
