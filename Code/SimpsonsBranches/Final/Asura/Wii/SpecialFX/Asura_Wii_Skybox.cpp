// Wii skybox renderer: a unit cube drawn around each active camera, depth writes off.
// DoRenderSetup loads the six face textures (back / right may reuse front / left, drawn upside down) and rotates the
// corners about the Y axis. Render draws each textured face as a four-vertex fan of indexed corners, translated to
// the camera's position.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Wii_Skybox.h"
#include "Asura_Skybox.h"
#include "Asura_StringView.h"
#include "Asura_Texture_Management.h"
#include "Asura_Render.h"
#include "Asura_RenderStates.h"
#include "Asura_GX.h"
#include "Asura_Camera.h"
#include "RVL_GX.h"
#include "RVL_OS.h"
#include "MSL_math.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// The cube's corners, before the rotation.
static const float afXCoords[8] = { -1.0f, -1.0f, 1.0f, 1.0f, -1.0f, -1.0f, 1.0f, 1.0f };
static const float afYCoords[8] = { 1.0f, 1.0f, 1.0f, 1.0f, -1.0f, -1.0f, -1.0f, -1.0f };
static const float afZCoords[8] = { -1.0f, 1.0f, 1.0f, -1.0f, -1.0f, 1.0f, 1.0f, -1.0f };

int Asura_Wii_Skybox::s_aiSkyBoxTextureIndex[6];
Asura_Vector_3 Asura_Wii_Skybox::s_axVertices[8];

void Asura_Wii_Skybox::DoRenderSetup()
{
    for (int iFace = 0; iFace < 6; iFace++) {
        const Asura_String *pxName;
        if (iFace == 2 && Asura_Skybox::s_bBackTextureIsFrontUpsideDown)
            pxName = &Asura_Skybox::s_axTextureName[1];
        else if (iFace == 4 && Asura_Skybox::s_bRightTextureIsLeftUpsideDown)
            pxName = &Asura_Skybox::s_axTextureName[3];
        else
            pxName = &Asura_Skybox::s_axTextureName[iFace];
        s_aiSkyBoxTextureIndex[iFace] = Asura_Texture_Management::AddTextureWithResetGroup(
            pxName->Buffer, Asura_Texture_Management::s_uCurResetGroup, 0);
    }

    float fSin;
    float fCos;
    float fOrient;
    fOrient = Asura_Skybox::s_fOrientationAroundYAxis;
    fSin = sin(fOrient);
    fCos = cos(fOrient);
    for (int iVertex = 0; iVertex < sizeof(s_axVertices) / sizeof(s_axVertices[0]); iVertex++) {
        float fX = afXCoords[iVertex];
        float fZ = afZCoords[iVertex];
        s_axVertices[iVertex].x = fX * fCos + fZ * fSin;
        s_axVertices[iVertex].y = afYCoords[iVertex];
        s_axVertices[iVertex].z = fZ * fCos - fX * fSin;
    }
    DCFlushRange(s_axVertices, sizeof(s_axVertices));
}

// Returns a face texture index.
static inline int GetIndex(const int &iIndex) { return iIndex; }

void Asura_Wii_Skybox::Render()
{
    int aaiFaceIndices[6][4] = {
        { 1, 0, 3, 2 }, { 0, 4, 7, 3 }, { 2, 6, 5, 1 }, { 3, 7, 6, 2 }, { 1, 5, 4, 0 }, { 4, 5, 6, 7 },
    };
    float aafTexCoords[4][2] = { { 1.0f, 1.0f }, { 1.0f, 0.0f }, { 0.0f, 0.0f }, { 0.0f, 1.0f } };

    if (Asura_Render::CurrentStates.m_eCullMode != ASURA_CULLMODE_NONE)
        Asura_Render::CurrentStates.SetCullMode(ASURA_CULLMODE_NONE);
    if (Asura_Render::CurrentStates.ZBufferEnabled != true)
        Asura_Render::CurrentStates.SetZBufferEnabled(true);
    Asura_Render::CurrentStates.RequestZBufferWriteEnabled(false);
    Asura_Render::CurrentStates.RequestZBufferCompareMode(ASURA_ZBUFFERCMP_LESSEQUAL);
    GXSetZScaleOffset(1.0f, 1.0f);
    Asura_Render::CurrentStates.RequestTranslucencyMode(ASURA_TRANSLUCENCY_OFF);

    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_INDEX8);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    GXSetArray(GX_VA_POS, s_axVertices, sizeof(Asura_Vector_3));
    GXInvalidateVtxCache();
    GXSetNumChans(1);
    GXSetNumTexGens(1);
    GXSetNumTevStages(1);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_TEXC, GX_CC_RASC, GX_CC_ZERO);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevSwapMode(GX_TEVSTAGE0, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetChanCtrl(GX_COLOR0, GX_FALSE, GX_SRC_REG, GX_SRC_VTX, 1, GX_DF_CLAMP, GX_AF_NONE);
    GXSetCurrentMtx(3);

    for (int iCam = 0; iCam < Asura_Camera::GetNumberOfCameras(); iCam++) {
        if (Asura_Camera::IsCameraActive(iCam)) {
            Asura_Camera::SetCameraIndex(iCam);
            Asura_Render::Platform_ApplyCameraSettings();
            for (int iFace = 0; iFace < 6; iFace++) {
                if (GetIndex(s_aiSkyBoxTextureIndex[iFace]) > 0) {
                    Asura_Render::CurrentStates.RequestTextureIndex(0, s_aiSkyBoxTextureIndex[iFace]);
                    if (Asura_GX::s_cTexturesLoaded) {
                        float trans[3][4];
                        float mv[3][4];
                        PSMTXTrans(trans, Asura_Camera::GetPosition().x, Asura_Camera::GetPosition().y,
                                   Asura_Camera::GetPosition().z);
                        PSMTXConcat(Asura_GX::s_xViewMatrix, trans, mv);
                        GXLoadPosMtxImm(mv, 3);
                        GXBegin(GX_TRIANGLEFAN, GX_VTXFMT3, 4);
                        if ((iFace == 2 && Asura_Skybox::s_bBackTextureIsFrontUpsideDown) ||
                            (iFace == 4 && Asura_Skybox::s_bRightTextureIsLeftUpsideDown)) {
                            for (int iVertex = 0; iVertex < 4; iVertex++) {
                                GXPosition1x8(aaiFaceIndices[iFace][iVertex]);
                                GXColor1u32(0xffffffff);
                                GXTexCoord2f32(aafTexCoords[iVertex][0], 1.0f - aafTexCoords[iVertex][1]);
                            }
                        } else {
                            for (int iVertex = 0; iVertex < 4; iVertex++) {
                                GXPosition1x8(aaiFaceIndices[iFace][iVertex]);
                                GXColor1u32(0xffffffff);
                                GXTexCoord2f32(aafTexCoords[iVertex][0], aafTexCoords[iVertex][1]);
                            }
                        }
                        GXEnd();
                    }
                }
            }
        }
    }

    GXSetCurrentMtx(0);
    GXSetZScaleOffset(1.0f, 0.0f);
}
