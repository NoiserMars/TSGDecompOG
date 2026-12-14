// Wii render states. Cache the engine's requested states and set the GX equivalents: blend modes per translucency
// mode; alpha compare (test against the reference, or always) with the Z compare before or after texturing; cull
// mode (front / back swapped while rendering mirrored).
#include "Asura_MemoryManagement_System.h"
#include "Asura_RenderStates.h"
#include "Asura_GX.h"
#include "Asura_GX_Texture_Management.h"
#include "Asura_Render.h"
#include "RVL_GX.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Alpha texture loaded -> the next stage records the negated texture index.
void Asura_Render_States::SetTextureIndex(int t, int i)
{
    if (i == TextureIndex[t])
        return;
    TextureIndex[t] = i;
    Asura_GX_Texture_Management::SetTextureIndex(t, i);
    if (Asura_GX::IsAlphaTextureLoaded())
        TextureIndex[t + 1] = -i;
}

// DOES_NOTHING: wireframe mode is not used on the Wii.
void Asura_Render_States::SetWireFrameMode(bool bEnabled)
{
}

void Asura_Render_States::SetDitheringMode(bool bEnabled)
{
    DitheringMode = bEnabled;
    GXSetDither(bEnabled);
}

void Asura_Render_States::SetZBufferEnabled(bool b)
{
    ZBufferEnabled = b;
    Asura_GX::SetZBufferMode(ZBufferEnabled, ZBufferCompareMode, ZBufferWriteEnabled);
}

void Asura_Render_States::SetZBufferCompareMode(ASURA_ZBUFFERCMP_ID eMode)
{
    ZBufferCompareMode = eMode;
    Asura_GX::SetZBufferMode(ZBufferEnabled, ZBufferCompareMode, ZBufferWriteEnabled);
}

void Asura_Render_States::SetZBufferWriteEnabled(bool bEnabled)
{
    ZBufferWriteEnabled = bEnabled;
    Asura_GX::SetZBufferMode(ZBufferEnabled, ZBufferCompareMode, ZBufferWriteEnabled);
}

void Asura_Render_States::SetAlphaBlending(bool bEnabled)
{
    AlphaBlendingEnabled = bEnabled;
}

void Asura_Render_States::SetTranslucencyMode(ASURA_TRANSLUCENCY_MODE eMode)
{
    TranslucencyMode = eMode;
    switch (eMode) {
    case ASURA_TRANSLUCENCY_OFF:
        if (AlphaBlendingEnabled)
            SetAlphaBlending(false);
        GXSetBlendMode(GX_BM_NONE, GX_BL_ONE, GX_BL_ZERO, GX_LO_NOOP);
        break;
    case ASURA_TRANSLUCENCY_NORMAL:
        if (!AlphaBlendingEnabled)
            SetAlphaBlending(true);
        GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_NOOP);
        break;
    case ASURA_TRANSLUCENCY_COLOUR:
        if (!AlphaBlendingEnabled)
            SetAlphaBlending(true);
        GXSetBlendMode(GX_BM_BLEND, GX_BL_DSTCLR, GX_BL_ZERO, GX_LO_NOOP);
        break;
    case ASURA_TRANSLUCENCY_DOUBLECOLOUR:
        if (!AlphaBlendingEnabled)
            SetAlphaBlending(true);
        GXSetBlendMode(GX_BM_BLEND, GX_BL_DSTCLR, GX_BL_SRCCLR, GX_LO_NOOP);
        break;
    case ASURA_TRANSLUCENCY_INVCOLOUR:
        if (!AlphaBlendingEnabled)
            SetAlphaBlending(true);
        GXSetBlendMode(GX_BM_BLEND, GX_BL_ZERO, GX_BL_INVSRCCLR, GX_LO_NOOP);
        break;
    case ASURA_TRANSLUCENCY_GLOWING:
        if (!AlphaBlendingEnabled)
            SetAlphaBlending(true);
        GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_ONE, GX_LO_NOOP);
        break;
    case ASURA_TRANSLUCENCY_DARKENINGCOLOUR:
        if (!AlphaBlendingEnabled)
            SetAlphaBlending(true);
        GXSetBlendMode(GX_BM_BLEND, GX_BL_INVDSTCLR, GX_BL_ZERO, GX_LO_NOOP);
        break;
    case ASURA_TRANSLUCENCY_JUSTSETZ:
        if (!AlphaBlendingEnabled)
            SetAlphaBlending(true);
        GXSetBlendMode(GX_BM_BLEND, GX_BL_ZERO, GX_BL_ONE, GX_LO_NOOP);
        break;
    case ASURA_TRANSLUCENCY_ALPHACOMPARE:
        if (!AlphaBlendingEnabled)
            SetAlphaBlending(true);
        GXSetBlendMode(GX_BM_BLEND, GX_BL_DSTALPHA, GX_BL_ZERO, GX_LO_NOOP);
        break;
    case ASURA_TRANSLUCENCY_UGH:
        if (!AlphaBlendingEnabled)
            SetAlphaBlending(true);
        GXSetBlendMode(GX_BM_BLEND, GX_BL_DSTCLR, GX_BL_ONE, GX_LO_NOOP);
        break;
    }
}

// DOES_NOTHING: empty on the Wii.
void Asura_Render_States::SetTextureOpMode(ASURA_TEXTUREOP_ID eMode)
{
}

void Asura_Render_States::SetAlphaTest(bool b)
{
    AlphaTest = b;
    if (b) {
        GXSetAlphaCompare(GX_GREATER, m_iAlphaTestRef, GX_AOP_AND, GX_ALWAYS, 0);
        GXSetZCompLoc(GX_FALSE);
    } else {
        GXSetAlphaCompare(GX_ALWAYS, 0, GX_AOP_OR, GX_ALWAYS, 0);
        GXSetZCompLoc(GX_TRUE);
    }
}

// DOES_NOTHING: empty on the Wii.
void Asura_Render_States::SetDynamicLights(bool bEnabled)
{
}

void Asura_Render_States::SetCullMode(ASURA_CULLMODE_ID eMode)
{
    switch (eMode) {
    case ASURA_CULLMODE_CW:
        if (Asura_Render::s_bRenderMirrored)
            GXSetCullMode(GX_CULL_FRONT);
        else
            GXSetCullMode(GX_CULL_BACK);
        break;
    case ASURA_CULLMODE_CCW:
        if (Asura_Render::s_bRenderMirrored)
            GXSetCullMode(GX_CULL_BACK);
        else
            GXSetCullMode(GX_CULL_FRONT);
        break;
    default:
        GXSetCullMode(GX_CULL_NONE);
        break;
    }
    m_eCullMode = eMode;
}
