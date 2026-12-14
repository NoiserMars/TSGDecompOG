// Wii beam rendering. End-on beams (within the tolerance of the line of sight) are two camera-facing fans, one per
// end; others a six-vertex strip from the near end to the far end. Both are oriented against the camera's forward
// axis. Colours: the beam's current near / far RGBA as 8-bit RGBA words. UVs come from the beam template's tile.
// Every active beam is drawn once per camera.
// NOTE: the camera position is copied member by member and the colour words are built channel by channel, as the
// original build needs.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Beam_System.h"
#include "Asura_Beam.h"
#include "Asura_Render.h"
#include "Asura_RenderStates.h"
#include "Asura_GX.h"
#include "Asura_Camera.h"
#include "Asura_RGBA.h"
#include "Asura_TiledTextureManagement.h"
#include "Asura_Texture_Management.h"
#include "RVL_GX.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

static inline int RoundToInt(float fValue) { return (int)(fValue > 0.0f ? 0.5f + fValue : fValue - 0.5f); }

static inline unsigned int ColourToUInt(const Asura_RGBA &xColour)
{
    unsigned int uColour = RoundToInt(255.0f * xColour.m_fR) << 8;
    uColour += RoundToInt(255.0f * xColour.m_fG);
    uColour <<= 8;
    uColour += RoundToInt(255.0f * xColour.m_fB);
    uColour <<= 8;
    uColour += RoundToInt(255.0f * xColour.m_fA);
    return uColour;
}

void Asura_Beam_System::Platform_Initialise()
{
}

void Asura_Beam_System::Platform_Shutdown()
{
}

