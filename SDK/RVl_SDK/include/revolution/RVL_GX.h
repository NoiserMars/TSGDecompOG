#ifndef RVL_GX_H
#define RVL_GX_H

// Revolution SDK graphics (GX) and matrix (MTX) declarations the game calls. Texture objects, GX enumerations,
// vertex / TEV / texture / render-state set-up, matrices, and the write-gather inlines that write straight to the
// GX FIFO. Enumeration parameters are declared as plain ints.
extern "C" {
typedef float Mtx[3][4];
// Texture and colour-table objects (opaque storage).
typedef struct _GXTexObj { unsigned long dummy[8]; } GXTexObj;
typedef struct _GXTlutObj { unsigned long dummy[3]; } GXTlutObj;
// A colour.
typedef struct _GXColor { unsigned char r, g, b, a; } GXColor;
enum _GXTexWrapMode { GX_CLAMP = 0, GX_REPEAT = 1, GX_MIRROR = 2, GX_MAX_TEXWRAPMODE = 3 };
enum _GXTexFilter { GX_NEAR = 0, GX_LINEAR = 1, GX_NEAR_MIP_NEAR = 2, GX_LIN_MIP_NEAR = 3, GX_NEAR_MIP_LIN = 4,
                    GX_LIN_MIP_LIN = 5 };
enum _GXTevColorChan { GX_CH_RED = 0, GX_CH_GREEN = 1, GX_CH_BLUE = 2, GX_CH_ALPHA = 3 };
enum _GXTevSwapSel { GX_TEV_SWAP0 = 0, GX_TEV_SWAP1 = 1, GX_TEV_SWAP2 = 2, GX_TEV_SWAP3 = 3, GX_MAX_TEVSWAP = 4 };
// GX enumerations.
enum _GXLightID { GX_LIGHT0 = 1, GX_LIGHT1 = 2, GX_LIGHT2 = 4, GX_LIGHT3 = 8, GX_LIGHT4 = 16, GX_LIGHT5 = 32,
                  GX_LIGHT6 = 64, GX_LIGHT7 = 128, GX_MAX_LIGHT = 256, GX_LIGHT_NULL = 0 };
enum _GXTevStageID { GX_TEVSTAGE0 = 0, GX_TEVSTAGE1 = 1, GX_TEVSTAGE2 = 2, GX_TEVSTAGE3 = 3, GX_TEVSTAGE4 = 4,
                     GX_TEVSTAGE5 = 5, GX_TEVSTAGE6 = 6, GX_TEVSTAGE7 = 7, GX_TEVSTAGE8 = 8, GX_TEVSTAGE9 = 9,
                     GX_TEVSTAGE10 = 10, GX_TEVSTAGE11 = 11, GX_TEVSTAGE12 = 12, GX_TEVSTAGE13 = 13, GX_TEVSTAGE14 = 14,
                     GX_TEVSTAGE15 = 15, GX_MAX_TEVSTAGE = 16 };
enum _GXTevKColorID { GX_KCOLOR0 = 0, GX_KCOLOR1 = 1, GX_KCOLOR2 = 2, GX_KCOLOR3 = 3, GX_MAX_KCOLOR = 4 };
enum _GXTlutFmt { GX_TL_IA8 = 0, GX_TL_RGB565 = 1, GX_TL_RGB5A3 = 2, GX_MAX_TLUTFMT = 3 };
enum _GXTexMtx { GX_TEXMTX0 = 30, GX_TEXMTX1 = 33, GX_TEXMTX2 = 36, GX_TEXMTX3 = 39, GX_TEXMTX4 = 42, GX_TEXMTX5 = 45,
                 GX_TEXMTX6 = 48, GX_TEXMTX7 = 51, GX_TEXMTX8 = 54, GX_TEXMTX9 = 57, GX_IDENTITY = 60 };
enum _GXTevColorArg { GX_CC_CPREV = 0, GX_CC_APREV = 1, GX_CC_C0 = 2, GX_CC_A0 = 3, GX_CC_C1 = 4, GX_CC_A1 = 5,
                      GX_CC_C2 = 6, GX_CC_A2 = 7, GX_CC_TEXC = 8, GX_CC_TEXA = 9, GX_CC_RASC = 10, GX_CC_RASA = 11,
                      GX_CC_ONE = 12, GX_CC_HALF = 13, GX_CC_KONST = 14, GX_CC_ZERO = 15 };
enum _GXTevRegID { GX_TEVPREV = 0, GX_TEVREG0 = 1, GX_TEVREG1 = 2, GX_TEVREG2 = 3, GX_MAX_TEVREG = 4 };
enum _GXTevOp { GX_TEV_ADD = 0, GX_TEV_SUB = 1, GX_TEV_COMP_R8_GT = 8, GX_TEV_COMP_R8_EQ = 9, GX_TEV_COMP_GR16_GT = 10,
                GX_TEV_COMP_GR16_EQ = 11, GX_TEV_COMP_BGR24_GT = 12, GX_TEV_COMP_BGR24_EQ = 13,
                GX_TEV_COMP_RGB8_GT = 14, GX_TEV_COMP_RGB8_EQ = 15, GX_TEV_COMP_A8_GT = 14, GX_TEV_COMP_A8_EQ = 15 };
enum _GXTevBias { GX_TB_ZERO = 0, GX_TB_ADDHALF = 1, GX_TB_SUBHALF = 2, GX_MAX_TEVBIAS = 3 };
enum _GXTevScale { GX_CS_SCALE_1 = 0, GX_CS_SCALE_2 = 1, GX_CS_SCALE_4 = 2, GX_CS_DIVIDE_2 = 3, GX_MAX_TEVSCALE = 4 };
enum _GXTevKColorSel { GX_TEV_KCSEL_8_8 = 0, GX_TEV_KCSEL_7_8 = 1, GX_TEV_KCSEL_6_8 = 2, GX_TEV_KCSEL_5_8 = 3,
                       GX_TEV_KCSEL_4_8 = 4, GX_TEV_KCSEL_3_8 = 5, GX_TEV_KCSEL_2_8 = 6, GX_TEV_KCSEL_1_8 = 7,
                       GX_TEV_KCSEL_1 = 0, GX_TEV_KCSEL_3_4 = 2, GX_TEV_KCSEL_1_2 = 4, GX_TEV_KCSEL_1_4 = 6,
                       GX_TEV_KCSEL_K0 = 12, GX_TEV_KCSEL_K1 = 13, GX_TEV_KCSEL_K2 = 14, GX_TEV_KCSEL_K3 = 15,
                       GX_TEV_KCSEL_K0_R = 16, GX_TEV_KCSEL_K1_R = 17, GX_TEV_KCSEL_K2_R = 18, GX_TEV_KCSEL_K3_R = 19,
                       GX_TEV_KCSEL_K0_G = 20, GX_TEV_KCSEL_K1_G = 21, GX_TEV_KCSEL_K2_G = 22, GX_TEV_KCSEL_K3_G = 23,
                       GX_TEV_KCSEL_K0_B = 24, GX_TEV_KCSEL_K1_B = 25, GX_TEV_KCSEL_K2_B = 26, GX_TEV_KCSEL_K3_B = 27,
                       GX_TEV_KCSEL_K0_A = 28, GX_TEV_KCSEL_K1_A = 29, GX_TEV_KCSEL_K2_A = 30, GX_TEV_KCSEL_K3_A = 31 };
enum _GXTevAlphaArg { GX_CA_APREV = 0, GX_CA_A0 = 1, GX_CA_A1 = 2, GX_CA_A2 = 3, GX_CA_TEXA = 4, GX_CA_RASA = 5,
                      GX_CA_KONST = 6, GX_CA_ZERO = 7 };
enum _GXTevKAlphaSel { GX_TEV_KASEL_8_8 = 0, GX_TEV_KASEL_7_8 = 1, GX_TEV_KASEL_6_8 = 2, GX_TEV_KASEL_5_8 = 3,
                       GX_TEV_KASEL_4_8 = 4, GX_TEV_KASEL_3_8 = 5, GX_TEV_KASEL_2_8 = 6, GX_TEV_KASEL_1_8 = 7,
                       GX_TEV_KASEL_1 = 0, GX_TEV_KASEL_3_4 = 2, GX_TEV_KASEL_1_2 = 4, GX_TEV_KASEL_1_4 = 6,
                       GX_TEV_KASEL_K0_R = 16, GX_TEV_KASEL_K1_R = 17, GX_TEV_KASEL_K2_R = 18, GX_TEV_KASEL_K3_R = 19,
                       GX_TEV_KASEL_K0_G = 20, GX_TEV_KASEL_K1_G = 21, GX_TEV_KASEL_K2_G = 22, GX_TEV_KASEL_K3_G = 23,
                       GX_TEV_KASEL_K0_B = 24, GX_TEV_KASEL_K1_B = 25, GX_TEV_KASEL_K2_B = 26, GX_TEV_KASEL_K3_B = 27,
                       GX_TEV_KASEL_K0_A = 28, GX_TEV_KASEL_K1_A = 29, GX_TEV_KASEL_K2_A = 30, GX_TEV_KASEL_K3_A = 31 };
enum _GXTexCoordID { GX_TEXCOORD0 = 0, GX_TEXCOORD1 = 1, GX_TEXCOORD2 = 2, GX_TEXCOORD3 = 3, GX_TEXCOORD4 = 4,
                     GX_TEXCOORD5 = 5, GX_TEXCOORD6 = 6, GX_TEXCOORD7 = 7, GX_MAX_TEXCOORD = 8,
                     GX_TEXCOORD_NULL = 255 };
enum _GXTexMapID { GX_TEXMAP0 = 0, GX_TEXMAP1 = 1, GX_TEXMAP2 = 2, GX_TEXMAP3 = 3, GX_TEXMAP4 = 4, GX_TEXMAP5 = 5,
                   GX_TEXMAP6 = 6, GX_TEXMAP7 = 7, GX_MAX_TEXMAP = 8, GX_TEXMAP_NULL = 255, GX_TEX_DISABLE = 256 };
enum _GXChannelID { GX_COLOR0 = 0, GX_COLOR1 = 1, GX_ALPHA0 = 2, GX_ALPHA1 = 3, GX_COLOR0A0 = 4, GX_COLOR1A1 = 5,
                    GX_COLOR_ZERO = 6, GX_ALPHA_BUMP = 7, GX_ALPHA_BUMPN = 8, GX_COLOR_NULL = 255 };
enum _GXIndTexStageID { GX_INDTEXSTAGE0 = 0, GX_INDTEXSTAGE1 = 1, GX_INDTEXSTAGE2 = 2, GX_INDTEXSTAGE3 = 3,
                        GX_MAX_INDTEXSTAGE = 4 };
enum _GXIndTexMtxID { GX_ITM_OFF = 0, GX_ITM_0 = 1, GX_ITM_1 = 2, GX_ITM_2 = 3, GX_ITM_S0 = 5, GX_ITM_S1 = 6,
                      GX_ITM_S2 = 7, GX_ITM_T0 = 9, GX_ITM_T1 = 10, GX_ITM_T2 = 11 };
enum _GXIndTexFormat { GX_ITF_8 = 0, GX_ITF_5 = 1, GX_ITF_4 = 2, GX_ITF_3 = 3, GX_MAX_ITFORMAT = 4 };
enum _GXIndTexBiasSel { GX_ITB_NONE = 0, GX_ITB_S = 1, GX_ITB_T = 2, GX_ITB_ST = 3, GX_ITB_U = 4, GX_ITB_SU = 5,
                        GX_ITB_TU = 6, GX_ITB_STU = 7, GX_MAX_ITBIAS = 8 };
enum _GXIndTexWrap { GX_ITW_OFF = 0, GX_ITW_256 = 1, GX_ITW_128 = 2, GX_ITW_64 = 3, GX_ITW_32 = 4, GX_ITW_16 = 5,
                     GX_ITW_0 = 6, GX_MAX_ITWRAP = 7 };
enum _GXIndTexAlphaSel { GX_ITBA_OFF = 0, GX_ITBA_S = 1, GX_ITBA_T = 2, GX_ITBA_U = 3, GX_MAX_ITBALPHA = 4 };
enum _GXTexGenType { GX_TG_MTX3x4 = 0, GX_TG_MTX2x4 = 1, GX_TG_BUMP0 = 2, GX_TG_BUMP1 = 3, GX_TG_BUMP2 = 4,
                     GX_TG_BUMP3 = 5, GX_TG_BUMP4 = 6, GX_TG_BUMP5 = 7, GX_TG_BUMP6 = 8, GX_TG_BUMP7 = 9,
                     GX_TG_SRTG = 10 };
enum _GXTexGenSrc { GX_TG_POS = 0, GX_TG_NRM = 1, GX_TG_BINRM = 2, GX_TG_TANGENT = 3, GX_TG_TEX0 = 4, GX_TG_TEX1 = 5,
                    GX_TG_TEX2 = 6, GX_TG_TEX3 = 7, GX_TG_TEX4 = 8, GX_TG_TEX5 = 9, GX_TG_TEX6 = 10, GX_TG_TEX7 = 11,
                    GX_TG_TEXCOORD0 = 12, GX_TG_TEXCOORD1 = 13, GX_TG_TEXCOORD2 = 14, GX_TG_TEXCOORD3 = 15,
                    GX_TG_TEXCOORD4 = 16, GX_TG_TEXCOORD5 = 17, GX_TG_TEXCOORD6 = 18, GX_TG_COLOR0 = 19,
                    GX_TG_COLOR1 = 20 };
// GX enumerations used by the game's literal arguments (the SDK's GX revision 2 values).
enum _GXAlphaOp { GX_AOP_AND = 0, GX_AOP_OR = 1, GX_AOP_XOR = 2, GX_AOP_XNOR = 3, GX_MAX_ALPHAOP = 4 };
enum _GXAnisotropy { GX_ANISO_1 = 0, GX_ANISO_2 = 1, GX_ANISO_4 = 2, GX_MAX_ANISOTROPY = 3 };
enum _GXAttnFn { GX_AF_SPEC = 0, GX_AF_SPOT = 1, GX_AF_NONE = 2 };
enum _GXAttr { GX_VA_PNMTXIDX = 0, GX_VA_TEX0MTXIDX = 1, GX_VA_TEX1MTXIDX = 2, GX_VA_TEX2MTXIDX = 3,
    GX_VA_TEX3MTXIDX = 4, GX_VA_TEX4MTXIDX = 5, GX_VA_TEX5MTXIDX = 6, GX_VA_TEX6MTXIDX = 7, GX_VA_TEX7MTXIDX = 8,
    GX_VA_POS = 9, GX_VA_NRM = 10, GX_VA_CLR0 = 11, GX_VA_CLR1 = 12, GX_VA_TEX0 = 13, GX_VA_TEX1 = 14,
    GX_VA_TEX2 = 15, GX_VA_TEX3 = 16, GX_VA_TEX4 = 17, GX_VA_TEX5 = 18, GX_VA_TEX6 = 19, GX_VA_TEX7 = 20,
    GX_POS_MTX_ARRAY = 21, GX_NRM_MTX_ARRAY = 22, GX_TEX_MTX_ARRAY = 23, GX_LIGHT_ARRAY = 24, GX_VA_NBT = 25,
    GX_VA_MAX_ATTR = 26, GX_VA_NULL = 255 };
enum _GXAttrType { GX_NONE = 0, GX_DIRECT = 1, GX_INDEX8 = 2, GX_INDEX16 = 3 };
enum _GXBlendFactor { GX_BL_ZERO = 0, GX_BL_ONE = 1, GX_BL_SRCCLR = 2, GX_BL_INVSRCCLR = 3, GX_BL_SRCALPHA = 4,
    GX_BL_INVSRCALPHA = 5, GX_BL_DSTALPHA = 6, GX_BL_INVDSTALPHA = 7, GX_BL_DSTCLR = 2, GX_BL_INVDSTCLR = 3 };
enum _GXBlendMode { GX_BM_NONE = 0, GX_BM_BLEND = 1, GX_BM_LOGIC = 2, GX_BM_SUBTRACT = 3, GX_MAX_BLENDMODE = 4 };
enum _GXCITexFmt { GX_TF_C4 = 8, GX_TF_C8 = 9, GX_TF_C14X2 = 10 };
enum _GXColorSrc { GX_SRC_REG = 0, GX_SRC_VTX = 1 };
enum _GXCompCnt { GX_POS_XY = 0, GX_POS_XYZ = 1, GX_NRM_XYZ = 0, GX_NRM_NBT = 1, GX_NRM_NBT3 = 2, GX_CLR_RGB = 0,
    GX_CLR_RGBA = 1, GX_TEX_S = 0, GX_TEX_ST = 1 };
enum _GXCompType { GX_U8 = 0, GX_S8 = 1, GX_U16 = 2, GX_S16 = 3, GX_F32 = 4, GX_RGB565 = 0, GX_RGB8 = 1,
    GX_RGBX8 = 2, GX_RGBA4 = 3, GX_RGBA6 = 4, GX_RGBA8 = 5 };
enum _GXCompare { GX_NEVER = 0, GX_LESS = 1, GX_EQUAL = 2, GX_LEQUAL = 3, GX_GREATER = 4, GX_NEQUAL = 5,
    GX_GEQUAL = 6, GX_ALWAYS = 7 };
enum _GXCullMode { GX_CULL_NONE = 0, GX_CULL_FRONT = 1, GX_CULL_BACK = 2, GX_CULL_ALL = 3 };
enum _GXDiffuseFn { GX_DF_NONE = 0, GX_DF_SIGN = 1, GX_DF_CLAMP = 2 };
enum _GXDistAttnFn { GX_DA_OFF = 0, GX_DA_GENTLE = 1, GX_DA_MEDIUM = 2, GX_DA_STEEP = 3 };
enum _GXGamma { GX_GM_1_0 = 0, GX_GM_1_7 = 1, GX_GM_2_2 = 2 };
enum _GXLogicOp { GX_LO_CLEAR = 0, GX_LO_AND = 1, GX_LO_REVAND = 2, GX_LO_COPY = 3, GX_LO_INVAND = 4, GX_LO_NOOP = 5,
    GX_LO_XOR = 6, GX_LO_OR = 7, GX_LO_NOR = 8, GX_LO_EQUIV = 9, GX_LO_INV = 10, GX_LO_REVOR = 11,
    GX_LO_INVCOPY = 12, GX_LO_INVOR = 13, GX_LO_NAND = 14, GX_LO_SET = 15 };
enum _GXPixelFmt { GX_PF_RGB8_Z24 = 0, GX_PF_RGBA6_Z24 = 1, GX_PF_RGB565_Z16 = 2, GX_PF_Z24 = 3, GX_PF_Y8 = 4,
    GX_PF_U8 = 5, GX_PF_V8 = 6, GX_PF_YUV420 = 7 };
enum _GXPrimitive { GX_POINTS = 0xb8, GX_LINES = 0xa8, GX_LINESTRIP = 0xb0, GX_TRIANGLES = 0x90,
    GX_TRIANGLESTRIP = 0x98, GX_TRIANGLEFAN = 0xa0, GX_QUADS = 0x80 };
enum _GXProjectionType { GX_PERSPECTIVE = 0, GX_ORTHOGRAPHIC = 1 };
enum _GXTevMode { GX_MODULATE = 0, GX_DECAL = 1, GX_BLEND = 2, GX_REPLACE = 3, GX_PASSCLR = 4 };
enum _GXTexFmt { GX_TF_I4 = 0, GX_TF_I8 = 1, GX_TF_IA4 = 2, GX_TF_IA8 = 3, GX_TF_RGB565 = 4, GX_TF_RGB5A3 = 5,
    GX_TF_RGBA8 = 6, GX_TF_CMPR = 14 };
enum _GXTexMtxType { GX_MTX3x4 = 0, GX_MTX2x4 = 1 };
enum _GXVtxFmt { GX_VTXFMT0 = 0, GX_VTXFMT1 = 1, GX_VTXFMT2 = 2, GX_VTXFMT3 = 3, GX_VTXFMT4 = 4, GX_VTXFMT5 = 5,
    GX_VTXFMT6 = 6, GX_VTXFMT7 = 7, GX_MAX_VTXFMT = 8 };
enum _GXZFmt16 { GX_ZC_LINEAR = 0, GX_ZC_NEAR = 1, GX_ZC_MID = 2, GX_ZC_FAR = 3 };
typedef unsigned char GXBool;
#define GX_TRUE ((GXBool)1)
#define GX_FALSE ((GXBool)0)

void GXBegin(int ePrimitive, int eVertexFormat, unsigned short usNumberOfVertices);
void GXClearVtxDesc(void);
void GXSetVtxDesc(int eAttribute, int eType);
void GXSetVtxAttrFmt(int eVertexFormat, int eAttribute, int eCount, int eType, unsigned char ucFraction);
void GXSetTevOrder(int eStage, int eTexCoord, int eTexMap, int eColour);
void GXSetTevDirect(int eStage);
void GXSetTevSwapMode(int eStage, int eRasterSwap, int eTextureSwap);
void GXSetNumChans(unsigned char ucNumberOfChannels);
void GXSetChanCtrl(int eChannel, unsigned char ucEnable, int eAmbientSource, int eMaterialSource, unsigned long ulLightMask,
                   int eDiffuse, int eAttenuation);
void GXSetTevSwapModeTable(int eTable, int eRed, int eGreen, int eBlue, int eAlpha);
void GXInitTexObj(GXTexObj *pxObject, void *pvImage, unsigned short usWidth, unsigned short usHeight, int eFormat,
                  int eWrapS, int eWrapT, unsigned char ucMipMap);
void GXInitTexObjLOD(GXTexObj *pxObject, int eMinFilter, int eMagFilter, float fMinLOD, float fMaxLOD, float fLODBias,
                     unsigned char ucBiasClamp, unsigned char ucEdgeLOD, int eMaxAniso);
void GXLoadTexObj(GXTexObj *pxObject, int eTexMap);
void GXInitTexObjCI(GXTexObj *pxObject, void *pvImage, unsigned short usWidth, unsigned short usHeight, int eFormat,
                    int eWrapS, int eWrapT, unsigned char ucMipMap, unsigned long ulTlutName);
void GXLoadTlut(GXTlutObj *pxTlut, unsigned long ulTlutName);
void GXLoadTexMtxImm(const float (*pafMatrix)[4], unsigned long ulID, int eType);
void GXSetNumTexGens(unsigned char ucNumberOfTexGens);
void GXSetTexCoordGen2(int eTexCoord, int eFunction, int eSource, unsigned long ulMatrix, unsigned char ucNormalise,
                       unsigned long ulPostMatrix);
void GXSetNumTevStages(unsigned char ucNumberOfStages);
void GXSetTevOp(int eStage, int eMode);
void GXSetTevColorIn(int eStage, int eA, int eB, int eC, int eD);
void GXSetTevColorOp(int eStage, int eOp, int eBias, int eScale, unsigned char ucClamp, int eOutReg);
void GXSetTevAlphaIn(int eStage, int eA, int eB, int eC, int eD);
void GXSetTevAlphaOp(int eStage, int eOp, int eBias, int eScale, unsigned char ucClamp, int eOutReg);
void GXSetArray(int eAttribute, const void *pvBase, unsigned char ucStride);
void GXInvalidateVtxCache();
void GXSetScissor(unsigned long ulLeft, unsigned long ulTop, unsigned long ulWidth, unsigned long ulHeight);
void GXSetCullMode(int eMode);
// Texture copy from the embedded frame buffer.
void GXSetTexCopySrc(unsigned short usLeft, unsigned short usTop, unsigned short usWidth, unsigned short usHeight);
void GXSetTexCopyDst(unsigned short usWidth, unsigned short usHeight, int eFormat, int bMipmap);
void GXCopyTex(void *pvDest, int bClear);
void GXSetCopyClear(GXColor xClearColour, unsigned long ulClearZ);
unsigned long GXGetTexBufferSize(unsigned short usWidth, unsigned short usHeight, unsigned long ulFormat,
                                 int bMipmap, unsigned char ucMaxLOD);
void GXSetNumIndStages(unsigned char ucStages);
void GXPixModeSync(void);
void GXInvalidateTexAll(void);
void GXSetDither(unsigned char ucDither);
void GXSetBlendMode(int eType, int eSourceFactor, int eDestinationFactor, int eLogicOp);
void GXSetAlphaCompare(int eCompare0, unsigned char ucReference0, int eOperation, int eCompare1,
                       unsigned char ucReference1);
void GXSetZCompLoc(unsigned char ucBeforeTexture);
void GXSetCurrentMtx(unsigned long ulID);
void GXSetZMode(unsigned char ucCompareEnable, int eFunction, unsigned char ucUpdateEnable);
void GXSetViewport(float fLeft, float fTop, float fWidth, float fHeight, float fNear, float fFar);
void GXSetTevColor(int eRegister, GXColor xColour);
void GXSetTevKColor(int eRegister, GXColor xColour);
void GXSetTevKColorSel(int eStage, int eSelection);
void GXSetTevKAlphaSel(int eStage, int eSelection);
void GXSetIndTexOrder(int eIndStage, int eTexCoord, int eTexMap);
void GXSetIndTexMtx(int eMtxID, const float (*pafOffset)[3], signed char cScaleExp);
void GXSetTevIndirect(int eStage, int eIndStage, int eFormat, int eBias, int eMatrix, int eWrapS, int eWrapT,
                      unsigned char ucAddPrev, unsigned char ucUTCLod, int eAlpha);
void GXSetTexCoordScaleManually(int eCoord, unsigned char ucEnable, unsigned short usS, unsigned short usT);
void GXSetTexCoordBias(int eCoord, unsigned char ucS, unsigned char ucT);
void GXInitTlutObj(GXTlutObj *pxTlut, void *pvLut, int eFormat, unsigned short usEntries);
void GXSetIndTexCoordScale(int eIndStage, int eScaleS, int eScaleT);
// Tex coord generator, no normalisation, identity post-transform.
static inline void GXSetTexCoordGen(int eTexCoord, int eFunction, int eSource, unsigned long ulMatrix)
{
    GXSetTexCoordGen2(eTexCoord, eFunction, eSource, ulMatrix, 0, 125);
}
void GXSetChanAmbColor(int eChannel, GXColor xColour);
void GXSetChanMatColor(int eChannel, GXColor xColour);
// Hardware lights.
typedef struct _GXLightObj { unsigned long dummy[16]; } GXLightObj;
void GXInitLightPos(GXLightObj *pxLight, float fX, float fY, float fZ);
void GXInitLightDir(GXLightObj *pxLight, float fX, float fY, float fZ);
void GXInitLightColor(GXLightObj *pxLight, GXColor xColour);
void GXInitLightAttnA(GXLightObj *pxLight, float fA0, float fA1, float fA2);
void GXInitLightDistAttn(GXLightObj *pxLight, float fReferenceDistance, float fReferenceBrightness, int eFunction);
void GXLoadLightObjImm(const GXLightObj *pxLight, int eLight);
void GXSetZScaleOffset(float fScale, float fOffset);

void PSMTXIdentity(Mtx afMatrix);
void PSMTXScale(Mtx afMatrix, float fX, float fY, float fZ);
void PSMTXConcat(const float (*pafA)[4], const float (*pafB)[4], float (*pafAB)[4]);
unsigned long PSMTXInverse(const float (*pafSource)[4], float (*pafInverse)[4]);
void PSMTXTranspose(const float (*pafSource)[4], float (*pafTranspose)[4]);
void PSMTXTrans(float (*pafMatrix)[4], float fX, float fY, float fZ);
void GXLoadPosMtxImm(const float (*pafMatrix)[4], unsigned long ulID);
void GXLoadNrmMtxImm(const float (*pafMatrix)[4], unsigned long ulID);
void GXCallDisplayList(const void *pvList, unsigned long ulNumberOfBytes);
void GXSetProjection(const float (*pafMatrix)[4], int eType);
void PSMTXCopy(const float (*pafSource)[4], float (*pafDestination)[4]);

typedef union PPCWGPipe {
    unsigned char u8;
    signed char s8;
    unsigned short u16;
    short s16;
    unsigned long u32;
    long s32;
    float f32;
} PPCWGPipe;
}

