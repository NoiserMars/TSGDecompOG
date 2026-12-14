// Wii half of the particle system: TEV set-up for particles, render states set before the particle passes, and the
// renderer. Renderer builds a camera-facing quad per particle and writes it straight to the GX FIFO, in the
// effect's outline colour or the particle's own colour.
#include "Simp_Wii_SpecialFX.h"
#include "Simp_Wii_TevHelpers.h"
#include "Asura_MemoryManagement_System.h"
#include "Asura_RGBA.h"
#include "Asura_PFX_Templates.h"
#include "Simp_PFX_Effect.h"
#include "Asura_Render.h"
#include "Asura_RenderStates.h"
#include "Asura_Camera.h"
#include "Asura_Maths.h"
#include "Asura_Maths_Scalar.h"
#include "Asura_Random.h"
#include "Asura_Timers.h"
#include "Asura_GX.h"
#include "Asura_Vector_2.h"
#include "Asura_RoundToInt.h"

static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
static Asura_RGBA SIMP_OUTLINE_COLOUR(0,0,0,1);
static Asura_RGBA SIMP_DARKEN_COLOUR(0,0,0,0.25f);
static TevDescriptor s_TevDesc_RenderNormal;

// A scale written on the left, for the colour graph's blend.
inline Asura_RGBA operator*(float fScale, const Asura_RGBA &xColour)
{
    return Asura_RGBA(xColour.m_fR * fScale, xColour.m_fG * fScale, xColour.m_fB * fScale, xColour.m_fA * fScale);
}

// The colour packed as 0xRRGGBBAA, one channel per statement.
inline unsigned int Asura_RGBA::ToUIntRGBA(bool bClamp) const
{
    unsigned int uColour;
    if (bClamp)
    {
        uColour = RoundToInt(255.0f * Asura_Maths::ClampToRange(m_fR, 0.0f, 1.0f)) << 8;
        uColour += RoundToInt(255.0f * Asura_Maths::ClampToRange(m_fG, 0.0f, 1.0f));
        uColour <<= 8;
        uColour += RoundToInt(255.0f * Asura_Maths::ClampToRange(m_fB, 0.0f, 1.0f));
        uColour <<= 8;
        uColour += RoundToInt(255.0f * Asura_Maths::ClampToRange(m_fA, 0.0f, 1.0f));
    }
    else
    {
        uColour = RoundToInt(255.0f * m_fR) << 8;
        uColour += RoundToInt(255.0f * m_fG);
        uColour <<= 8;
        uColour += RoundToInt(255.0f * m_fB);
        uColour <<= 8;
        uColour += RoundToInt(255.0f * m_fA);
    }
    return uColour;
}

// Texture frame shown at a given time. With a frame rate it runs over the particle's lifetime, looping or holding
// the last frame; otherwise it's the last frame whose time has been reached.
inline const Asura_PFX_TextureFrame *Asura_PFX_Particle_Template::GetTextureFrameAtTime(float fTime) const
{
    if (m_bUseFPS)
    {
        unsigned int uFrame = (int)(m_fFPS * (m_fMinLifetime * fTime));
        if (m_bLoopAnimation)
            return &m_pxTextureFrames[uFrame % m_uNumTextureFrames];
        return &m_pxTextureFrames[Asura_Maths::ClampToRange(uFrame, 0u, m_uNumTextureFrames - 1)];
    }
    for (unsigned int uFrame = m_uNumTextureFrames - 1; uFrame; uFrame--)
    {
        if (m_pxTextureFrames[uFrame].m_fTime <= fTime)
            return &m_pxTextureFrames[uFrame];
    }
    return m_pxTextureFrames;
}

// Two stages: texture colour times vertex colour (with the vertex alpha), then the alpha texture's alpha.
void Asura_PFX_System::Platform_Initialise()
{
    s_TevDesc_RenderNormal.AddStage(TevStage(
        TevColourStage(GX_CC_ZERO,GX_CC_TEXC,GX_CC_RASC,GX_CC_ZERO),
        TevAlphaStage(GX_CA_ZERO,GX_CA_ZERO,GX_CA_ZERO,GX_CA_RASA),GX_TEXCOORD0,GX_TEXMAP0,GX_COLOR0A0));
    s_TevDesc_RenderNormal.AddStage(TevStage(
        TevColourStage(),
        TevAlphaStage(GX_CA_ZERO,GX_CA_TEXA,GX_CA_APREV,GX_CA_ZERO),GX_TEXCOORD0,GX_TEXMAP1,GX_COLOR_NULL,
        GX_TEV_SWAP0,GX_TEV_SWAP1));
    s_TevDesc_RenderNormal.SetNumColours(1);
    s_TevDesc_RenderNormal.SetNumTexGens(1);
    s_TevDesc_RenderNormal.SetPresentSwaps(0);
}

