// Wii side of the special effects: outline lines from frame copies (colour, depth, tag buffer), glow pass,
// translucent pass for hierarchies and skins, tagged environment.
#include "Asura_MemoryManagement_System.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Asura_RGBA.h"

// Outline and darken colours for the special effects.
static Asura_RGBA SIMP_OUTLINE_COLOUR(0.0f, 0.0f, 0.0f, 1.0f);
static Asura_RGBA SIMP_DARKEN_COLOUR(0.0f, 0.0f, 0.0f, 0.25f);

#include "Simp_SpecialFX.h"
#include "Simp_Wii_SpecialFX.h"
#include "Simp_Wii_TevHelpers.h"
#include "RVL_OS.h"
#include "Asura_ResourceAllocator.h"
#include "Asura_Mem.h"
#include "Asura_Maths.h"
#include "Asura_GX.h"
#include "Asura_GX_Environment.h"
#include "Asura_GX_Texture_Management.h"
#include "Asura_TextureManagement.h"
#include "Asura_Material.h"
#include "Asura_TextureAnimation.h"
#include "Asura_Render.h"
#include "Asura_RenderStates.h"
#include "Asura_Camera.h"
#include "Asura_Module.h"
#include "Asura_Animation.h"
#include "Asura_Hierarchy.h"
#include "Asura_Chunk_Hierarchy.h"
#include "Asura_Skybox.h"
#include "Asura_SpecialFX_System.h"
#include "Asura_CommandConsole.h"
#include "Simp_SortedRender.h"

extern "C" void *memalign(unsigned long ulAlignment, unsigned long ulSize);
extern "C" void free(void *pvMemory);

// Allocates a block on the given alignment.
inline void *Asura_AllocateAlign(unsigned int bytes, ASURA_ALIGN_ID eAlign)
{
    void *pvMem = memalign(eAlign, bytes);
    return pvMem;
}

// Frees a block from Asura_AllocateAlign.
inline void Asura_DeallocateAlign(void *pvMem)
{
    free(pvMem);
}

// Frame copies. Tag buffer (8-bit colour index), colour copy, depth copy, depth-to-fade lookup, glow buffer and the
// palette's colours.
static char *g_pcRBuffer;
static unsigned int *g_puRGBABuffer;
static unsigned short *g_pusZBuffer;
static unsigned char *g_pucZMappingBuffer;
static unsigned char *g_pucGlowBuffer;
static unsigned short *g_pusSimpsonsPaletteBuffer;
// Texture matrices: one-texel offsets for the outline test, the unit matrix, and the glow blur taps.
static Mtx g_xTexMtx1;
static Mtx g_xTexMtx2;
static Mtx g_xMtxUnit;
static Mtx g_xTexBlurs[12];
static GXTexObj g_xRTexObj;
static GXTexObj g_xRGBATexObj;
static GXTexObj g_xZTexObj;
static GXTexObj g_xZMappingTexObj;
static GXTexObj g_xGlowTexObj;
// Colour lookup table for the tag buffer.
GXTlutObj Simp_Wii_SpecialFX::g_xSimpsonsPaletteTlutObj;
static int g_iGradientGBTexture = -1;
// Console-tunable settings.
static float dbg_fBlurWidth = 2.0f;
static bool dbg_bRenderFrameCopy = false;
static bool dbg_bRenderGlowPass = true;
static bool g_bRequireGlowPass = false;
static bool dbg_bShowOutlineMask = false;
static bool dbg_bDisabledFilteredTextures = false;
static bool dbg_bDisableSecondPass = false;
static bool dbg_bDepthFadeLines = true;
static bool dbg_bMaskLines = true;
static unsigned int dbg_ucMaskThreshold = 0x80;
static bool dbg_bForceFadingOutFlag = true;
static float dbg_fGlowIntensity = 2.0f;
static bool dbg_bDisplayGlowMask = false;
static bool dbg_bDisableTranslucentObjects = false;
// TEV set-ups for the full-screen passes.
static TevDescriptor s_TevDesc_RenderGlow;
static TevDescriptor s_TevDesc_CreateGlowTex;
static TevDescriptor s_TevDesc_DebugGlowTex;
static TevDescriptor s_TevDesc_DebugRenderLines;
static TevDescriptor s_TevDesc_ColouriseScreen;
static TevDescriptor s_TevDesc_ClearScreen;

static void TCPackTile_I8(unsigned char *pucSrc, unsigned int uTileX, unsigned int uTileY, unsigned char *pucDst);
static void RenderTaggedStrip(const Asura_GX_Env_Tristrip *pxStrip);