#define GXWGFifo (*(volatile PPCWGPipe *)0xcc008000)

inline void GXPosition3s16(short sX, short sY, short sZ)
{
    GXWGFifo.s16 = sX;
    GXWGFifo.s16 = sY;
    GXWGFifo.s16 = sZ;
}

inline void GXPosition2s16(short sX, short sY)
{
    GXWGFifo.s16 = sX;
    GXWGFifo.s16 = sY;
}

inline void GXTexCoord2s16(short sS, short sT)
{
    GXWGFifo.s16 = sS;
    GXWGFifo.s16 = sT;
}

// 8-bit position index.
inline void GXPosition1x8(unsigned char ucIndex)
{
    GXWGFifo.u8 = ucIndex;
}

inline void GXPosition3f32(float fX, float fY, float fZ)
{
    GXWGFifo.f32 = fX;
    GXWGFifo.f32 = fY;
    GXWGFifo.f32 = fZ;
}

// Indexed position, normal, texture-coordinate and colour writes.
inline void GXPosition1x16(unsigned short usIndex)
{
    GXWGFifo.u16 = usIndex;
}

inline void GXNormal1x8(unsigned char ucIndex)
{
    GXWGFifo.u8 = ucIndex;
}

inline void GXNormal1x16(unsigned short usIndex)
{
    GXWGFifo.u16 = usIndex;
}