void Asura_PFX_System::Platform_Reset()
{
}

void Asura_PFX_System::Platform_Shutdown()
{
}

// Unlit vertex colours, then position, colour and texture coordinate per vertex. Depth test on, no depth
// writes, no culling, alpha test on.
void Asura_PFX_System::Platform_BeginRender()
{
    GXSetChanCtrl(GX_COLOR0,GX_FALSE,GX_SRC_REG,GX_SRC_VTX,0,GX_DF_NONE,GX_AF_NONE);
    GXSetChanCtrl(GX_ALPHA0,GX_FALSE,GX_SRC_REG,GX_SRC_VTX,0,GX_DF_NONE,GX_AF_NONE);

    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS,GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0,GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX0,GX_DIRECT);

    Asura_Render::CurrentStates.RequestZBufferEnabled(true);
    Asura_Render::CurrentStates.RequestZBufferWriteEnabled(false);
    Asura_Render::CurrentStates.RequestCullMode(ASURA_CULLMODE_NONE);
    Asura_Render::CurrentStates.RequestAlphaTest(true,10);
}

void Asura_PFX_System::Platform_EndRender()
{
}

bool Asura_PFX_System::Platform_SupportsHeatHaze()
{
    return false;
}

// Draws particles as quads from every camera that sees the effect. Outline draw: outline ID into the TEV constant
// colour, every vertex gets its tag colour. Otherwise per particle: colour (faded near and far from the camera),
// size, rotation, texture frame; quad stretched along its motion when motion blur is on.
void Asura_PFX_Effect::Platform_RenderParticles(const Asura_PFX_Particle *pxParticles, unsigned int uNumParticles,
                                                const Asura_PFX_Particle_Template *pxTemplate,
                                                const Asura_RGBA &xLightColour) const
{
    if (!uNumParticles)
        return;

    if (!pxTemplate || !pxParticles)
        return;

    const Simp_PFX_Effect *pSimpsonsEffect = 0;
    unsigned int uID;

    if (m_usPFXFlags & 0x2000)
    {
        pSimpsonsEffect = (const Simp_PFX_Effect *)this;

        Asura_Render::CurrentStates.RequestTextureIndex(0, pxTemplate->m_iTextureHandle);

        GXSetNumTevStages(2);

        GXSetTevSwapMode(GX_TEVSTAGE0, GX_TEV_SWAP0, GX_TEV_SWAP0);

        uID = pSimpsonsEffect->GetOutlineID((unsigned int)pxTemplate);
        Simp_Wii_SpecialFX::s_uCurrentDynamicID = uID >> 8;
        _GXColor xDynID = {0, 0, (unsigned char)((Simp_Wii_SpecialFX::s_uCurrentDynamicID << 4) & 0x70), 0};

        GXSetTevKColor(GX_KCOLOR1, xDynID);
        GXSetTevKColorSel(GX_TEVSTAGE0, GX_TEV_KCSEL_K1);

        GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
        GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_KONST);
        GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);

        GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_TEXA);
        GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);

        if (Asura_GX::IsAlphaTextureLoaded())
        {
            GXSetTevSwapMode(GX_TEVSTAGE1, GX_TEV_SWAP0, GX_TEV_SWAP1);
            GXSetTevOrder(GX_TEVSTAGE1, GX_TEXCOORD0, GX_TEXMAP1, GX_COLOR0A0);
            GXSetTevColorIn(GX_TEVSTAGE1, GX_CC_RASC, GX_CC_ZERO, GX_CC_ZERO, GX_CC_CPREV);
            GXSetTevColorOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
            GXSetTevAlphaIn(GX_TEVSTAGE1, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_TEXA);
            GXSetTevAlphaOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
        }
        else
        {
            GXSetTevSwapMode(GX_TEVSTAGE1, GX_TEV_SWAP0, GX_TEV_SWAP0);
            GXSetTevOrder(GX_TEVSTAGE1, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR0A0);
            GXSetTevColorIn(GX_TEVSTAGE1, GX_CC_RASC, GX_CC_ZERO, GX_CC_ZERO, GX_CC_CPREV);
            GXSetTevColorOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
            GXSetTevAlphaIn(GX_TEVSTAGE1, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO);

            GXSetTevAlphaOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ADDHALF, GX_CS_SCALE_2, GX_TRUE, GX_TEVPREV);
        }

        Asura_Render::CurrentStates.RequestAlphaTest(true, 10);
        Asura_Render::CurrentStates.RequestTranslucencyMode(ASURA_TRANSLUCENCY_OFF);
        Asura_Render::CurrentStates.RequestZBufferWriteEnabled(true);
    }
    else
    {
        Asura_Render::CurrentStates.RequestTextureIndex(0, pxTemplate->m_iTextureHandle);

        s_TevDesc_RenderNormal.SetNumStages(Asura_GX::IsAlphaTextureLoaded() ? 2 : 1);
        s_TevDesc_RenderNormal.Dispatch();

        Asura_Render::CurrentStates.RequestTranslucencyMode(pxTemplate->m_eTranslucency);
        Asura_Render::CurrentStates.RequestZBufferWriteEnabled(pxTemplate->m_eTranslucency == ASURA_TRANSLUCENCY_OFF);
        Asura_Render::CurrentStates.RequestAlphaTest(pxTemplate->m_eTranslucency == ASURA_TRANSLUCENCY_OFF, 10);
    }

    if (m_usPFXFlags & 0x800)
    {
        Asura_Render::CurrentStates.RequestZBufferCompareMode(ASURA_ZBUFFERCMP_ALWAYS);
    }
    else
    {
        Asura_Render::CurrentStates.RequestZBufferCompareMode(ASURA_ZBUFFERCMP_LESSEQUAL);
    }

    Asura_Vector_3 axVertices[4];
    unsigned int uDiffuse;
    bool bCycleID = false;
    unsigned int uParticlePaletteEntry;

    if (pSimpsonsEffect)
    {
        uDiffuse = Simp_Wii_SpecialFX::GetEncodedTagColour(uID, false);

        Asura_RGBA xColour = pxTemplate->m_xColour.GetValueAtTime_Discrete(0.0f);
        uParticlePaletteEntry = (unsigned int)(xColour.m_fR * 255.0f);

        uDiffuse |= uParticlePaletteEntry << 24;
        bCycleID = pSimpsonsEffect->m_eOutlineStyle == SIMP_PFX_OUTLINE_PARTICLE_ID;
    }

    for (int iCam = 0; iCam < Asura_Camera::GetNumberOfCameras(); iCam++)
    {
        if (Asura_Camera::IsCameraActive(iCam) && (m_ucCameraFlags & (1 << iCam)))
        {
            Asura_Camera::SetCameraIndex(iCam);
            Asura_Render::ApplyCameraSettings();

            const Asura_Vector_3 &xCameraPosition = Asura_Camera::GetPosition();

            Asura_Vector_2 axTexCoords[4];

            for (unsigned int uParticle = 0; uParticle < uNumParticles; uParticle++)
            {
                const Asura_PFX_Particle &xParticle = pxParticles[uParticle];
                Asura_Vector_3 xPosition = xParticle.m_xPosition;

                if (m_usPFXFlags & 0x400)
                    xPosition += xCameraPosition;

                Asura_RGBA xColour = pxTemplate->m_xColour.GetValueAtTime_Discrete(xParticle.m_fAge);
                if (pxTemplate->m_bUseLighting)
                {
                    xColour.m_fR *= xLightColour.m_fR;
                    xColour.m_fG *= xLightColour.m_fG;
                    xColour.m_fB *= xLightColour.m_fB;
                }

                if (pxTemplate->m_bNearCameraFade || pxTemplate->m_bFarCameraFade)
                {
                    float fDist = (xCameraPosition - xPosition).Magnitude();

                    if (fDist < pxTemplate->m_fNearFadeDistance && pxTemplate->m_bNearCameraFade)
                    {
                        xColour.m_fA *= (fDist - pxTemplate->m_fNearZeroDistance) /
                                        (pxTemplate->m_fNearFadeDistance - pxTemplate->m_fNearZeroDistance);
                    }

                    if (fDist > pxTemplate->m_fFarFadeDistance && pxTemplate->m_bFarCameraFade)
                    {
                        xColour.m_fA *= (fDist - pxTemplate->m_fFarZeroDistance) /
                                        (pxTemplate->m_fFarFadeDistance - pxTemplate->m_fFarZeroDistance);
                    }
                }

                if (xColour.m_fA <= 0.0f)
                    continue;

                float fSize = pxTemplate->m_xSize.GetValueAtTime_Discrete(xParticle.m_fAge);
                if (pxTemplate->m_bUseSizeScale)
                {
                    fSize *= GetSizeScale();
                }

                fSize *= 1.0f - xParticle.m_fSeed *
                                    pxTemplate->m_xSizeVariation.GetValueAtTime_Discrete(xParticle.m_fAge);
                float fAgeInSeconds = xParticle.m_fAge *
                                      pxTemplate->GetLifetimeFromSeed(xParticle.m_fSeed);
                float fLength = Asura_Maths::Min(pxTemplate->m_fBlurLength, fAgeInSeconds);
                Asura_Vector_3 xPrevPosition = xPosition - xParticle.m_xVelocity * fLength;

                Asura_Vector_3 xDeltaX;
                Asura_Vector_3 xDeltaY;

                float fTheta;

                if (pxTemplate->m_bFixedRotation)
                {
                    fTheta = Asura_Maths::DegToRad(pxTemplate->m_fFixedRotation);
                    if (pxTemplate->m_uNumFixedRotations > 1)
                    {
                        int iRotation = (int)(xParticle.m_fSeed * pxTemplate->m_uNumFixedRotations);
                        fTheta += (2.0f * (3.1415927f * iRotation)) / pxTemplate->m_uNumFixedRotations;
                    }
                }
                else if (pxTemplate->m_b3DRotation || !pxTemplate->m_bUseMotionBlur)
                {
                    if (pxTemplate->m_bUseRandomRotation)
                    {
                        fTheta = 2.0f * (3.1415927f * (Asura_Timers::GetGameTimeScale() == 0.0f ? 0.0f
                                                                                             : Asura_Random::GetFloat()));
                    }
                    else
                    {
                        fTheta = 2.0f * (3.1415927f * (xParticle.m_fSeed +
                                                       pxTemplate->m_xRotation.GetValueAtTime_Discrete(
                                                           xParticle.m_fAge)));
                    }

                    if (pxTemplate->m_bMirrorRotation)
                    {
                        if (*(const int *)&xParticle.m_fSeed % 2)
                            fTheta = -fTheta;
                    }
                }

                const Asura_Matrix_3x3 *pxOrientation = GetOrientation();
                if (pxTemplate->m_b3DRotation)
                {
                    Asura_Euler_3 xEuler(fTheta, fTheta, 0.0f);
                    Asura_Matrix_3x3 xMatrix;
                    xEuler.ToMatrix(xMatrix);
                    xDeltaX = Asura_Vector_3(xMatrix.e11, xMatrix.e21, xMatrix.e31) * fSize;
                    xDeltaY = Asura_Vector_3(xMatrix.e12, xMatrix.e22, xMatrix.e32) * fSize;
                }
                else if (pxTemplate->m_bAlignEffectX && pxOrientation)
                {
                    xDeltaX = Asura_Vector_3(pxOrientation->e12, pxOrientation->e22, pxOrientation->e32) * fSize;
                    xDeltaY = Asura_Vector_3(pxOrientation->e13, pxOrientation->e23, pxOrientation->e33) * fSize;
                }
                else if (pxTemplate->m_bAlignEffectY && pxOrientation)
                {
                    xDeltaX = Asura_Vector_3(pxOrientation->e11, pxOrientation->e21, pxOrientation->e31) * fSize;
                    xDeltaY = Asura_Vector_3(pxOrientation->e13, pxOrientation->e23, pxOrientation->e33) * fSize;
                }
                else if (pxTemplate->m_bAlignEffectZ && pxOrientation)
                {
                    xDeltaX = Asura_Vector_3(pxOrientation->e11, pxOrientation->e21, pxOrientation->e31) * fSize;
                    xDeltaY = Asura_Vector_3(pxOrientation->e12, pxOrientation->e22, pxOrientation->e32) * fSize;
                }
                else if (pxTemplate->m_bBillboardJustY && pxOrientation)
                {
                    const Asura_Matrix_3x3 &xCameraOrientation = Asura_Camera::GetOrientation();
                    xDeltaX = Asura_Vector_3(xCameraOrientation.e11, xCameraOrientation.e21, xCameraOrientation.e31) *
                              fSize;
                    xDeltaY = Asura_Vector_3(pxOrientation->e13, pxOrientation->e23, pxOrientation->e33) * fSize;
                }
                else if (pxTemplate->m_bBillboardJustX && pxOrientation)
                {
                    const Asura_Matrix_3x3 &xCameraOrientation = Asura_Camera::GetOrientation();
                    xDeltaX = Asura_Vector_3(pxOrientation->e12, pxOrientation->e22, pxOrientation->e32) * fSize;
                    xDeltaY = Asura_Vector_3(xCameraOrientation.e12, xCameraOrientation.e22, xCameraOrientation.e32) *
                              fSize;
                }
                else
                {
                    const Asura_Matrix_3x3 &xCameraOrientation = Asura_Camera::GetOrientation();
                    xDeltaX = Asura_Vector_3(xCameraOrientation.e11, xCameraOrientation.e21, xCameraOrientation.e31) *
                              fSize;
                    xDeltaY = Asura_Vector_3(xCameraOrientation.e12, xCameraOrientation.e22, xCameraOrientation.e32) *
                              fSize;
                }

                const Asura_PFX_TextureFrame *pxTextureFrame;
                const Asura_PFX_TextureFrame *pxTextureFrame2;
                float fWeight;
                if (pxTemplate->m_bCrossfadeTextureFrames)
                {
                    pxTemplate->GetTextureFramesForCrossfadeAtTime(xParticle.m_fAge, pxTextureFrame,
                                                                   pxTextureFrame2, fWeight);
                    int iWeight = RoundToInt(255.0f * fWeight);
                }
                else
                {
                    pxTextureFrame = pxTemplate->GetTextureFrameAtTime(xParticle.m_fAge);
                    pxTextureFrame2 = 0;
                }

                if (pxTemplate->m_bUseUVAsAspect)
                {
                    float fDU = pxTextureFrame->m_afTextureUVs[2] - pxTextureFrame->m_afTextureUVs[0];
                    float fDV = pxTextureFrame->m_afTextureUVs[3] - pxTextureFrame->m_afTextureUVs[1];
                    float fAspect = fDV ? fDU / fDV : 1.0f;
                    xDeltaX *= fAspect;
                }

                if (pxTemplate->m_bUseMotionBlur)
                {
                    Asura_Vector_3 xBeta;

                    xBeta = xPosition - xPrevPosition;
                    if (xBeta.MagnitudeSquared() > 0.1f * 0.1f)
                    {
                        xBeta.Normalise();
                        xBeta *= 0.1f;
                    }

                    if (Asura_Maths::Abs(xBeta * xDeltaX) > Asura_Maths::Abs(xBeta * xDeltaY))
                    {
                        if (xBeta * xDeltaX > 0.0f)
                        {
                            axVertices[0] = xPrevPosition - xBeta - xDeltaX - xDeltaY;
                            axVertices[1] = xPosition + xBeta + xDeltaX - xDeltaY;
                            axVertices[2] = xPosition + xBeta + xDeltaX + xDeltaY;
                            axVertices[3] = xPrevPosition - xBeta - xDeltaX + xDeltaY;
                        }
                        else
                        {
                            axVertices[0] = xPosition + xBeta - xDeltaX - xDeltaY;
                            axVertices[1] = xPrevPosition - xBeta + xDeltaX - xDeltaY;
                            axVertices[2] = xPrevPosition - xBeta + xDeltaX + xDeltaY;
                            axVertices[3] = xPosition + xBeta - xDeltaX + xDeltaY;
                        }
                    }
                    else
                    {
                        if (xBeta * xDeltaY > 0.0f)
                        {
                            axVertices[0] = xPrevPosition - xBeta - xDeltaX - xDeltaY;
                            axVertices[1] = xPrevPosition - xBeta + xDeltaX - xDeltaY;
                            axVertices[2] = xPosition + xBeta + xDeltaX + xDeltaY;
                            axVertices[3] = xPosition + xBeta - xDeltaX + xDeltaY;
                        }
                        else
                        {
                            axVertices[0] = xPosition + xBeta - xDeltaX - xDeltaY;
                            axVertices[1] = xPosition + xBeta + xDeltaX - xDeltaY;
                            axVertices[2] = xPrevPosition - xBeta + xDeltaX + xDeltaY;
                            axVertices[3] = xPrevPosition - xBeta - xDeltaX + xDeltaY;
                        }
                    }
                }
                else if (fTheta != 0.0f)
                {
                    float fSin = sinf(fTheta);
                    float fCos = cosf(fTheta);

                    Asura_Vector_3 xCosDeltaX = xDeltaX * fCos;
                    Asura_Vector_3 xSinDeltaX = xDeltaX * fSin;
                    Asura_Vector_3 xCosDeltaY = xDeltaY * fCos;
                    Asura_Vector_3 xSinDeltaY = xDeltaY * fSin;

                    axVertices[0] = xPosition + (-xCosDeltaX + xSinDeltaX) + (-xSinDeltaY - xCosDeltaY);
                    axVertices[1] = xPosition + (xCosDeltaX + xSinDeltaX) + (xSinDeltaY - xCosDeltaY);
                    axVertices[2] = xPosition + (xCosDeltaX - xSinDeltaX) + (xSinDeltaY + xCosDeltaY);
                    axVertices[3] = xPosition + (-xCosDeltaX - xSinDeltaX) + (-xSinDeltaY + xCosDeltaY);
                }
                else
                {
                    axVertices[0] = xPosition - xDeltaX - xDeltaY;
                    axVertices[1] = xPosition + xDeltaX - xDeltaY;
                    axVertices[2] = xPosition + xDeltaX + xDeltaY;
                    axVertices[3] = xPosition - xDeltaX + xDeltaY;
                }

                unsigned int uTexOrient = 0;
                if (pxTemplate->m_bRandomTextureOrient)
                {
                    uTexOrient = (int)(4.0f * xParticle.m_fSeed);
                }

                switch (uTexOrient)
                {
                case 0:
                case 1:
                    axTexCoords[0].x = axTexCoords[3].x = pxTextureFrame->m_afTextureUVs[0];
                    axTexCoords[1].x = axTexCoords[2].x = pxTextureFrame->m_afTextureUVs[2];
                    break;
                default:
                    axTexCoords[0].x = axTexCoords[3].x = pxTextureFrame->m_afTextureUVs[2];
                    axTexCoords[1].x = axTexCoords[2].x = pxTextureFrame->m_afTextureUVs[0];
                    break;
                }

                switch (uTexOrient)
                {
                case 0:
                case 3:
                    axTexCoords[0].y = axTexCoords[1].y = pxTextureFrame->m_afTextureUVs[1];
                    axTexCoords[2].y = axTexCoords[3].y = pxTextureFrame->m_afTextureUVs[3];
                    break;
                default:
                    axTexCoords[0].y = axTexCoords[1].y = pxTextureFrame->m_afTextureUVs[3];
                    axTexCoords[2].y = axTexCoords[3].y = pxTextureFrame->m_afTextureUVs[1];
                    break;
                }

                if (pSimpsonsEffect)
                {
                    if (bCycleID)
                    {
                        uDiffuse = Simp_Wii_SpecialFX::GetEncodedTagColour(uID + uParticle * 2, false);
                        uDiffuse |= uParticlePaletteEntry << 24;
                    }
                }
                else
                {
                    uDiffuse = xColour.ToUIntRGBA(true);
                }

                GXBegin(GX_TRIANGLEFAN, GX_VTXFMT3, 4);
                GXPosition3f32(axVertices[0].x, axVertices[0].y, axVertices[0].z);
                GXColor1u32(uDiffuse);
                GXTexCoord2f32(axTexCoords[0].x, axTexCoords[0].y);

                GXPosition3f32(axVertices[1].x, axVertices[1].y, axVertices[1].z);
                GXColor1u32(uDiffuse);
                GXTexCoord2f32(axTexCoords[1].x, axTexCoords[1].y);

                GXPosition3f32(axVertices[2].x, axVertices[2].y, axVertices[2].z);
                GXColor1u32(uDiffuse);
                GXTexCoord2f32(axTexCoords[2].x, axTexCoords[2].y);

                GXPosition3f32(axVertices[3].x, axVertices[3].y, axVertices[3].z);
                GXColor1u32(uDiffuse);
                GXTexCoord2f32(axTexCoords[3].x, axTexCoords[3].y);
                GXEnd();
            }

            Asura_Render::AddToParticlesRendered(uNumParticles);
            Asura_Render::AddToTrianglesRendered(uNumParticles * 2, 9);
        }
    }

    GXFlush();
}