void RenderBeam(Asura_Beam *pxBeam)
{
    Asura_Vector_3 xVertex[8];

    Asura_Vector_3 xCameraSide(Asura_Camera::s_pxCurrentCamera->Orientation.e11, Asura_Camera::s_pxCurrentCamera->Orientation.e21,
                               Asura_Camera::s_pxCurrentCamera->Orientation.e31);
    Asura_Vector_3 xCameraForward(Asura_Camera::s_pxCurrentCamera->Orientation.e13, Asura_Camera::s_pxCurrentCamera->Orientation.e23,
                                  Asura_Camera::s_pxCurrentCamera->Orientation.e33);
    Asura_Vector_3 xCameraPos(Asura_Camera::s_pxCurrentCamera->Position.x, Asura_Camera::s_pxCurrentCamera->Position.y,
                              Asura_Camera::s_pxCurrentCamera->Position.z);

    Asura_Vector_3 xBeamStart = pxBeam->m_xNearPosition;
    Asura_Vector_3 xBeamEnd;

    const Asura_TiledTextureInfo *pxTileInfo = Asura_TiledTextureManagement::GetTileInfo(pxBeam->m_pxTemplate->iTileHandle);

    Asura_Vector_3 xEyeVector = xCameraPos - xBeamStart;
    xEyeVector.Normalise();

    Asura_Vector_3 xPerpVector;

    Asura_RGBA xNearRGBA, xFarRGBA;
    pxBeam->CalcCurColours(&xNearRGBA, &xFarRGBA);
    unsigned int uFarColour = ColourToUInt(xFarRGBA);
    unsigned int uNearColour = ColourToUInt(xNearRGBA);

    float fNearRadius, fFarRadius;
    pxBeam->CalcCurRadii(&fNearRadius, &fFarRadius);

    float fAngleTolerance = 0.0002f;
    float fAngleToLineOfSight = PSVECDotProduct((const Vec *)&xEyeVector, (const Vec *)&pxBeam->m_xDirection);

    if (fAngleToLineOfSight < 0.0f) {
        fAngleToLineOfSight *= -1.0f;
    }

    if (fAngleToLineOfSight > 1.0f - fAngleTolerance) {
        xBeamEnd = xBeamStart;
        if (fAngleToLineOfSight >= 1.0f) {
            xPerpVector = xCameraSide;
        } else {
            xPerpVector = pxBeam->m_xDirection ^ xEyeVector;
        }

        xBeamEnd = pxBeam->CalcCurFarPos();

        xPerpVector = pxBeam->m_xDirection ^ xEyeVector;
        xPerpVector.Normalise();
        Asura_Vector_3 xUp = xCameraForward ^ xPerpVector;
        xUp.Normalise();
        Asura_Vector_3 xRight = xCameraForward ^ xUp;

        xVertex[0] = xRight;
        xVertex[0] *= -fNearRadius;
        xVertex[0] += xBeamStart;

        xVertex[1] = xUp;
        xVertex[1] *= fNearRadius;
        xVertex[1] += xBeamStart;

        xVertex[2] = xRight;
        xVertex[2] *= fNearRadius;
        xVertex[2] += xBeamStart;

        xVertex[3] = xUp;
        xVertex[3] *= -fNearRadius;
        xVertex[3] += xBeamStart;

        GXBegin(GX_TRIANGLEFAN, GX_VTXFMT3, 4);
        GXPosition3f32(xVertex[0].x, xVertex[0].y, xVertex[0].z);
        GXColor1u32(uNearColour);
        GXTexCoord2f32(pxTileInfo->m_fu1, 0.5f * (pxTileInfo->m_fv1 + pxTileInfo->m_fv2));

        GXPosition3f32(xVertex[1].x, xVertex[1].y, xVertex[1].z);
        GXColor1u32(uNearColour);
        GXTexCoord2f32(pxTileInfo->m_fu1, pxTileInfo->m_fv1);

        GXPosition3f32(xVertex[2].x, xVertex[2].y, xVertex[2].z);
        GXColor1u32(uNearColour);
        GXTexCoord2f32(0.5f * (pxTileInfo->m_fu1 + pxTileInfo->m_fu2), pxTileInfo->m_fv1);

        GXPosition3f32(xVertex[3].x, xVertex[3].y, xVertex[3].z);
        GXColor1u32(uNearColour);
        GXTexCoord2f32(pxTileInfo->m_fu1, pxTileInfo->m_fv1);
        GXEnd();

        xVertex[0] = xRight;
        xVertex[0] *= -fFarRadius;
        xVertex[0] += xBeamEnd;

        xVertex[1] = xUp;
        xVertex[1] *= fFarRadius;
        xVertex[1] += xBeamEnd;

        xVertex[2] = xRight;
        xVertex[2] *= fFarRadius;
        xVertex[2] += xBeamEnd;

        xVertex[3] = xUp;
        xVertex[3] *= -fFarRadius;
        xVertex[3] += xBeamEnd;

        GXBegin(GX_TRIANGLEFAN, GX_VTXFMT3, 4);
        GXPosition3f32(xVertex[0].x, xVertex[0].y, xVertex[0].z);
        GXColor1u32(uFarColour);
        GXTexCoord2f32(pxTileInfo->m_fu2, 0.5f * (pxTileInfo->m_fv1 + pxTileInfo->m_fv2));

        GXPosition3f32(xVertex[1].x, xVertex[1].y, xVertex[1].z);
        GXColor1u32(uFarColour);
        GXTexCoord2f32(pxTileInfo->m_fu2, pxTileInfo->m_fv2);

        GXPosition3f32(xVertex[2].x, xVertex[2].y, xVertex[2].z);
        GXColor1u32(uFarColour);
        GXTexCoord2f32(0.5f * (pxTileInfo->m_fu1 + pxTileInfo->m_fu2), pxTileInfo->m_fv2);

        GXPosition3f32(xVertex[3].x, xVertex[3].y, xVertex[3].z);
        GXColor1u32(uFarColour);
        GXTexCoord2f32(pxTileInfo->m_fu2, pxTileInfo->m_fv2);
        GXEnd();

        Asura_Render::s_aiNumberOfTrianglesRendered[10] += 4;
        Asura_Render::s_iNumTriPassesRendered += 4;
    } else {
        xBeamEnd = pxBeam->CalcCurFarPos();

        xPerpVector = pxBeam->m_xDirection ^ xEyeVector;
        xPerpVector.Normalise();
        Asura_Vector_3 xUp = xCameraForward ^ xPerpVector;
        xUp.Normalise();
        Asura_Vector_3 xRight = xCameraForward ^ xUp;

        xVertex[0] = xUp;
        xVertex[0] *= fNearRadius;
        xVertex[0] += xBeamStart;

        xVertex[1] = xRight;
        xVertex[1] *= -fNearRadius;
        xVertex[1] += xBeamStart;

        xVertex[2] = xRight;
        xVertex[2] *= fNearRadius;
        xVertex[2] += xBeamStart;

        xVertex[3] = xRight;
        xVertex[3] *= -fFarRadius;
        xVertex[3] += xBeamEnd;

        xVertex[4] = xRight;
        xVertex[4] *= fFarRadius;
        xVertex[4] += xBeamEnd;

        xVertex[5] = xUp;
        xVertex[5] *= -fFarRadius;
        xVertex[5] += xBeamEnd;

        GXBegin(GX_TRIANGLESTRIP, GX_VTXFMT3, 6);
        GXPosition3f32(xVertex[0].x, xVertex[0].y, xVertex[0].z);
        GXColor1u32(uNearColour);
        GXTexCoord2f32(pxTileInfo->m_fu1, pxTileInfo->m_fv1);

        GXPosition3f32(xVertex[1].x, xVertex[1].y, xVertex[1].z);
        GXColor1u32(uNearColour);
        GXTexCoord2f32(pxTileInfo->m_fu1, 0.5f * (pxTileInfo->m_fv1 + pxTileInfo->m_fv2));

        GXPosition3f32(xVertex[2].x, xVertex[2].y, xVertex[2].z);
        GXColor1u32(uNearColour);
        GXTexCoord2f32(0.5f * (pxTileInfo->m_fu1 + pxTileInfo->m_fu2), pxTileInfo->m_fv1);

        GXPosition3f32(xVertex[3].x, xVertex[3].y, xVertex[3].z);
        GXColor1u32(uFarColour);
        GXTexCoord2f32(0.5f * (pxTileInfo->m_fu1 + pxTileInfo->m_fu2), pxTileInfo->m_fv2);

        GXPosition3f32(xVertex[4].x, xVertex[4].y, xVertex[4].z);
        GXColor1u32(uFarColour);
        GXTexCoord2f32(pxTileInfo->m_fu2, 0.5f * (pxTileInfo->m_fv1 + pxTileInfo->m_fv2));

        GXPosition3f32(xVertex[5].x, xVertex[5].y, xVertex[5].z);
        GXColor1u32(uFarColour);
        GXTexCoord2f32(pxTileInfo->m_fu2, pxTileInfo->m_fv2);
        GXEnd();

        Asura_Render::s_aiNumberOfTrianglesRendered[10] += 4;
        Asura_Render::s_iNumTriPassesRendered += 4;
    }
}

