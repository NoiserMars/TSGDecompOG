// Wii coronas: camera-facing triangle fans. Per camera that sees it, the quad spans the radius along the camera's
// right and up axes; colour scales with how directly it faces the camera (64 facing away, up to 255).
#include "Asura_MemoryManagement_System.h"
#include "Asura_Corona_System.h"
#include "Asura_Render.h"
#include "Asura_RenderStates.h"
#include "Asura_GX.h"
#include "Asura_Camera.h"
#include "RVL_GX.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Rounds to the nearest integer, away from zero at halves.
// NOTE: each colour channel is rounded and converted on its own before the channels are combined, as the original
// build needs.
static inline int RoundToInt(float fValue) { return (int)(fValue > 0.0f ? 0.5f + fValue : fValue - 0.5f); }

// DOES_NOTHING: the Wii coronas need no set-up.
void Asura_Corona_System::Platform_Initialise()
{
}

void Asura_Corona_System::Platform_Shutdown()
{
}

void Asura_Corona_System::Platform_RenderStart()
{
    if (Asura_Render::CurrentStates.TextureOpMode != ASURA_TEXTUREOP_SINGLE_PASS)
        Asura_Render::CurrentStates.SetTextureOpMode(ASURA_TEXTUREOP_SINGLE_PASS);
    if (Asura_Render::CurrentStates.m_eCullMode != ASURA_CULLMODE_NONE)
        Asura_Render::CurrentStates.SetCullMode(ASURA_CULLMODE_NONE);
    if (Asura_Render::CurrentStates.ZBufferEnabled != true)
        Asura_Render::CurrentStates.SetZBufferEnabled(true);
    Asura_Render::CurrentStates.RequestZBufferWriteEnabled(false);
    Asura_Render::CurrentStates.RequestTranslucencyMode(ASURA_TRANSLUCENCY_GLOWING);
    Asura_Render::CurrentStates.RequestAlphaTest(false, 10);

    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_REG, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_CLAMP, GX_AF_NONE);
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    GXSetNumChans(1);
    GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY, GX_FALSE, 125);
    GXSetTexCoordGen2(GX_TEXCOORD1, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY, GX_FALSE, 125);
    GXSetNumTexGens(1);
    GXSetNumChans(1);
    GXSetNumTevStages(1);
    GXSetTevOp(GX_TEVSTAGE0, GX_MODULATE);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GXSetTevSwapMode(GX_TEVSTAGE0, GX_TEV_SWAP0, GX_TEV_SWAP0);
}

void Asura_Corona_System::Platform_RenderCorona(const Asura_Corona *pxCorona, unsigned int uCamVisFlags)
{
    Asura_Render::CurrentStates.RequestTextureIndex(0, pxCorona->m_iTextureIndex);
    if (Asura_GX::s_cTexturesLoaded) {
        float fSize = pxCorona->m_fRadius;
        for (int i = 0; i < Asura_Camera::GetNumberOfCameras(); i++) {
            if (uCamVisFlags & (1 << i)) {
                Asura_Camera::SetCameraIndex(i);
                Asura_Render::Platform_ApplyCameraSettings();
                const Asura_CameraData *pxCamera = Asura_Camera::s_pxCurrentCamera;
                Asura_Vector_3 xDeltaX = Asura_Vector_3(pxCamera->Orientation.e11,
                                                        pxCamera->Orientation.e21,
                                                        pxCamera->Orientation.e31) * fSize;
                Asura_Vector_3 xDeltaY = Asura_Vector_3(pxCamera->Orientation.e12,
                                                        pxCamera->Orientation.e22,
                                                        pxCamera->Orientation.e32) * fSize;
                Asura_Vector_3 xVertex[4];
                xVertex[3] = pxCorona->m_xPosition - xDeltaX - xDeltaY;
                xVertex[2] = pxCorona->m_xPosition + xDeltaX - xDeltaY;
                xVertex[1] = pxCorona->m_xPosition + xDeltaX + xDeltaY;
                xVertex[0] = pxCorona->m_xPosition - xDeltaX + xDeltaY;
                Asura_Vector_3 xDelta = pxCamera->Position - pxCorona->m_xPosition;
                xDelta.Normalise();
                float fLightScale = PSVECDotProduct((const Vec *)&pxCorona->m_xDirection, (const Vec *)&xDelta);
                fLightScale = fLightScale < 0.0f ? 64.0f : 64.0f + 191.0f * fLightScale;
                unsigned int uColour = 255 +
                                       (RoundToInt(fLightScale * pxCorona->m_fRed) << 24) +
                                       (RoundToInt(fLightScale * pxCorona->m_fGreen) << 16) +
                                       (RoundToInt(fLightScale * pxCorona->m_fBlue) << 8);
                GXBegin(GX_TRIANGLEFAN, GX_VTXFMT3, 4);
                GXPosition3f32(xVertex[0].x, xVertex[0].y, xVertex[0].z);
                GXColor1u32(uColour);
                GXTexCoord2f32(0.0f, 1.0f);
                GXPosition3f32(xVertex[1].x, xVertex[1].y, xVertex[1].z);
                GXColor1u32(uColour);
                GXTexCoord2f32(1.0f, 1.0f);
                GXPosition3f32(xVertex[2].x, xVertex[2].y, xVertex[2].z);
                GXColor1u32(uColour);
                GXTexCoord2f32(1.0f, 0.0f);
                GXPosition3f32(xVertex[3].x, xVertex[3].y, xVertex[3].z);
                GXColor1u32(uColour);
                GXTexCoord2f32(0.0f, 0.0f);
                GXEnd();
                Asura_Render::s_aiNumberOfTrianglesRendered[10] += 2;
                Asura_Render::s_iNumTriPassesRendered += 2;
            }
        }
    }
}

void Asura_Corona_System::Platform_RenderEnd()
{
    Asura_Render::CurrentStates.RequestZBufferWriteEnabled(true);
}