// The project's vertex formats: tagged environment vertices and 2-D quads.
static void SetupVtxFormat()
{
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    if (Asura_GX_Environment::s_uExportFlags & 2)
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_NRM, GX_NRM_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGB, GX_RGB565, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_S16, 10);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX1, GX_TEX_ST, GX_U8, 0);
    GXSetVtxAttrFmt(GX_VTXFMT4, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT4, GX_VA_NRM, GX_NRM_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT4, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetVtxAttrFmt(GX_VTXFMT4, GX_VA_CLR1, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetVtxAttrFmt(GX_VTXFMT4, GX_VA_TEX0, GX_TEX_ST, GX_S16, 10);
}

// Allocates the frame copies, builds the palette and the depth fade lookup, sets up the texture matrices and the
// TEV set-up for every pass, and registers the console settings.
void Simp_SpecialFX::Platform_Initialise()
{
    unsigned char *pucDest;
    unsigned char *pucTempBuffer;
    unsigned int uHeight = Asura_GX::GetScreenHeight() +
                           ((Asura_GX::GetScreenHeight() & 31) ? 32 - (Asura_GX::GetScreenHeight() & 31) : 0);
    unsigned int uHalfHeight = (Asura_GX::GetScreenHeight() >> 1) +
                               (((Asura_GX::GetScreenHeight() >> 1) & 31) ? 32 - ((Asura_GX::GetScreenHeight() >> 1) & 31) : 0);
    g_pcRBuffer = (char *)Asura_AllocateAlign(GXGetTexBufferSize(640, uHeight, 9, GX_FALSE, 0), ASURA_ALIGN_32_BYTE);
    g_puRGBABuffer = (unsigned int *)Asura_AllocateAlign(GXGetTexBufferSize(640, uHeight, 5, GX_FALSE, 0), ASURA_ALIGN_32_BYTE);
    g_pusZBuffer = (unsigned short *)Asura_AllocateAlign(640 * 2 * uHeight, ASURA_ALIGN_32_BYTE);
    g_pucZMappingBuffer = (unsigned char *)Asura_AllocateAlign(256 * 256, ASURA_ALIGN_32_BYTE);
    g_pucGlowBuffer = (unsigned char *)Asura_AllocateAlign(uHalfHeight * 320 * sizeof(unsigned short), ASURA_ALIGN_32_BYTE);
    g_pusSimpsonsPaletteBuffer = (unsigned short *)Asura_AllocateAlign(256 * 2, ASURA_ALIGN_32_BYTE);
    GXInitTexObjCI(&g_xRTexObj, g_pcRBuffer, 640, Asura_GX::GetScreenHeight(), GX_TF_C8, GX_CLAMP, GX_CLAMP, GX_FALSE, 0);
    for (unsigned int uIndex = 0; uIndex < 256; ++uIndex) {
        unsigned int uARGB = s_auPalette[uIndex];
        g_pusSimpsonsPaletteBuffer[uIndex] = ((uARGB >> 8) & 0xF800) | ((uARGB >> 5) & 0x7E0) | ((uARGB >> 3) & 0x1F);
    }
    DCFlushRange(g_pusSimpsonsPaletteBuffer, 512);
    GXInitTlutObj(&Simp_Wii_SpecialFX::g_xSimpsonsPaletteTlutObj, g_pusSimpsonsPaletteBuffer, GX_TL_RGB565, 256);
    GXInitTexObj(&g_xRGBATexObj, g_puRGBABuffer, 640, Asura_GX::GetScreenHeight(), GX_TF_RGB5A3, GX_CLAMP, GX_CLAMP, GX_FALSE);
    GXInitTexObj(&g_xZTexObj, g_pusZBuffer, 640, Asura_GX::GetScreenHeight(), GX_TF_IA8, GX_CLAMP, GX_CLAMP, GX_FALSE);
    GXInitTexObj(&g_xZMappingTexObj, g_pucZMappingBuffer, 256, 256, GX_TF_I8, GX_CLAMP, GX_CLAMP, GX_FALSE);
    GXInitTexObj(&g_xGlowTexObj, g_pucGlowBuffer, 320, Asura_GX::GetScreenHeight() >> 1, GX_TF_IA8, GX_CLAMP, GX_CLAMP, GX_FALSE);
    GXInitTexObjLOD(&g_xRTexObj, GX_NEAR, GX_NEAR, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);
    GXInitTexObjLOD(&g_xRGBATexObj, GX_NEAR, GX_NEAR, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);
    GXInitTexObjLOD(&g_xZTexObj, GX_NEAR, GX_NEAR, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);
    GXInitTexObjLOD(&g_xZMappingTexObj, GX_NEAR, GX_NEAR, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);
    GXInitTexObjLOD(&g_xGlowTexObj, GX_LINEAR, GX_LINEAR, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);

    // Depth fade lookup. Maps each 16-bit depth (high byte by row, low byte by column) to a fade from the world depth.
    pucTempBuffer = (unsigned char *)Asura_AllocateAlign(256 * 256, ASURA_ALIGN_32_BYTE);
    for (unsigned int uY = 0; uY < 256; ++uY) {
        pucDest = &pucTempBuffer[uY * 256];
        for (unsigned int uX = 0; uX < 256; ++uX) {
            float fScreenZ = (float)(0xFFFF - (unsigned short)(uX + uY * 256)) * (1.0f / 65535.0f);
            float fWorldZ = 500.0f / (0.25f + 1999.75f * fScreenZ);
            float fDelta = fWorldZ / 150.0f;
            unsigned char ucValue = (unsigned char)(255.0f * Asura_Maths::ClampToRange(fDelta, 0.0f, 1.0f));
            *pucDest++ = ucValue;
        }
    }
    pucDest = g_pucZMappingBuffer;
    Asura_Mem::Set(g_pucZMappingBuffer, 0, 256 * 256);
    for (unsigned int uTileRow = 0; uTileRow < 64; ++uTileRow) {
        for (unsigned int uTileCol = 0; uTileCol < 32; ++uTileCol) {
            TCPackTile_I8(pucTempBuffer, uTileCol * 8, uTileRow * 4, pucDest);
            pucDest += 32;
        }
    }
    DCFlushRange(g_pucZMappingBuffer, 256 * 256);
    Asura_DeallocateAlign(pucTempBuffer);

    PSMTXIdentity(g_xMtxUnit);
    PSMTXIdentity(g_xTexMtx1);
    g_xTexMtx1[0][3] = 1.0f / 640.0f;
    PSMTXIdentity(g_xTexMtx2);
    g_xTexMtx2[1][3] = -1.0f / (float)Asura_GX::GetScreenHeight();
    PSMTXIdentity(g_xTexBlurs[0]);
    PSMTXIdentity(g_xTexBlurs[1]);
    PSMTXIdentity(g_xTexBlurs[2]);
    PSMTXIdentity(g_xTexBlurs[3]);
    PSMTXIdentity(g_xTexBlurs[4]);
    PSMTXIdentity(g_xTexBlurs[5]);
    PSMTXIdentity(g_xTexBlurs[6]);
    PSMTXIdentity(g_xTexBlurs[7]);
    PSMTXIdentity(g_xTexBlurs[8]);
    PSMTXIdentity(g_xTexBlurs[9]);
    PSMTXIdentity(g_xTexBlurs[10]);
    PSMTXIdentity(g_xTexBlurs[11]);
    g_xTexBlurs[0][0][3] = dbg_fBlurWidth / 640.0f;
    g_xTexBlurs[6][1][3] = dbg_fBlurWidth / 640.0f;
    g_xTexBlurs[1][0][3] = -(dbg_fBlurWidth / 640.0f);
    g_xTexBlurs[2][0][3] = 2.0f * (dbg_fBlurWidth / 640.0f);
    g_xTexBlurs[3][0][3] = 2.0f * -(dbg_fBlurWidth / 640.0f);
    g_xTexBlurs[4][0][3] = 3.0f * (dbg_fBlurWidth / 640.0f);
    g_xTexBlurs[5][0][3] = 3.0f * -(dbg_fBlurWidth / 640.0f);
    g_xTexBlurs[7][1][3] = -(dbg_fBlurWidth / 640.0f);
    g_xTexBlurs[8][1][3] = 2.0f * (dbg_fBlurWidth / 640.0f);
    g_xTexBlurs[9][1][3] = 2.0f * -(dbg_fBlurWidth / 640.0f);
    g_xTexBlurs[10][1][3] = 3.0f * (dbg_fBlurWidth / 640.0f);
    g_xTexBlurs[11][1][3] = 3.0f * -(dbg_fBlurWidth / 640.0f);

    s_TevDesc_CreateGlowTex.Swap(GX_TEV_SWAP1) = TevSwap(GX_CH_ALPHA, GX_CH_GREEN, GX_CH_BLUE, GX_CH_RED);
    s_TevDesc_CreateGlowTex.Texture(GX_TEXMAP0) = &g_xRGBATexObj;
    s_TevDesc_CreateGlowTex.Texture(GX_TEXMAP1) = &g_xZTexObj;
    s_TevDesc_CreateGlowTex.Texture(GX_TEXMAP2) = &g_xZMappingTexObj;
    s_TevDesc_CreateGlowTex.AddIndirection(TevIndirection(GX_TEXCOORD0, GX_TEXMAP1));
    s_TevDesc_CreateGlowTex.AddTexgen(TexGen(GX_TEXCOORD0));
    s_TevDesc_CreateGlowTex.AddTexgen(TexGen(GX_TG_MTX2x4, GX_TG_TEX0, 30));
    s_TevDesc_CreateGlowTex.AddTexgen(TexGen(GX_TG_MTX2x4, GX_TG_TEX0, 33));
    s_TevDesc_CreateGlowTex.AddTexgen(TexGen(GX_TG_MTX2x4, GX_TG_TEX0, 36));
    s_TevDesc_CreateGlowTex.AddTexgen(TexGen(GX_TG_MTX2x4, GX_TG_TEX0, 39));
    s_TevDesc_CreateGlowTex.AddTexgen(TexGen(GX_TG_MTX2x4, GX_TG_TEX0, 42));
    s_TevDesc_CreateGlowTex.AddTexgen(TexGen(GX_TG_MTX2x4, GX_TG_TEX0, 45));
    s_TevDesc_CreateGlowTex.Matrix(GX_TEXMTX0) = &g_xTexBlurs[0];
    s_TevDesc_CreateGlowTex.Matrix(GX_TEXMTX1) = &g_xTexBlurs[1];
    s_TevDesc_CreateGlowTex.Matrix(GX_TEXMTX2) = &g_xTexBlurs[2];
    s_TevDesc_CreateGlowTex.Matrix(GX_TEXMTX3) = &g_xTexBlurs[3];
    s_TevDesc_CreateGlowTex.Matrix(GX_TEXMTX4) = &g_xTexBlurs[4];
    s_TevDesc_CreateGlowTex.Matrix(GX_TEXMTX5) = &g_xTexBlurs[5];
    s_TevDesc_CreateGlowTex.AddStage(TevStage(TevColourStage(GX_CC_TEXA, GX_CC_ZERO, GX_CC_KONST, GX_CC_ZERO, GX_TEVPREV, GX_TEV_COMP_R8_EQ, GX_TB_ZERO, GX_CS_SCALE_1, 1, GX_TEV_KCSEL_K0), TevAlphaStage(GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_TEVPREV, GX_TEV_ADD, GX_TB_ADDHALF, GX_CS_SCALE_2, 1, GX_TEV_KASEL_K0_A), GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL, GX_TEV_SWAP0, GX_TEV_SWAP1));
    s_TevDesc_CreateGlowTex.AddStage(TevStage(TevAlphaStage(GX_CA_TEXA, GX_CA_ZERO, GX_CA_ZERO, GX_CA_APREV, GX_TEVREG0, GX_TEV_SUB, GX_TB_ZERO, GX_CS_SCALE_1, 1, GX_TEV_KASEL_K0_A), TevStageIndirection(GX_INDTEXSTAGE0, GX_ITM_0), GX_TEXCOORD_NULL, GX_TEXMAP2, GX_COLOR_NULL, GX_TEV_SWAP0, GX_TEV_SWAP0));
    s_TevDesc_CreateGlowTex.AddStage(TevStage(TevColourStage(GX_CC_ZERO, GX_CC_A0, GX_CC_KONST, GX_CC_ZERO, GX_TEVREG0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, 1, GX_TEV_KCSEL_K0), TevAlphaStage(GX_CA_TEXA, GX_CA_ZERO, GX_CA_KONST, GX_CA_ZERO, GX_TEVPREV, GX_TEV_COMP_RGB8_EQ, GX_TB_ZERO, GX_CS_SCALE_1, 1, GX_TEV_KASEL_K0_A), GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL, GX_TEV_SWAP0, GX_TEV_SWAP1));
    s_TevDesc_CreateGlowTex.AddStage(TevStage(TevColourStage(GX_CC_ZERO, GX_CC_C0, GX_CC_C0, GX_CC_CPREV, GX_TEVREG0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, 1, GX_TEV_KCSEL_K0), TevAlphaStage(GX_CA_TEXA, GX_CA_ZERO, GX_CA_KONST, GX_CA_APREV, GX_TEVPREV, GX_TEV_COMP_RGB8_EQ, GX_TB_ZERO, GX_CS_SCALE_1, 1, GX_TEV_KASEL_K0_A), GX_TEXCOORD1, GX_TEXMAP0, GX_COLOR_NULL, GX_TEV_SWAP0, GX_TEV_SWAP1));
    s_TevDesc_CreateGlowTex.AddStage(TevStage(TevAlphaStage(GX_CA_TEXA, GX_CA_ZERO, GX_CA_KONST, GX_CA_APREV, GX_TEVPREV, GX_TEV_COMP_RGB8_EQ, GX_TB_ZERO, GX_CS_SCALE_1, 1, GX_TEV_KASEL_K0_A), GX_TEXCOORD2, GX_TEXMAP0, GX_COLOR_NULL, GX_TEV_SWAP0, GX_TEV_SWAP1));
    s_TevDesc_CreateGlowTex.AddStage(TevStage(TevAlphaStage(GX_CA_TEXA, GX_CA_ZERO, GX_CA_KONST, GX_CA_APREV, GX_TEVPREV, GX_TEV_COMP_RGB8_EQ, GX_TB_ZERO, GX_CS_SCALE_1, 1, GX_TEV_KASEL_K0_A), GX_TEXCOORD3, GX_TEXMAP0, GX_COLOR_NULL, GX_TEV_SWAP0, GX_TEV_SWAP1));
    s_TevDesc_CreateGlowTex.AddStage(TevStage(TevAlphaStage(GX_CA_TEXA, GX_CA_ZERO, GX_CA_KONST, GX_CA_APREV, GX_TEVPREV, GX_TEV_COMP_RGB8_EQ, GX_TB_ZERO, GX_CS_SCALE_1, 1, GX_TEV_KASEL_K0_A), GX_TEXCOORD4, GX_TEXMAP0, GX_COLOR_NULL, GX_TEV_SWAP0, GX_TEV_SWAP1));
    s_TevDesc_CreateGlowTex.AddStage(TevStage(TevAlphaStage(GX_CA_TEXA, GX_CA_ZERO, GX_CA_KONST, GX_CA_APREV, GX_TEVPREV, GX_TEV_COMP_RGB8_EQ, GX_TB_ZERO, GX_CS_SCALE_1, 1, GX_TEV_KASEL_K0_A), GX_TEXCOORD5, GX_TEXMAP0, GX_COLOR_NULL, GX_TEV_SWAP0, GX_TEV_SWAP1));
    s_TevDesc_CreateGlowTex.AddStage(TevStage(TevAlphaStage(GX_CA_TEXA, GX_CA_ZERO, GX_CA_KONST, GX_CA_APREV, GX_TEVPREV, GX_TEV_COMP_RGB8_EQ, GX_TB_ZERO, GX_CS_SCALE_1, 1, GX_TEV_KASEL_K0_A), GX_TEXCOORD6, GX_TEXMAP0, GX_COLOR_NULL, GX_TEV_SWAP0, GX_TEV_SWAP1));
    s_TevDesc_CreateGlowTex.AddStage(TevStage(TevColourStage(GX_CC_ZERO, GX_CC_APREV, GX_CC_C0, GX_CC_CPREV, GX_TEVPREV, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, 1, GX_TEV_KCSEL_K0), GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR_NULL, GX_TEV_SWAP0, GX_TEV_SWAP0));
    s_TevDesc_CreateGlowTex.Stage(GX_TEVSTAGE0).Colour().SetColourSel(GX_TEV_KCSEL_K1);
    s_TevDesc_CreateGlowTex.Stage(GX_TEVSTAGE2).Colour().SetColourSel(GX_TEV_KCSEL_K2);
    s_TevDesc_CreateGlowTex.Stage(GX_TEVSTAGE2).Alpha().SetAlphaSel(GX_TEV_KASEL_K0_R);
    s_TevDesc_CreateGlowTex.Stage(GX_TEVSTAGE3).Alpha().SetAlphaSel(GX_TEV_KASEL_K0_G);
    s_TevDesc_CreateGlowTex.Stage(GX_TEVSTAGE4).Alpha().SetAlphaSel(GX_TEV_KASEL_K0_G);
    s_TevDesc_CreateGlowTex.Stage(GX_TEVSTAGE5).Alpha().SetAlphaSel(GX_TEV_KASEL_K0_B);
    s_TevDesc_CreateGlowTex.Stage(GX_TEVSTAGE6).Alpha().SetAlphaSel(GX_TEV_KASEL_K0_B);
    s_TevDesc_CreateGlowTex.Stage(GX_TEVSTAGE7).Alpha().SetAlphaSel(GX_TEV_KASEL_K0_B);
    s_TevDesc_CreateGlowTex.Stage(GX_TEVSTAGE8).Alpha().SetAlphaSel(GX_TEV_KASEL_K0_B);
    s_TevDesc_CreateGlowTex.SetKonst(GX_KCOLOR0, dbg_fGlowIntensity / 7.0f, dbg_fGlowIntensity / 7.0f, dbg_fGlowIntensity / 7.0f, dbg_fGlowIntensity / 7.0f);
    s_TevDesc_CreateGlowTex.SetKonst(GX_KCOLOR1, 1.0f, 0.0f, 0.0f, 1.0f);
    s_TevDesc_CreateGlowTex.SetKonst(GX_KCOLOR2, 0.0f, 1.0f, 0.0f, 1.0f);
    s_TevDesc_RenderGlow.Swap(GX_TEV_SWAP1) = TevSwap(GX_CH_ALPHA, GX_CH_GREEN, GX_CH_BLUE, GX_CH_RED);
    s_TevDesc_RenderGlow.AddStage(TevStage(TevAlphaStage(GX_CA_ZERO, GX_CA_TEXA, GX_CA_KONST, GX_CA_ZERO, GX_TEVPREV, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, 1, GX_TEV_KASEL_K0_A), GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL, GX_TEV_SWAP0, GX_TEV_SWAP0));
    s_TevDesc_RenderGlow.AddStage(TevStage(TevAlphaStage(GX_CA_ZERO, GX_CA_TEXA, GX_CA_KONST, GX_CA_APREV, GX_TEVPREV, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, 1, GX_TEV_KASEL_K0_A), GX_TEXCOORD1, GX_TEXMAP0, GX_COLOR_NULL, GX_TEV_SWAP0, GX_TEV_SWAP0));
    s_TevDesc_RenderGlow.AddStage(TevStage(TevAlphaStage(GX_CA_ZERO, GX_CA_TEXA, GX_CA_KONST, GX_CA_APREV, GX_TEVPREV, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, 1, GX_TEV_KASEL_K0_A), GX_TEXCOORD2, GX_TEXMAP0, GX_COLOR_NULL, GX_TEV_SWAP0, GX_TEV_SWAP0));
    s_TevDesc_RenderGlow.AddStage(TevStage(TevAlphaStage(GX_CA_ZERO, GX_CA_TEXA, GX_CA_KONST, GX_CA_APREV, GX_TEVPREV, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, 1, GX_TEV_KASEL_K0_A), GX_TEXCOORD3, GX_TEXMAP0, GX_COLOR_NULL, GX_TEV_SWAP0, GX_TEV_SWAP0));
    s_TevDesc_RenderGlow.AddStage(TevStage(TevAlphaStage(GX_CA_ZERO, GX_CA_TEXA, GX_CA_KONST, GX_CA_APREV, GX_TEVPREV, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, 1, GX_TEV_KASEL_K0_A), GX_TEXCOORD4, GX_TEXMAP0, GX_COLOR_NULL, GX_TEV_SWAP0, GX_TEV_SWAP0));
    s_TevDesc_RenderGlow.AddStage(TevStage(TevAlphaStage(GX_CA_ZERO, GX_CA_TEXA, GX_CA_KONST, GX_CA_APREV, GX_TEVPREV, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, 1, GX_TEV_KASEL_K0_A), GX_TEXCOORD5, GX_TEXMAP0, GX_COLOR_NULL, GX_TEV_SWAP0, GX_TEV_SWAP0));
    s_TevDesc_RenderGlow.AddStage(TevStage(TevAlphaStage(GX_CA_ZERO, GX_CA_TEXA, GX_CA_KONST, GX_CA_APREV, GX_TEVPREV, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, 1, GX_TEV_KASEL_K0_A), GX_TEXCOORD6, GX_TEXMAP0, GX_COLOR_NULL, GX_TEV_SWAP0, GX_TEV_SWAP0));
    s_TevDesc_RenderGlow.AddStage(TevStage(TevAlphaStage(GX_CA_TEXA, GX_CA_ZERO, GX_CA_ZERO, GX_CA_APREV, GX_TEVPREV, GX_TEV_SUB, GX_TB_ZERO, GX_CS_SCALE_1, 1, GX_TEV_KASEL_K0_A), GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL, GX_TEV_SWAP0, GX_TEV_SWAP0));
    s_TevDesc_RenderGlow.AddStage(TevStage(TevColourStage(GX_CC_KONST, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_TEVPREV, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, 1, GX_TEV_KCSEL_K0), TevAlphaStage(GX_CA_ZERO, GX_CA_KONST, GX_CA_APREV, GX_CA_ZERO, GX_TEVPREV, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, 1, GX_TEV_KASEL_K0_A), GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR_NULL, GX_TEV_SWAP0, GX_TEV_SWAP0));
    s_TevDesc_RenderGlow.Texture(GX_TEXMAP0) = &g_xGlowTexObj;
    s_TevDesc_RenderGlow.AddTexgen(TexGen(GX_TEXCOORD0));
    s_TevDesc_RenderGlow.AddTexgen(TexGen(GX_TG_MTX2x4, GX_TG_TEX0, 30));
    s_TevDesc_RenderGlow.AddTexgen(TexGen(GX_TG_MTX2x4, GX_TG_TEX0, 33));
    s_TevDesc_RenderGlow.AddTexgen(TexGen(GX_TG_MTX2x4, GX_TG_TEX0, 36));
    s_TevDesc_RenderGlow.AddTexgen(TexGen(GX_TG_MTX2x4, GX_TG_TEX0, 39));
    s_TevDesc_RenderGlow.AddTexgen(TexGen(GX_TG_MTX2x4, GX_TG_TEX0, 42));
    s_TevDesc_RenderGlow.AddTexgen(TexGen(GX_TG_MTX2x4, GX_TG_TEX0, 45));
    s_TevDesc_RenderGlow.Matrix(GX_TEXMTX0) = &g_xTexBlurs[6];
    s_TevDesc_RenderGlow.Matrix(GX_TEXMTX1) = &g_xTexBlurs[7];
    s_TevDesc_RenderGlow.Matrix(GX_TEXMTX2) = &g_xTexBlurs[8];
    s_TevDesc_RenderGlow.Matrix(GX_TEXMTX3) = &g_xTexBlurs[9];
    s_TevDesc_RenderGlow.Matrix(GX_TEXMTX4) = &g_xTexBlurs[10];
    s_TevDesc_RenderGlow.Matrix(GX_TEXMTX5) = &g_xTexBlurs[11];
    s_TevDesc_RenderGlow.Stage(GX_TEVSTAGE0).Alpha().SetAlphaSel(GX_TEV_KASEL_K0_R);
    s_TevDesc_RenderGlow.Stage(GX_TEVSTAGE1).Alpha().SetAlphaSel(GX_TEV_KASEL_K0_G);
    s_TevDesc_RenderGlow.Stage(GX_TEVSTAGE2).Alpha().SetAlphaSel(GX_TEV_KASEL_K0_G);
    s_TevDesc_RenderGlow.Stage(GX_TEVSTAGE3).Alpha().SetAlphaSel(GX_TEV_KASEL_K0_B);
    s_TevDesc_RenderGlow.Stage(GX_TEVSTAGE4).Alpha().SetAlphaSel(GX_TEV_KASEL_K0_B);
    s_TevDesc_RenderGlow.Stage(GX_TEVSTAGE5).Alpha().SetAlphaSel(GX_TEV_KASEL_K0_B);
    s_TevDesc_RenderGlow.Stage(GX_TEVSTAGE6).Alpha().SetAlphaSel(GX_TEV_KASEL_K0_B);
    s_TevDesc_RenderGlow.Stage(GX_TEVSTAGE7).SetTexSwap(GX_TEV_SWAP1);
    s_TevDesc_RenderGlow.Stage(GX_TEVSTAGE8).Colour().SetColourSel(GX_TEV_KCSEL_K1);
    s_TevDesc_RenderGlow.Stage(GX_TEVSTAGE8).Alpha().SetAlphaSel(GX_TEV_KASEL_K1_A);
    s_TevDesc_RenderGlow.SetKonst(GX_KCOLOR0, dbg_fGlowIntensity / 7.0f, dbg_fGlowIntensity / 7.0f, dbg_fGlowIntensity / 7.0f, dbg_fGlowIntensity / 7.0f);
    s_TevDesc_DebugGlowTex.AddTexgen(TexGen(GX_TEXCOORD0));
    s_TevDesc_DebugGlowTex.Texture(GX_TEXMAP0) = &g_xGlowTexObj;
    s_TevDesc_DebugGlowTex.SetKonst(GX_KCOLOR0, 1.0f, 1.0f, 0.0f, 1.0f);
    s_TevDesc_DebugGlowTex.Swap(GX_TEV_SWAP1) = TevSwap(GX_CH_ALPHA, GX_CH_GREEN, GX_CH_BLUE, GX_CH_RED);
    s_TevDesc_DebugGlowTex.AddStage(TevStage(TevColourStage(GX_CC_ZERO, GX_CC_TEXC, GX_CC_KONST, GX_CC_ZERO, GX_TEVPREV, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, 1, GX_TEV_KCSEL_K0), GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL, GX_TEV_SWAP0, GX_TEV_SWAP1));
    s_TevDesc_DebugRenderLines.AddTexgen(TexGen(GX_TEXCOORD0));
    s_TevDesc_DebugRenderLines.Texture(GX_TEXMAP0) = &g_xRGBATexObj;
    s_TevDesc_DebugRenderLines.Swap(GX_TEV_SWAP1) = TevSwap(GX_CH_ALPHA, GX_CH_GREEN, GX_CH_BLUE, GX_CH_RED);
    s_TevDesc_DebugRenderLines.AddStage(TevStage(TevColourStage(GX_CC_TEXC, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_TEVPREV, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, 1, GX_TEV_KCSEL_K0), GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL, GX_TEV_SWAP0, GX_TEV_SWAP1));
    s_TevDesc_ClearScreen.SetNumColours(0);
    s_TevDesc_ClearScreen.SetNumTexGens(1);
    s_TevDesc_ClearScreen.SetPresentSwaps(0);
    s_TevDesc_ClearScreen.AddStage(TevStage(TevColourStage(GX_CC_KONST, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_TEVPREV, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, 1, GX_TEV_KCSEL_K0), GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR_NULL, GX_TEV_SWAP0, GX_TEV_SWAP0));
    s_TevDesc_ColouriseScreen.AddTexgen(TexGen(GX_TEXCOORD0));
    s_TevDesc_ColouriseScreen.Texture(GX_TEXMAP0) = &g_xRTexObj;
    s_TevDesc_ColouriseScreen.Tlut(GX_TLUT0) = &Simp_Wii_SpecialFX::g_xSimpsonsPaletteTlutObj;
    s_TevDesc_ColouriseScreen.AddStage(TevStage(TevColourStage(GX_CC_TEXC, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_TEVPREV, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, 1, GX_TEV_KCSEL_K0), GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL, GX_TEV_SWAP0, GX_TEV_SWAP0));

    Asura_GX::s_pfnVertexFormatSetupCB = SetupVtxFormat;
    Asura_GX::InitVertexFormats();
    Asura_CommandConsole::AddVar(L"Rendering.DebugRenderLines", &dbg_bRenderFrameCopy,
                                 Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Rendering.DisableFilteredTextures", &dbg_bDisabledFilteredTextures,
                                 Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Rendering.DisableSecondPass", &dbg_bDisableSecondPass,
                                 Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Rendering.DepthFadeLines", &dbg_bDepthFadeLines,
                                 Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Rendering.MaskLines", &dbg_bMaskLines, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Rendering.ShowOutlineMask", &dbg_bShowOutlineMask,
                                 Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Rendering.MaskThreshold", &dbg_ucMaskThreshold, 0, 255,
                                 Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Rendering.ForceFadeOutFlag", &dbg_bForceFadingOutFlag,
                                 Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Rendering.GlowBlurAmount", &dbg_fBlurWidth, 1.0f, 500.0f,
                                 Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Rendering.GlowIntensity", &dbg_fGlowIntensity, 0.0f, 5.0f,
                                 Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Rendering.ShowGlowMask", &dbg_bDisplayGlowMask,
                                 Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Rendering.DisableTranslucentObjects", &dbg_bDisableTranslucentObjects,
                                 Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Rendering.EnableGlowPass", &dbg_bRenderGlowPass,
                                 Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    g_iGradientGBTexture = Asura_Texture_Management::AddTextureWithResetGroup("gradientgb.tpl", 1, 0);
    Asura_GX_Env_Tristrip::s_pfnRenderStripCB = RenderTaggedStrip;
    Simp_Wii_SpecialFX::Initialize();
}

// Copies one 8x4 tile of the 256x256 8-bit image into the GX I8 tile layout.
static void TCPackTile_I8(unsigned char *pucSrc, unsigned int uTileX, unsigned int uTileY, unsigned char *pucDst)
{
    unsigned int uNumRows = (256 - uTileY <= 4) ? 256 - uTileY : 4;
    unsigned int uNumCols = (256 - uTileX <= 8) ? 256 - uTileX : 8;
    for (unsigned int uRow = 0; uRow < uNumRows; ++uRow) {
        unsigned char *pucTile = pucDst + uRow * 8;
        for (unsigned int uCol = 0; uCol < uNumCols; ++uCol)
            *pucTile++ = pucSrc[(uTileY + uRow) * 256 + uTileX + uCol];
    }
}

// Draws a full-screen quad with texture coordinates 0..1.
static void RenderFullScreenQuad()
{
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    GXBegin(GX_QUADS, GX_VTXFMT2, 4);
    GXPosition2f32(0.0f, 0.0f);
    GXTexCoord2f32(0.0f, 0.0f);
    GXPosition2f32(640.0f, 0.0f);
    GXTexCoord2f32(1.0f, 0.0f);
    GXPosition2f32(640.0f, (float)Asura_GX::GetScreenHeight());
    GXTexCoord2f32(1.0f, 1.0f);
    GXPosition2f32(0.0f, (float)Asura_GX::GetScreenHeight());
    GXTexCoord2f32(0.0f, 1.0f);
    GXEnd();
}

// Frees the frame copies.
void Simp_SpecialFX::Platform_Shutdown()
{
    if (g_pcRBuffer)
        free(g_pcRBuffer);
    if (g_puRGBABuffer)
        free(g_puRGBABuffer);
    // NOTE: the depth and depth-lookup buffers free the tag buffer's pointer instead of their own.
    if (g_pusZBuffer)
        free(g_pcRBuffer);
    if (g_pucZMappingBuffer)
        free(g_pcRBuffer);
    if (g_pusSimpsonsPaletteBuffer)
        free(g_pusSimpsonsPaletteBuffer);
}

// 2-D render states for the line passes. No alpha test, culling, translucency or depth; full screen.
static void OutLineSetup()
{
    Asura_GX::Set3DProjection(false, false);
    Asura_Render::CurrentStates.RequestAlphaTest(false, 10);
    Asura_Render::CurrentStates.RequestCullMode(ASURA_CULLMODE_NONE);
    Asura_Render::CurrentStates.RequestTranslucencyMode(ASURA_TRANSLUCENCY_OFF);
    Asura_Render::CurrentStates.RequestZBufferEnabled(false);
    Asura_Render::CurrentStates.RequestZBufferWriteEnabled(false);
    Asura_GX::SetZBufferMode(false, ASURA_ZBUFFERCMP_ALWAYS, false);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_ONE, GX_BL_ZERO, GX_LO_SET);
    GXSetViewport(0.0f, 0.0f, 640.0f, (float)Asura_GX::GetScreenHeight(), 0.0f, 1.0f);
    GXSetScissor(0, 0, 640, Asura_GX::GetScreenHeight());
}

// Clears the frame to the background tag colour before the tagged geometry is drawn.
void Simp_SpecialFX::Platform_BeginGeometryLineRendering()
{
    g_bRequireGlowPass = false;
    OutLineSetup();
    Asura_RGBA ClearCol;
    ClearCol.FromUIntRGBA(0x00FE7400);
    s_TevDesc_ClearScreen.SetKonst(GX_KCOLOR0, ClearCol.m_fR, ClearCol.m_fG, ClearCol.m_fB, ClearCol.m_fA);
    s_TevDesc_ClearScreen.Dispatch();
    RenderFullScreenQuad();
    GXSetNumTexGens(0);
    GXSetAlphaCompare(GX_ALWAYS, 0, GX_AOP_OR, GX_ALWAYS, 0);
    Asura_GX::Set3DProjection(true, false);
    Asura_GX::SetZBufferMode(true, ASURA_ZBUFFERCMP_LESSEQUAL, true);
    GXSetTevSwapMode(GX_TEVSTAGE0, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevSwapMode(GX_TEVSTAGE1, GX_TEV_SWAP0, GX_TEV_SWAP0);
}

static bool s_bEarlyTranslucentObjectRender;

//-----------------------------------------------------------------------------
// Purpose: Copies tag, colour and depth buffers, builds the glow texture. Then draws the colourised screen,
// filtered environment, sky and late translucent entities, outline pass, glow.
//-----------------------------------------------------------------------------
void Simp_SpecialFX::Platform_RenderLines()
{
    OutLineSetup();
    GXRenderModeObj *pxRenderMode = Asura_GX::GetRenderModeObject();
    GXSetCopyFilter(GX_FALSE, pxRenderMode->sample_pattern, GX_FALSE, pxRenderMode->vfilter);
    GXSetTexCopySrc(0, 0, 640, Asura_GX::GetScreenHeight());
    GXSetTexCopyDst(640, Asura_GX::GetScreenHeight(), 0x28, GX_FALSE);
    GXCopyTex(g_pcRBuffer, GX_FALSE);
    GXSetTexCopySrc(0, 0, 640, Asura_GX::GetScreenHeight());
    GXSetTexCopyDst(640, Asura_GX::GetScreenHeight(), 0x2C, GX_FALSE);
    GXCopyTex(g_puRGBABuffer, GX_FALSE);
    GXSetTexCopySrc(0, 0, 640, Asura_GX::GetScreenHeight());
    GXSetTexCopyDst(640, Asura_GX::GetScreenHeight(), 0x13, GX_FALSE);
    GXCopyTex(g_pusZBuffer, GX_FALSE);
    GXSetCopyFilter(GX_FALSE, pxRenderMode->sample_pattern, GX_TRUE, pxRenderMode->vfilter);
    GXPixModeSync();
    GXInvalidateTexAll();
    if (dbg_bRenderGlowPass && g_bRequireGlowPass) {
        GXSetBlendMode(GX_BM_BLEND, GX_BL_ONE, GX_BL_ZERO, GX_LO_SET);
        s_TevDesc_CreateGlowTex.SetKonst(GX_KCOLOR0, dbg_fGlowIntensity / 7.0f, dbg_fGlowIntensity / 7.0f,
                                         dbg_fGlowIntensity / 7.0f, dbg_fGlowIntensity / 7.0f);
        s_TevDesc_CreateGlowTex.Dispatch();
        RenderFullScreenQuad();
        GXSetTevDirect(GX_TEVSTAGE1);
        GXSetTevSwapMode(GX_TEVSTAGE0, GX_TEV_SWAP0, GX_TEV_SWAP0);
        GXSetTexCopyDst(320, Asura_GX::GetScreenHeight() >> 1, 0x2B, GX_TRUE);
        GXCopyTex(g_pucGlowBuffer, GX_FALSE);
        GXPixModeSync();
        GXInvalidateTexAll();
    }
    if (dbg_bRenderFrameCopy) {
        s_TevDesc_DebugRenderLines.Dispatch();
        RenderFullScreenQuad();
        GXSetNumTexGens(0);
        GXSetAlphaCompare(GX_ALWAYS, 0, GX_AOP_OR, GX_ALWAYS, 0);
        Asura_GX::Set3DProjection(true, false);
        Asura_GX::SetZBufferMode(true, ASURA_ZBUFFERCMP_LESSEQUAL, true);
        GXSetTevSwapMode(GX_TEVSTAGE0, GX_TEV_SWAP0, GX_TEV_SWAP0);
        GXSetTevSwapMode(GX_TEVSTAGE1, GX_TEV_SWAP0, GX_TEV_SWAP0);
        Asura_Render::CurrentStates.RequestTextureIndex(0, -1);
    } else {
        s_TevDesc_ColouriseScreen.Dispatch();
        RenderFullScreenQuad();
        GXSetNumTexGens(0);
        Asura_GX::Set3DProjection(true, false);
        Asura_GX::SetZBufferMode(true, ASURA_ZBUFFERCMP_LESSEQUAL, true);
        if (!dbg_bDisabledFilteredTextures)
            Simp_Wii_SpecialFX::RenderFilteredEnvironment();
        GXSetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, 60);
        GXSetTexCoordGen(GX_TEXCOORD1, GX_TG_MTX2x4, GX_TG_TEX1, 60);
        Asura_Skybox::Render();
        Asura_SpecialFX_System::RenderSkyboxEffects();
        s_bEarlyTranslucentObjectRender = true;
        Simp_SortedRender::RenderTranslucentEntitiesLate();
        s_bEarlyTranslucentObjectRender = false;
        OutLineSetup();
        if (!dbg_bDisableSecondPass) {
            GXLoadTexObj(&g_xZMappingTexObj, GX_TEXMAP3);
            GXLoadTexObj(&g_xRTexObj, GX_TEXMAP2);
            GXLoadTexObj(&g_xRGBATexObj, GX_TEXMAP1);
            GXLoadTexObj(&g_xZTexObj, GX_TEXMAP0);
            GXLoadTlut(&Simp_Wii_SpecialFX::g_xSimpsonsPaletteTlutObj, 0);
            GXSetNumChans(0);
            GXSetNumTexGens(3);
            GXSetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, 30);
            GXLoadTexMtxImm(g_xMtxUnit, 30, GX_MTX2x4);
            GXSetTexCoordGen(GX_TEXCOORD1, GX_TG_MTX2x4, GX_TG_TEX0, 33);
            GXLoadTexMtxImm(g_xTexMtx1, 33, GX_MTX2x4);
            GXSetTexCoordGen(GX_TEXCOORD2, GX_TG_MTX2x4, GX_TG_TEX0, 36);
            GXLoadTexMtxImm(g_xTexMtx2, 36, GX_MTX2x4);
            GXSetNumTevStages(6);
            GXSetTevSwapModeTable(GX_TEV_SWAP0, GX_CH_RED, GX_CH_GREEN, GX_CH_BLUE, GX_CH_ALPHA);
            GXSetTevSwapModeTable(GX_TEV_SWAP1, GX_CH_ALPHA, GX_CH_GREEN, GX_CH_BLUE, GX_CH_RED);
            GXSetTevSwapMode(GX_TEVSTAGE0, GX_TEV_SWAP0, GX_TEV_SWAP1);
            GXSetTevSwapMode(GX_TEVSTAGE1, GX_TEV_SWAP0, GX_TEV_SWAP1);
            GXSetTevSwapMode(GX_TEVSTAGE2, GX_TEV_SWAP0, GX_TEV_SWAP1);
            GXSetTevSwapMode(GX_TEVSTAGE3, GX_TEV_SWAP0, GX_TEV_SWAP1);
            GXSetTevSwapMode(GX_TEVSTAGE4, GX_TEV_SWAP0, GX_TEV_SWAP0);
            GXSetTevSwapMode(GX_TEVSTAGE5, GX_TEV_SWAP0, GX_TEV_SWAP0);
            GXSetTevSwapMode(GX_TEVSTAGE6, GX_TEV_SWAP0, GX_TEV_SWAP0);
            GXColor xWhite = {255, 255, 255, 255};
            GXSetTevKColor(GX_KCOLOR2, xWhite);
            GXSetTevKAlphaSel(GX_TEVSTAGE0, GX_TEV_KASEL_K2_A);
            GXColor xAlphaThreshold = {255, 255, 255, (unsigned char)dbg_ucMaskThreshold};
            GXSetTevKColor(GX_KCOLOR1, xAlphaThreshold);
            GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP1, GX_COLOR_NULL);
            GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_TEXC);
            GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVREG1);
            GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_KONST, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO);
            GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
            GXSetTevOrder(GX_TEVSTAGE1, GX_TEXCOORD1, GX_TEXMAP1, GX_COLOR_NULL);
            GXSetTevColorIn(GX_TEVSTAGE1, GX_CC_C1, GX_CC_TEXC, GX_CC_HALF, GX_CC_ZERO);
            GXSetTevColorOp(GX_TEVSTAGE1, GX_TEV_COMP_BGR24_EQ, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
            GXSetTevKAlphaSel(GX_TEVSTAGE1, GX_TEV_KASEL_K1_A);
            GXSetTevAlphaIn(GX_TEVSTAGE1, GX_CA_TEXA, GX_CA_KONST, GX_CA_APREV, GX_CA_ZERO);
            GXSetTevAlphaOp(GX_TEVSTAGE1, 14, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
            GXSetTevOrder(GX_TEVSTAGE2, GX_TEXCOORD2, GX_TEXMAP1, GX_COLOR_NULL);
            GXSetTevColorIn(GX_TEVSTAGE2, GX_CC_C1, GX_CC_TEXC, GX_CC_HALF, GX_CC_CPREV);
            GXSetTevColorOp(GX_TEVSTAGE2, GX_TEV_COMP_BGR24_EQ, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
            GXSetTevKAlphaSel(GX_TEVSTAGE2, GX_TEV_KASEL_K1_A);
            GXSetTevAlphaIn(GX_TEVSTAGE2, GX_CA_TEXA, GX_CA_KONST, GX_CA_APREV, GX_CA_ZERO);
            GXSetTevAlphaOp(GX_TEVSTAGE2, 14, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
            GXSetTevOrder(GX_TEVSTAGE3, GX_TEXCOORD0, GX_TEXMAP1, GX_COLOR_NULL);
            GXSetTevColorIn(GX_TEVSTAGE3, GX_CC_ONE, GX_CC_CPREV, GX_CC_ONE, GX_CC_ZERO);
            GXSetTevColorOp(GX_TEVSTAGE3, GX_TEV_COMP_BGR24_EQ, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
            GXSetTevKAlphaSel(GX_TEVSTAGE3, GX_TEV_KASEL_K1_A);
            GXSetTevAlphaIn(GX_TEVSTAGE3, GX_CA_TEXA, GX_CA_KONST, GX_CA_APREV, GX_CA_ZERO);
            GXSetTevAlphaOp(GX_TEVSTAGE3, 14, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
            GXSetNumIndStages(1);
            GXSetTevColorIn(GX_TEVSTAGE4, GX_CC_ONE, GX_CC_CPREV, GX_CC_ONE, GX_CC_ZERO);
            GXSetTevColorOp(GX_TEVSTAGE4, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
            if (dbg_bDepthFadeLines) {
                GXColor xFade = {127, 127, 127, 159};
                GXSetTevKColor(GX_KCOLOR0, xFade);
                GXSetIndTexOrder(GX_INDTEXSTAGE0, GX_TEXCOORD0, GX_TEXMAP0);
                GXSetTevIndirect(GX_TEVSTAGE4, GX_INDTEXSTAGE0, GX_ITF_8, GX_ITB_NONE, GX_ITM_0, GX_ITW_0, GX_ITW_0, GX_FALSE, GX_FALSE, GX_ITBA_OFF);
                float afIndTexMtx[2][3] = {{0.5f, 0.0f, 0.0f}, {0.0f, 0.5f, 0.0f}};
                GXSetIndTexMtx(GX_ITM_0, afIndTexMtx, 1);
                GXSetTevOrder(GX_TEVSTAGE4, GX_TEXCOORD_NULL, GX_TEXMAP3, GX_COLOR_NULL);
                GXSetTevAlphaIn(GX_TEVSTAGE4, GX_CA_ZERO, GX_CA_TEXA, GX_CA_KONST, GX_CA_APREV);
                GXSetTevKAlphaSel(GX_TEVSTAGE4, GX_TEV_KASEL_K0_A);
            } else {
                GXSetTevOrder(GX_TEVSTAGE4, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR_NULL);
                GXSetTevAlphaIn(GX_TEVSTAGE4, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_APREV);
            }
            GXSetTevAlphaOp(GX_TEVSTAGE4, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
            GXSetTevOrder(GX_TEVSTAGE5, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR_NULL);
            if (dbg_bShowOutlineMask)
                GXSetTevColorIn(GX_TEVSTAGE5, GX_CC_ONE, GX_CC_ZERO, GX_CC_APREV, GX_CC_ZERO);
            else if (dbg_bMaskLines)
                GXSetTevColorIn(GX_TEVSTAGE5, GX_CC_CPREV, GX_CC_ONE, GX_CC_APREV, GX_CC_ZERO);
            else
                GXSetTevColorIn(GX_TEVSTAGE5, GX_CC_CPREV, GX_CC_ONE, GX_CC_ZERO, GX_CC_ZERO);
            GXSetTevColorOp(GX_TEVSTAGE5, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
            GXSetTevAlphaIn(GX_TEVSTAGE5, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_APREV);
            GXSetTevAlphaOp(GX_TEVSTAGE5, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_FALSE, GX_TEVPREV);
            GXSetBlendMode(GX_BM_BLEND, GX_BL_ZERO, GX_BL_SRCCLR, GX_LO_SET);
            RenderFullScreenQuad();
            GXSetTevDirect(GX_TEVSTAGE4);
        }
        if (dbg_bRenderGlowPass && g_bRequireGlowPass) {
            Asura_RGBA GlowCol;
            GetGlowColour(GlowCol);
            s_TevDesc_RenderGlow.SetKonst(GX_KCOLOR0, dbg_fGlowIntensity / 7.0f, dbg_fGlowIntensity / 7.0f,
                                          dbg_fGlowIntensity / 7.0f, dbg_fGlowIntensity / 7.0f);
            s_TevDesc_RenderGlow.SetKonst(GX_KCOLOR1, GlowCol.m_fR, GlowCol.m_fG, GlowCol.m_fB, GlowCol.m_fA);
            s_TevDesc_RenderGlow.Dispatch();
            GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
            RenderFullScreenQuad();
        }
        if (dbg_bDisplayGlowMask) {
            s_TevDesc_DebugGlowTex.Dispatch();
            GXSetBlendMode(GX_BM_BLEND, GX_BL_ONE, GX_BL_ZERO, GX_LO_SET);
            RenderFullScreenQuad();
        }
        GXSetNumTexGens(0);
        GXSetAlphaCompare(GX_ALWAYS, 0, GX_AOP_OR, GX_ALWAYS, 0);
        Asura_GX::Set3DProjection(true, false);
        Asura_GX::SetZBufferMode(true, ASURA_ZBUFFERCMP_LESSEQUAL, true);
        GXSetTevSwapMode(GX_TEVSTAGE0, GX_TEV_SWAP0, GX_TEV_SWAP0);
        GXSetTevSwapMode(GX_TEVSTAGE1, GX_TEV_SWAP0, GX_TEV_SWAP0);
        Asura_Render::CurrentStates.RequestTextureIndex(0, -1);
        GXSetBlendMode(GX_BM_BLEND, GX_BL_ONE, GX_BL_ZERO, GX_LO_NOOP);
        Asura_Render::CurrentStates.RequestTranslucencyMode(ASURA_TRANSLUCENCY_OFF);
    }
}

// Environment strip callback for the tagged pass. Per vertex: position and normal indices, then its index twice
// for the two texture coordinates.
static void RenderTaggedStrip(const Asura_GX_Env_Tristrip *pxStrip)
{
    unsigned short *pusPosMap = Asura_GX_Environment::s_pusPositionMap;
    unsigned char *pucNormalMap = Asura_GX_Environment::s_pucNormalIndices;
    unsigned short *pusCompIndex = pxStrip->m_pusVtxIndices;
    GXBegin(GX_TRIANGLESTRIP, GX_VTXFMT0, (unsigned short)pxStrip->m_uNumberOfIndices);
    for (unsigned int u = 0; u < pxStrip->m_uNumberOfIndices;) {
        unsigned short usVertexIndex = *pusCompIndex;
        if (usVertexIndex & 0x8000) {
            unsigned short usEndIndex = pusCompIndex[1] & 0x7FFF;
            for (usVertexIndex = *pusCompIndex & 0x7FFF; usVertexIndex <= usEndIndex; usVertexIndex++) {
                GXPosition1x16(pusPosMap[usVertexIndex]);
                GXNormal1x8(pucNormalMap[usVertexIndex]);
                GXTexCoord1x16(usVertexIndex);
                GXTexCoord1x16(usVertexIndex);
                u++;
            }
            if (pusCompIndex[1] & 0x8000) {
                GXPosition1x16(pusPosMap[usEndIndex]);
                GXNormal1x8(pucNormalMap[usEndIndex]);
                GXTexCoord1x16(usEndIndex);
                GXTexCoord1x16(usEndIndex);
                usEndIndex++;
                GXPosition1x16(pusPosMap[usEndIndex]);
                GXNormal1x8(pucNormalMap[usEndIndex]);
                GXTexCoord1x16(usEndIndex);
                GXTexCoord1x16(usEndIndex);
                GXPosition1x16(pusPosMap[usEndIndex]);
                GXNormal1x8(pucNormalMap[usEndIndex]);
                GXTexCoord1x16(usEndIndex);
                GXTexCoord1x16(usEndIndex);
                u += 3;
            }
            pusCompIndex += 2;
        } else {
            GXPosition1x16(pusPosMap[usVertexIndex]);
            GXNormal1x8(pucNormalMap[usVertexIndex]);
            GXTexCoord1x16(usVertexIndex);
            GXTexCoord1x16(usVertexIndex);
            pusCompIndex++;
            u++;
        }
    }
    GXEnd();
}

// Draws one environment module's strips with the tag colour from the vertex colours.
static void RenderTaggedModule(unsigned int uModule)
{
    const Asura_GX_Env_Mesh *pxMesh = &Asura_GX_Environment::s_pxMeshStorage[uModule];
    pxMesh->SetupLighting();
    pxMesh->SetupArrays(uModule);
    GXSetArray(GX_VA_TEX1, pxMesh->m_pcColours + 1, 3);
    for (unsigned int uStrip = 0; uStrip < pxMesh->m_uNumberOfStrips; ++uStrip) {
        Asura_GX_Env_Tristrip *pxStrip = &pxMesh->m_pxStrips[uStrip];
        int iMaterialID = pxStrip->m_iMaterialID;
        unsigned int uFlags = Asura_Material_System::GetMaterialFlags(iMaterialID);
        if (!(Asura_Material_System::GetMaterialFlags(iMaterialID) & 0x80000)) {
            Asura_GX_Texture_Management::SetTextureIndexUnfiltered(0, Asura_Material_System::GetTextureID(iMaterialID, 0));
            Asura_TextureAnimationOutput xTextureAnim;
            if (Asura_Material_System::GetTextureAnimationState(iMaterialID, 0, &xTextureAnim))
                Asura_GX::InitialiseTevStages(uFlags, 0, 0, &xTextureAnim);
            else
                Asura_GX::InitialiseTevStages(uFlags, 0, 0, 0);
            GXSetNumTexGens(2);
            GXSetTexCoordGen(GX_TEXCOORD1, GX_TG_MTX2x4, GX_TG_TEX1, 60);
            GXSetTexCoordScaleManually(GX_TEXCOORD1, GX_TRUE, 1, 1);
            GXSetTexCoordBias(GX_TEXCOORD1, GX_FALSE, GX_FALSE);
            static float fOffset = 0.99609375f;
            float xTexMtx[3][4];
            PSMTXTrans(xTexMtx, fOffset, fOffset, fOffset);
            GXLoadTexMtxImm(xTexMtx, 33, GX_MTX2x4);
            GXSetTexCoordGen(GX_TEXCOORD1, GX_TG_MTX2x4, GX_TG_TEX1, 33);
            GXSetNumTevStages(2);
            GXSetTevSwapMode(GX_TEVSTAGE0, GX_TEV_SWAP0, GX_TEV_SWAP0);
            GXSetTevSwapMode(GX_TEVSTAGE1, GX_TEV_SWAP0, GX_TEV_SWAP0);
            GXColor xTagKonst = {255, 0, 0, 0};
            GXSetTevKColor(GX_KCOLOR0, xTagKonst);
            GXSetTevKColorSel(GX_TEVSTAGE0, GX_TEV_KCSEL_K0);
            GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
            GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_TEXC, GX_CC_KONST, GX_CC_ZERO);
            GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
            GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO);
            GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ADDHALF, GX_CS_SCALE_2, GX_TRUE, GX_TEVPREV);
            GXSetTevOrder(GX_TEVSTAGE1, GX_TEXCOORD1, GX_TEXMAP3, GX_COLOR_NULL);
            GXSetTevColorIn(GX_TEVSTAGE1, GX_CC_TEXC, GX_CC_ZERO, GX_CC_ZERO, GX_CC_CPREV);
            GXSetTevColorOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
            GXSetTevAlphaIn(GX_TEVSTAGE1, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_APREV);
            GXSetTevAlphaOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
            if (uFlags & 2) {
                Asura_Render::CurrentStates.RequestAlphaTest(true, 10);
                if (Asura_GX::IsAlphaTextureLoaded()) {
                    GXSetNumTevStages(3);
                    GXSetTevSwapMode(GX_TEVSTAGE2, GX_TEV_SWAP0, GX_TEV_SWAP0);
                    GXSetTevOrder(GX_TEVSTAGE2, GX_TEXCOORD0, GX_TEXMAP1, GX_COLOR_NULL);
                    GXSetTevSwapMode(GX_TEVSTAGE2, GX_TEV_SWAP0, GX_TEV_SWAP1);
                    GXSetTevColorIn(GX_TEVSTAGE2, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_CPREV);
                    GXSetTevColorOp(GX_TEVSTAGE2, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
                    GXSetTevAlphaIn(GX_TEVSTAGE2, GX_CA_ZERO, GX_CA_TEXA, GX_CA_APREV, GX_CA_ZERO);
                    GXSetTevAlphaOp(GX_TEVSTAGE2, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
                }
            }
            Asura_Render::CurrentStates.RequestTranslucencyMode(ASURA_TRANSLUCENCY_OFF);
            GXSetBlendMode(GX_BM_NONE, GX_BL_ONE, GX_BL_ZERO, GX_LO_NOOP);
            pxStrip->Render(true);
            GXSetTexCoordScaleManually(GX_TEXCOORD1, GX_FALSE, 0, 0);
            GXSetTexCoordBias(GX_TEXCOORD1, GX_TRUE, GX_TRUE);
        }
    }
}

// Draws the environment's tag colours for every active camera's visible modules.
void Simp_SpecialFX::Platform_RenderEnvironment(const Asura_Module_Handler *)
{
    Asura_GX_Environment::RenderSetup();
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_INDEX16);
    if (Asura_GX_Environment::s_uExportFlags & 2)
        GXSetVtxDesc(GX_VA_NRM, GX_INDEX8);
    GXSetVtxDesc(GX_VA_TEX0, GX_INDEX16);
    GXSetVtxDesc(GX_VA_TEX1, GX_INDEX16);
    GXSetChanCtrl(GX_COLOR0, GX_FALSE, GX_SRC_REG, GX_SRC_VTX, 0, GX_DF_NONE, GX_AF_NONE);
    GXSetChanCtrl(GX_ALPHA0, GX_FALSE, GX_SRC_REG, GX_SRC_REG, 0, GX_DF_NONE, GX_AF_NONE);
    Asura_GX_Texture_Management::SetTextureIndexUnfiltered(3, g_iGradientGBTexture);
    for (int i = 0; i < Asura_Camera::s_iNumberOfCameras; ++i) {
        if (Asura_Camera::IsCameraActive(i)) {
            Asura_Camera::SetCameraIndex(i);
            Asura_Render::ApplyCameraSettings();
            unsigned int uNumModules = Asura_Module_System::s_xHandler.NumberOfModules;
            for (unsigned int uModule = 0; uModule < uNumModules; ++uModule) {
                if (Asura_Module_System::s_xHandler.IsModuleVisible(uModule, Asura_Camera::s_ucCameraIndexBitFlag))
                    RenderTaggedModule(uModule);
            }
        }
    }
}

// True if the animation is fading out, or every translucent object is forced to.
static inline bool IsFadingOut(const Asura_Animation *pxAnim)
{
    bool bFadingOut = false;
    if (Simp_SpecialFX::GetAnimationProjectFlag(pxAnim, 0x200) || dbg_bForceFadingOutFlag)
        bFadingOut = true;
    return bFadingOut;
}

// Whether a translucent animation gets drawn now. In the translucent passes, fading objects go early and the
// rest late.
static inline bool ShouldRenderTranslucent(const Asura_Animation *pxAnim, unsigned int uPass)
{
    bool bInPass;
    bool bRender = false;
    if (!dbg_bDisableTranslucentObjects) {
        bInPass = true;
        if (uPass) {
            if (!(s_bEarlyTranslucentObjectRender ^ !IsFadingOut(pxAnim)))
                bInPass = false;
        }
        if (bInPass)
            bRender = true;
    }
    return bRender;
}

// Draws a hierarchy's tag colours. Opaque in the tagged pass, translucent in its translucent pass.
void Simp_SpecialFX::Platform_RenderHierarchy(const Asura_Animation *pxAnim, unsigned int uCamVisFlags,
                                              unsigned int uRenderFlags, const Asura_Vector_3 &, float)
{
    Simp_Wii_SpecialFX::SetDynamicID(GetLineID(pxAnim));
    bool bGlow = GetAnimationProjectFlag(pxAnim, 0x100);
    Simp_Wii_SpecialFX::SetRenderWithGlow(bGlow);
    g_bRequireGlowPass |= bGlow;
    if (1.0f == pxAnim->GetAlpha() && pxAnim->Skin->Platform_IsOpaque()) {
        Simp_Wii_SpecialFX::RenderTaggedHierarchy(uCamVisFlags, pxAnim->m_iAnimTexID);
    } else if (1.0f == pxAnim->GetAlpha()) {
        if (!s_uTranslucentPass)
            Simp_Wii_SpecialFX::RenderTaggedHierarchy(uCamVisFlags, pxAnim->m_iAnimTexID);
    } else if (ShouldRenderTranslucent(pxAnim, s_uTranslucentPass)) {
        int iTexIDOverride = pxAnim->m_iAnimTexID;
        Simp_Wii_SpecialFX::RenderTranslucentHierarchy(uCamVisFlags,
                                                       (s_bEarlyTranslucentObjectRender || s_uTranslucentPass) ? 1 : 0,
                                                       uRenderFlags, pxAnim->GetAlpha(), iTexIDOverride);
    }
    Simp_Wii_SpecialFX::SetRenderWithGlow(false);
}

// Draws a smooth skin's tag colours. Opaque in the tagged pass, translucent in its translucent pass.
void Simp_SpecialFX::Platform_RenderSkin(const Asura_Animation *pxAnim, unsigned int uCamVisFlags, unsigned int,
                                         const Asura_Vector_3 &, float)
{
    Simp_Wii_SpecialFX::SetDynamicID(GetLineID(pxAnim));
    bool bGlow = GetAnimationProjectFlag(pxAnim, 0x100);
    Simp_Wii_SpecialFX::SetRenderWithGlow(bGlow);
    g_bRequireGlowPass |= bGlow;
    if (1.0f == pxAnim->GetAlpha() && pxAnim->Skin->Platform_IsOpaque()) {
        Simp_Wii_SpecialFX::RenderTaggedSmoothSkin(uCamVisFlags, pxAnim->m_iAnimTexID);
    } else if (1.0f == pxAnim->GetAlpha()) {
        if (!s_uTranslucentPass)
            Simp_Wii_SpecialFX::RenderTaggedSmoothSkin(uCamVisFlags, pxAnim->m_iAnimTexID);
    } else if (ShouldRenderTranslucent(pxAnim, s_uTranslucentPass)) {
        Simp_Wii_SpecialFX::RenderTranslucentSmoothSkin(uCamVisFlags, pxAnim->m_iAnimTexID,
                                                        (s_bEarlyTranslucentObjectRender || s_uTranslucentPass) ? 1 : 0,
                                                        pxAnim->GetAlpha());
    }
    Simp_Wii_SpecialFX::SetRenderWithGlow(false);
}

// Nothing to do after the line render on the Wii.
void Simp_SpecialFX::Platform_PostLineRender()
{
}