void Asura_Beam_System::Platform_RenderStart()
{
    static int BeamTexture;

    if (!BeamTexture) {
        BeamTexture = Asura_Texture_Management::AddTextureWithResetGroup("beams.tpl", 1, 0);
        Asura_Texture_Management::LoadTextures();
    }

    Asura_Render::CurrentStates.RequestZBufferWriteEnabled(false);
    Asura_Render::CurrentStates.RequestTranslucencyMode(s_apxBeamPtrs[0]->m_eTranslucencyMode);
    if (Asura_Render::CurrentStates.m_eCullMode != ASURA_CULLMODE_NONE)
        Asura_Render::CurrentStates.SetCullMode(ASURA_CULLMODE_NONE);
    Asura_Render::CurrentStates.RequestTextureIndex(0, BeamTexture);

    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_REG, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_CLAMP, GX_AF_NONE);

    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);

    GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY, GX_FALSE, 125);
    GXSetNumTexGens(1);
    GXSetNumChans(1);
    GXSetNumTevStages(1);

    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);

    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_TEXC, GX_CC_RASC, GX_CC_ZERO);

    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);

    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_RASA);

    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);

    if (Asura_GX::s_cTexturesLoaded == 2) {
        GXSetNumTevStages(2);
        GXSetTevOrder(GX_TEVSTAGE1, GX_TEXCOORD0, GX_TEXMAP1, GX_COLOR_NULL);

        GXSetTevColorIn(GX_TEVSTAGE1, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_CPREV);
        GXSetTevColorOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
        GXSetTevAlphaIn(GX_TEVSTAGE1, GX_CA_ZERO, GX_CA_TEXA, GX_CA_APREV, GX_CA_ZERO);
        GXSetTevAlphaOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    }
}

void Asura_Beam_System::Platform_RenderEnd()
{
    Asura_Render::CurrentStates.RequestZBufferWriteEnabled(true);
}

void Asura_Beam_System::Platform_Render()
{
    for (int i = 0; i < Asura_Camera::GetNumberOfCameras(); i++) {
        Asura_Camera::SetCameraIndex(i);
        Asura_Render::Platform_ApplyCameraSettings();

        for (unsigned int j = 0; j < s_uNumActiveBeams; j++) {
            if (s_apxBeamPtrs[j]) {
                RenderBeam(s_apxBeamPtrs[j]);
                s_apxBeamPtrs[j]->m_bDontUpdateUntilRenderedOnce = false;
            }
        }
    }
}