inline void GXTexCoord1x16(unsigned short usIndex)
{
    GXWGFifo.u16 = usIndex;
}

inline void GXColor1x16(unsigned short usIndex)
{
    GXWGFifo.u16 = usIndex;
}

inline void GXColor1u32(unsigned long ulColour)
{
    GXWGFifo.u32 = ulColour;
}

// 2-D position.
inline void GXPosition2f32(float fX, float fY)
{
    GXWGFifo.f32 = fX;
    GXWGFifo.f32 = fY;
}

inline void GXTexCoord2f32(float fS, float fT)
{
    GXWGFifo.f32 = fS;
    GXWGFifo.f32 = fT;
}

inline void GXEnd()
{
}

// Frame: render modes, command FIFO, draw sync, display copy, video set-up.
extern "C" {
typedef struct _GXRenderModeObj {
    unsigned long viTVmode;             // 0x00
    unsigned short fbWidth;             // 0x04
    unsigned short efbHeight;           // 0x06
    unsigned short xfbHeight;           // 0x08
    unsigned short viXOrigin;           // 0x0A
    unsigned short viYOrigin;           // 0x0C
    unsigned short viWidth;             // 0x0E
    unsigned short viHeight;            // 0x10
    unsigned long xFBmode;              // 0x14
    unsigned char field_rendering;      // 0x18
    unsigned char aa;                   // 0x19
    unsigned char sample_pattern[12][2];    // 0x1A
    unsigned char vfilter[7];           // 0x32
} GXRenderModeObj;
typedef struct _GXFifoObj { unsigned char pad[128]; } GXFifoObj;
extern GXRenderModeObj GXNtsc480IntDf;
extern GXRenderModeObj GXNtsc480Prog;
extern GXRenderModeObj GXPal528IntDf;
GXFifoObj *GXInit(void *pvBase, unsigned long ulSize);
void GXInitFifoBase(GXFifoObj *pxFifo, void *pvBase, unsigned long ulSize);
void GXSetCPUFifo(GXFifoObj *pxFifo);
void GXSetGPFifo(GXFifoObj *pxFifo);
void GXGetCPUFifo(GXFifoObj *pxFifo);
void GXGetGPFifo(GXFifoObj *pxFifo);
void GXGetFifoPtrs(GXFifoObj *pxFifo, void **ppvReadPtr, void **ppvWritePtr);
void GXSetCurrentGXThread(void);
void GXFlush(void);
void GXDrawDone(void);
void GXSetDrawSync(unsigned short usToken);
typedef void (*GXDrawSyncCallback)(unsigned short usToken);
typedef void (*GXDrawDoneCallback)(void);
typedef void (*GXBreakPtCallback)(void);
GXDrawSyncCallback GXSetDrawSyncCallback(GXDrawSyncCallback pfnCallback);
GXDrawDoneCallback GXSetDrawDoneCallback(GXDrawDoneCallback pfnCallback);
GXBreakPtCallback GXSetBreakPtCallback(GXBreakPtCallback pfnCallback);
void GXEnableBreakPt(void *pvBreakPoint);
void GXDisableBreakPt(void);
void GXAdjustForOverscan(const GXRenderModeObj *pxIn, GXRenderModeObj *pxOut, unsigned short usHorizontal,
                         unsigned short usVertical);
float GXGetYScaleFactor(unsigned short usEFBHeight, unsigned short usXFBHeight);
unsigned long GXSetDispCopyYScale(float fYScale);
void GXSetDispCopySrc(unsigned short usLeft, unsigned short usTop, unsigned short usWidth, unsigned short usHeight);
void GXSetDispCopyDst(unsigned short usWidth, unsigned short usHeight);
void GXSetCopyFilter(unsigned char ucAntiAlias, const unsigned char aaucSamplePattern[12][2], unsigned char ucVerticalFilter,
                     const unsigned char aucVerticalFilter[7]);
void GXSetDispCopyGamma(int eGamma);
void GXSetPixelFmt(int ePixelFormat, int eZFormat);
void GXCopyDisp(void *pvDestination, unsigned char ucClear);
void GXSetColorUpdate(unsigned char ucUpdateEnable);
void GXSetViewportJitter(float fLeft, float fTop, float fWidth, float fHeight, float fNear, float fFar,
                         unsigned long ulField);
void GXInitSpecularDir(GXLightObj *pxLight, float fX, float fY, float fZ);
void GXInitLightAttn(GXLightObj *pxLight, float fA0, float fA1, float fA2, float fK0, float fK1, float fK2);
}

#endif
