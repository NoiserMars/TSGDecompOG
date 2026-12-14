// Wii shard effect rendering. Shards are triangles with a per-vertex colour (the effect's colour as RGBA, alpha
// faded by m_fAlpha). Every active shard is drawn once per camera that can see the effect.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Shard_System.h"
#include "Asura_Render.h"
#include "Asura_GX.h"
#include "Asura_Camera.h"
#include "RVL_GX.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Translucent, depth-tested, unculled, no depth writes. Vertex format: position, colour, one texture coordinate.
void Asura_Shard_System::Platform_BeginRender()
{
    Asura_Render::CurrentStates.RequestTranslucencyMode(ASURA_TRANSLUCENCY_NORMAL);
    if (Asura_Render::CurrentStates.ZBufferEnabled != true)
        Asura_Render::CurrentStates.SetZBufferEnabled(true);
    Asura_Render::CurrentStates.RequestZBufferWriteEnabled(false);
    if (Asura_Render::CurrentStates.m_eCullMode != ASURA_CULLMODE_NONE)
        Asura_Render::CurrentStates.SetCullMode(ASURA_CULLMODE_NONE);

    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_REG, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_CLAMP, GX_AF_NONE);
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    GXSetNumChans(1);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY, GX_FALSE, 125);
    GXSetNumTexGens(1);
    GXSetNumChans(1);
    GXSetNumTevStages(1);
}

void Asura_Shard_System::Platform_EndRender()
{
    Asura_Render::CurrentStates.RequestZBufferWriteEnabled(true);
}

void Asura_Shard_Effect::Platform_Render(unsigned int uCamVisFlags)
{
    Asura_Render::CurrentStates.RequestTextureIndex(0, m_iTextureIndex);
    // Without loaded textures the shards are drawn in their vertex colour only.
    if (Asura_GX::s_cTexturesLoaded)
        GXSetTevOp(GX_TEVSTAGE0, GX_MODULATE);
    else
        GXSetTevOp(GX_TEVSTAGE0, GX_PASSCLR);

    float fAlpha = (m_uColour >> 24) * (1.0f - m_fAlpha);
    unsigned int uColour = m_uColour << 8;
    uColour |= (int)(fAlpha > 0.0f ? 0.5f + fAlpha : fAlpha - 0.5f);

    for (int i = 0; i < Asura_Camera::GetNumberOfCameras(); i++) {
        if (uCamVisFlags & (1 << i)) {
            Asura_Camera::SetCameraIndex(i);
            Asura_Render::Platform_ApplyCameraSettings();
            for (int s = 0; s < m_iNumberOfActiveShards; s++) {
                GXBegin(GX_TRIANGLES, GX_VTXFMT3, 3);
                GXPosition3f32(m_apxShards[s]->m_axVertices[0].x, m_apxShards[s]->m_axVertices[0].y,
                               m_apxShards[s]->m_axVertices[0].z);
                GXColor1u32(uColour);
                GXTexCoord2f32(m_apxShards[s]->m_afU[0], m_apxShards[s]->m_afV[0]);
                GXPosition3f32(m_apxShards[s]->m_axVertices[1].x, m_apxShards[s]->m_axVertices[1].y,
                               m_apxShards[s]->m_axVertices[1].z);
                GXColor1u32(uColour);
                GXTexCoord2f32(m_apxShards[s]->m_afU[1], m_apxShards[s]->m_afV[1]);
                GXPosition3f32(m_apxShards[s]->m_axVertices[2].x, m_apxShards[s]->m_axVertices[2].y,
                               m_apxShards[s]->m_axVertices[2].z);
                GXColor1u32(uColour);
                GXTexCoord2f32(m_apxShards[s]->m_afU[2], m_apxShards[s]->m_afV[2]);
                GXEnd();
            }
        }
    }
}
