#ifndef SIMP_WII_TEVHELPERS_H
#define SIMP_WII_TEVHELPERS_H
// Wii TEV (texture environment) helpers: colour and alpha stages, indirect stages, tex gens, swaps, and the
// full TEV descriptor (2624 bytes) the renderer fills once and dispatches to the GPU. All header inlines.
#include "RVL_GX.h"

enum _GXTlut {
    GX_TLUT0, GX_TLUT1, GX_TLUT2, GX_TLUT3, GX_TLUT4, GX_TLUT5, GX_TLUT6, GX_TLUT7, GX_TLUT8, GX_TLUT9, GX_TLUT10,
    GX_TLUT11, GX_TLUT12, GX_TLUT13, GX_TLUT14, GX_TLUT15, GX_BIGTLUT0, GX_BIGTLUT1, GX_BIGTLUT2, GX_BIGTLUT3
};

// One TEV colour stage: four inputs, the destination, the operation and the constant colour.
class TevColourStage {
public:
    _GXTevColorArg m_Inputs[4];
    _GXTevRegID m_Dest;
    _GXTevOp m_Op;
    _GXTevBias m_Bias;
    _GXTevScale m_Scale;
    unsigned char m_Clamp;
    _GXTevKColorSel m_kColorSel;
    TevColourStage()
    {
        m_Inputs[0] = GX_CC_ZERO;
        m_Inputs[1] = GX_CC_ZERO;
        m_Inputs[2] = GX_CC_ZERO;
        m_Inputs[3] = GX_CC_CPREV;
        m_Dest = GX_TEVPREV;
        m_Op = GX_TEV_ADD;
        m_Bias = GX_TB_ZERO;
        m_Scale = GX_CS_SCALE_1;
        m_Clamp = 0;
        m_kColorSel = GX_TEV_KCSEL_K0;
    }
    TevColourStage(_GXTevColorArg eA, _GXTevColorArg eB, _GXTevColorArg eC, _GXTevColorArg eD,
                   _GXTevRegID eDest = GX_TEVPREV, _GXTevOp eOp = GX_TEV_ADD, _GXTevBias eBias = GX_TB_ZERO,
                   _GXTevScale eScale = GX_CS_SCALE_1, unsigned char ucClamp = 1,
                   _GXTevKColorSel eKColorSel = GX_TEV_KCSEL_K0)
    {
        m_Inputs[0] = eA;
        m_Inputs[1] = eB;
        m_Inputs[2] = eC;
        m_Inputs[3] = eD;
        m_Dest = eDest;
        m_Op = eOp;
        m_Bias = eBias;
        m_Scale = eScale;
        m_Clamp = ucClamp;
        m_kColorSel = eKColorSel;
    }
    void SetColourSel(_GXTevKColorSel eKColorSel) { m_kColorSel = eKColorSel; }
};

// One TEV alpha stage: four inputs, the operation, the destination and the constant alpha.
class TevAlphaStage {
public:
    _GXTevAlphaArg m_Inputs[4];
    _GXTevOp m_Op;
    _GXTevBias m_Bias;
    _GXTevScale m_Scale;
    unsigned char m_Clamp;
    _GXTevRegID m_Dest;
    _GXTevKAlphaSel m_kAlphaSel;
    TevAlphaStage()
    {
        m_Inputs[0] = GX_CA_ZERO;
        m_Inputs[1] = GX_CA_ZERO;
        m_Inputs[2] = GX_CA_ZERO;
        m_Inputs[3] = GX_CA_APREV;
        m_Dest = GX_TEVPREV;
        m_Op = GX_TEV_ADD;
        m_Bias = GX_TB_ZERO;
        m_Scale = GX_CS_SCALE_1;
        m_Clamp = 0;
        m_kAlphaSel = GX_TEV_KASEL_K0_A;
    }
    TevAlphaStage(_GXTevAlphaArg eA, _GXTevAlphaArg eB, _GXTevAlphaArg eC, _GXTevAlphaArg eD,
                  _GXTevRegID eDest = GX_TEVPREV, _GXTevOp eOp = GX_TEV_ADD, _GXTevBias eBias = GX_TB_ZERO,
                  _GXTevScale eScale = GX_CS_SCALE_1, unsigned char ucClamp = 1,
                  _GXTevKAlphaSel eKAlphaSel = GX_TEV_KASEL_K0_A)
    {
        m_Inputs[0] = eA;
        m_Inputs[1] = eB;
        m_Inputs[2] = eC;
        m_Inputs[3] = eD;
        m_Dest = eDest;
        m_Op = eOp;
        m_Bias = eBias;
        m_Scale = eScale;
        m_Clamp = ucClamp;
        m_kAlphaSel = eKAlphaSel;
    }
    void SetAlphaSel(_GXTevKAlphaSel eKAlphaSel) { m_kAlphaSel = eKAlphaSel; }
};

// A TEV stage's indirect texturing setup.
class TevStageIndirection {
public:
    bool m_bActive;
    int m_ID, m_IndTexMtxID, m_Format, m_Bias, m_Matrix, m_WrapS, m_WrapT;
    unsigned char m_AddPrev, m_IndLod;
    int m_Alpha;
    TevStageIndirection()
    {
        m_bActive = false;
        m_ID = 0;
        m_Format = 0;
        m_Bias = 0;
        m_Matrix = 0;
        m_WrapS = 0;
        m_WrapT = 0;
        m_AddPrev = 0;
        m_IndLod = 0;
        m_Alpha = 0;
    }
    TevStageIndirection(_GXIndTexStageID eStage, _GXIndTexMtxID eMatrix)
    {
        m_bActive = true;
        m_ID = eStage;
        m_Format = 0;
        m_Bias = 0;
        m_Matrix = eMatrix;
        m_WrapS = 6;
        m_WrapT = 6;
        m_AddPrev = 0;
        m_IndLod = 0;
        m_Alpha = 0;
    }
};

// A full TEV stage: colour, alpha, the texture coordinate, map and channel, the swaps and the indirection.
class TevStage {
public:
    TevColourStage m_Colour;
    TevAlphaStage m_Alpha;
    _GXTexCoordID m_TexCoordID;
    _GXTexMapID m_TexMapID;
    _GXChannelID m_ChannelID;
    _GXTevSwapSel m_RasSwap, m_TexSwap;
    TevStageIndirection m_Indirection;
    TevStage()
    {
        m_TexCoordID = GX_TEXCOORD_NULL;
        m_TexMapID = GX_TEXMAP_NULL;
        m_ChannelID = GX_COLOR_NULL;
        m_RasSwap = GX_TEV_SWAP0;
        m_TexSwap = GX_TEV_SWAP0;
    }
    TevStage(const TevColourStage &xColour, const TevAlphaStage &xAlpha, _GXTexCoordID eTexCoord = GX_TEXCOORD_NULL,
             _GXTexMapID eTexMap = GX_TEXMAP_NULL, _GXChannelID eChannel = GX_COLOR_NULL,
             _GXTevSwapSel eRasSwap = GX_TEV_SWAP0, _GXTevSwapSel eTexSwap = GX_TEV_SWAP0)
        : m_Colour(xColour), m_Alpha(xAlpha)
    {
        m_TexCoordID = eTexCoord;
        m_TexMapID = eTexMap;
        m_ChannelID = eChannel;
        m_RasSwap = eRasSwap;
        m_TexSwap = eTexSwap;
    }
    TevStage(const TevColourStage &xColour, _GXTexCoordID eTexCoord = GX_TEXCOORD_NULL,
             _GXTexMapID eTexMap = GX_TEXMAP_NULL, _GXChannelID eChannel = GX_COLOR_NULL,
             _GXTevSwapSel eRasSwap = GX_TEV_SWAP0, _GXTevSwapSel eTexSwap = GX_TEV_SWAP0)
        : m_Colour(xColour)
    {
        m_TexCoordID = eTexCoord;
        m_TexMapID = eTexMap;
        m_ChannelID = eChannel;
        m_RasSwap = eRasSwap;
        m_TexSwap = eTexSwap;
    }
    TevStage(const TevAlphaStage &xAlpha, _GXTexCoordID eTexCoord = GX_TEXCOORD_NULL,
             _GXTexMapID eTexMap = GX_TEXMAP_NULL, _GXChannelID eChannel = GX_COLOR_NULL,
             _GXTevSwapSel eRasSwap = GX_TEV_SWAP0, _GXTevSwapSel eTexSwap = GX_TEV_SWAP0)
        : m_Alpha(xAlpha)
    {
        m_TexCoordID = eTexCoord;
        m_TexMapID = eTexMap;
        m_ChannelID = eChannel;
        m_RasSwap = eRasSwap;
        m_TexSwap = eTexSwap;
    }
    TevStage(const TevAlphaStage &xAlpha, const TevStageIndirection &xIndirection,
             _GXTexCoordID eTexCoord = GX_TEXCOORD_NULL, _GXTexMapID eTexMap = GX_TEXMAP_NULL,
             _GXChannelID eChannel = GX_COLOR_NULL, _GXTevSwapSel eRasSwap = GX_TEV_SWAP0,
             _GXTevSwapSel eTexSwap = GX_TEV_SWAP0)
        : m_Alpha(xAlpha), m_Indirection(xIndirection)
    {
        m_TexCoordID = eTexCoord;
        m_TexMapID = eTexMap;
        m_ChannelID = eChannel;
        m_RasSwap = eRasSwap;
        m_TexSwap = eTexSwap;
    }
    TevColourStage &Colour() { return m_Colour; }
    TevAlphaStage &Alpha() { return m_Alpha; }
    void SetTexSwap(_GXTevSwapSel eTexSwap) { m_TexSwap = eTexSwap; }
};

// A swap table entry: the channel each output channel reads.
class TevSwap {
public:
    _GXTevColorChan m_r, m_g, m_b, m_a;
    TevSwap() : m_r(GX_CH_RED), m_g(GX_CH_GREEN), m_b(GX_CH_BLUE), m_a(GX_CH_ALPHA) {}
    TevSwap(_GXTevColorChan eR, _GXTevColorChan eG, _GXTevColorChan eB, _GXTevColorChan eA)
        : m_r(eR), m_g(eG), m_b(eB), m_a(eA) {}
};

// An indirect texture lookup: the coordinate and the map.
class TevIndirection {
public:
    _GXTexCoordID m_TexCoord;
    _GXTexMapID m_TexMap;
    TevIndirection() : m_TexCoord(GX_TEXCOORD0), m_TexMap(GX_TEXMAP0) {}
    TevIndirection(_GXTexCoordID eTexCoord, _GXTexMapID eTexMap) : m_TexCoord(eTexCoord), m_TexMap(eTexMap) {}
};

// A texture coordinate generator.
class TexGen {
public:
    _GXTexGenType m_func;
    _GXTexGenSrc m_src_param;
    unsigned long m_mtx;
    TexGen() : m_func(GX_TG_MTX2x4), m_src_param(GX_TG_TEX0), m_mtx(60) {}
    TexGen(_GXTexCoordID eTexCoord) : m_func(GX_TG_MTX2x4), m_src_param((_GXTexGenSrc)(GX_TG_TEX0 + eTexCoord)),
                                      m_mtx(60) {}
    TexGen(_GXTexGenType eFunc, _GXTexGenSrc eSrc, unsigned long uMtx) : m_func(eFunc), m_src_param(eSrc), m_mtx(uMtx) {}
    void SetMtx(unsigned long uMtx) { m_mtx = uMtx; }
};

// Complete TEV setup: stages, tex gens, swaps, indirections, textures, lookup tables, constant colours and
// texture matrices. Dispatch sends it to the GPU.
class TevDescriptor {
public:
    unsigned int m_uNumStages, m_uNumTexGens, m_uNumIndirections;
    unsigned int m_uPresentKonst, m_uNumColours, m_uPresentSwaps;
    TevStage m_Stages[16];
    TexGen m_TexGens[8];
    TevSwap m_TevSwaps[4];
    TevIndirection m_Indirections[4];
    _GXTexObj *m_Textures[8];
    _GXTlutObj *m_Tluts[20];
    _GXColor m_Konsts[4];
    float (*m_TexMtxs[10])[3][4];
    TevDescriptor()
    {
        m_uNumStages = 0;
        m_uNumTexGens = 0;
        m_uNumIndirections = 0;
        m_uPresentKonst = 0;
        m_uNumColours = 0;
        m_uPresentSwaps = 15;
        for (unsigned int i = 0; i < 8; ++i) m_Textures[i] = 0;
        for (unsigned int i = 0; i < 20; ++i) m_Tluts[i] = 0;
        for (unsigned int i = 0; i < 10; ++i) m_TexMtxs[i] = 0;
    }
    void SetNumStages(unsigned int uNumStages) { m_uNumStages = uNumStages; }
    void SetNumTexGens(unsigned int uNumTexGens) { m_uNumTexGens = uNumTexGens; }
    void SetNumColours(unsigned int uNumColours) { m_uNumColours = uNumColours; }
    void SetPresentSwaps(unsigned int uPresentSwaps) { m_uPresentSwaps = uPresentSwaps; }
    TevStage &Stage(_GXTevStageID eStage) { return m_Stages[eStage]; }
    // Appends a stage. Takes the next free stage ID, then copies the stage into it.
    void AddStage(const TevStage &xStage)
    {
        unsigned int uStage = m_uNumStages++;
        _GXTevStageID eStage = (_GXTevStageID)uStage;
        Stage(eStage) = xStage;
    }
    TexGen &Texgen(_GXTexCoordID eTexCoord) { return m_TexGens[eTexCoord]; }
    void AddTexgen(const TexGen &xTexGen) { m_TexGens[m_uNumTexGens++] = xTexGen; }
    TevSwap &Swap(_GXTevSwapSel eSwap) { return m_TevSwaps[eSwap]; }
    void AddIndirection(const TevIndirection &xIndirection) { m_Indirections[m_uNumIndirections++] = xIndirection; }
    _GXTexObj *&Texture(_GXTexMapID eTexMap) { return m_Textures[eTexMap]; }
    _GXTlutObj *&Tlut(_GXTlut eTlut) { return m_Tluts[eTlut]; }
    _GXColor &Konst(_GXTevKColorID eKonst)
    {
        m_uPresentKonst |= 1 << eKonst;
        return m_Konsts[eKonst];
    }
    void SetKonst(_GXTevKColorID eKonst, float fR, float fG, float fB, float fA)
    {
        unsigned int index = eKonst;
        m_uPresentKonst |= 1 << index;
        m_Konsts[index].r = (unsigned char)(fR * 255.0f);
        m_Konsts[index].g = (unsigned char)(fG * 255.0f);
        m_Konsts[index].b = (unsigned char)(fB * 255.0f);
        m_Konsts[index].a = (unsigned char)(fA * 255.0f);
    }
    static unsigned int MtxID(unsigned int i)
    {
        static unsigned int ids[11] = {30, 33, 36, 39, 42, 45, 48, 51, 54, 57, 60};
        return ids[i];
    }
    float (*&Matrix(_GXTexMtx eTexMtx))[3][4]
    {
        unsigned int i;
        switch (eTexMtx) {
        case GX_TEXMTX0: i = 0; break;
        case GX_TEXMTX1: i = 1; break;
        case GX_TEXMTX2: i = 2; break;
        case GX_TEXMTX3: i = 3; break;
        case GX_TEXMTX4: i = 4; break;
        case GX_TEXMTX5: i = 5; break;
        case GX_TEXMTX6: i = 6; break;
        case GX_TEXMTX7: i = 7; break;
        case GX_TEXMTX8: i = 8; break;
        case GX_TEXMTX9: i = 9; break;
        default: i = 0; break;
        }
        return m_TexMtxs[i];
    }
    inline void Dispatch() const;
};

// Sends the setup to the GPU: channels, constant colours, lookup tables, textures, texture matrices, swap tables,
// tex gens, indirect stages and every TEV stage's order, indirection, inputs and operations.
inline void TevDescriptor::Dispatch() const
{
    GXSetNumChans(m_uNumColours);
    unsigned int i;
    unsigned int mask = m_uPresentKonst;
    for (i = 0; mask; ++i) {
        if (mask & 1)
            GXSetTevKColor(i, m_Konsts[i]);
        mask >>= 1;
    }
    for (i = 0; i < 20; ++i)
        if (m_Tluts[i])
            GXLoadTlut(m_Tluts[i], i);
    for (i = 0; i < 8; ++i)
        if (m_Textures[i])
            GXLoadTexObj(m_Textures[i], i);
    for (i = 0; i < 10; ++i)
        if (m_TexMtxs[i])
            GXLoadTexMtxImm(*m_TexMtxs[i], MtxID(i), 1);
    mask = m_uPresentSwaps;
    for (i = 0; mask && i < 64; ++i) {
        if (mask & 1)
            GXSetTevSwapModeTable(i, m_TevSwaps[i].m_r, m_TevSwaps[i].m_g, m_TevSwaps[i].m_b, m_TevSwaps[i].m_a);
        mask >>= 1;
    }
    GXSetNumTexGens(m_uNumTexGens);
    for (i = 0; i < m_uNumTexGens; ++i)
        GXSetTexCoordGen(i, m_TexGens[i].m_func, m_TexGens[i].m_src_param, m_TexGens[i].m_mtx);
    GXSetNumIndStages(m_uNumIndirections);
    for (i = 0; i < m_uNumIndirections; ++i)
        GXSetIndTexOrder(i, m_Indirections[i].m_TexCoord, m_Indirections[i].m_TexMap);
    GXSetNumTevStages(m_uNumStages);
    for (i = 0; i < m_uNumStages; ++i) {
        GXSetTevSwapMode(i, m_Stages[i].m_RasSwap, m_Stages[i].m_TexSwap);
        GXSetTevOrder(i, m_Stages[i].m_TexCoordID, m_Stages[i].m_TexMapID, m_Stages[i].m_ChannelID);
        if (m_Stages[i].m_Indirection.m_bActive)
            GXSetTevIndirect(i, m_Stages[i].m_Indirection.m_ID, m_Stages[i].m_Indirection.m_Format,
                             m_Stages[i].m_Indirection.m_Bias, m_Stages[i].m_Indirection.m_Matrix,
                             m_Stages[i].m_Indirection.m_WrapS, m_Stages[i].m_Indirection.m_WrapT,
                             m_Stages[i].m_Indirection.m_AddPrev, m_Stages[i].m_Indirection.m_IndLod,
                             m_Stages[i].m_Indirection.m_Alpha);
        else
            GXSetTevDirect(i);
        if (m_Stages[i].m_Colour.m_Inputs[0] == GX_CC_KONST || m_Stages[i].m_Colour.m_Inputs[1] == GX_CC_KONST ||
            m_Stages[i].m_Colour.m_Inputs[2] == GX_CC_KONST || m_Stages[i].m_Colour.m_Inputs[3] == GX_CC_KONST)
            GXSetTevKColorSel(i, m_Stages[i].m_Colour.m_kColorSel);
        GXSetTevColorIn(i, m_Stages[i].m_Colour.m_Inputs[0], m_Stages[i].m_Colour.m_Inputs[1],
                        m_Stages[i].m_Colour.m_Inputs[2], m_Stages[i].m_Colour.m_Inputs[3]);
        GXSetTevColorOp(i, m_Stages[i].m_Colour.m_Op, m_Stages[i].m_Colour.m_Bias, m_Stages[i].m_Colour.m_Scale,
                        m_Stages[i].m_Colour.m_Clamp, m_Stages[i].m_Colour.m_Dest);
        if (m_Stages[i].m_Alpha.m_Inputs[0] == GX_CA_KONST || m_Stages[i].m_Alpha.m_Inputs[1] == GX_CA_KONST ||
            m_Stages[i].m_Alpha.m_Inputs[2] == GX_CA_KONST || m_Stages[i].m_Alpha.m_Inputs[3] == GX_CA_KONST)
            GXSetTevKAlphaSel(i, m_Stages[i].m_Alpha.m_kAlphaSel);
        GXSetTevAlphaIn(i, m_Stages[i].m_Alpha.m_Inputs[0], m_Stages[i].m_Alpha.m_Inputs[1],
                        m_Stages[i].m_Alpha.m_Inputs[2], m_Stages[i].m_Alpha.m_Inputs[3]);
        GXSetTevAlphaOp(i, m_Stages[i].m_Alpha.m_Op, m_Stages[i].m_Alpha.m_Bias, m_Stages[i].m_Alpha.m_Scale,
                        m_Stages[i].m_Alpha.m_Clamp, m_Stages[i].m_Alpha.m_Dest);
    }
}

// Layout checks
typedef char WiiColourStageSize[sizeof(TevColourStage) == 40 ? 1 : -1];
typedef char WiiAlphaStageSize[sizeof(TevAlphaStage) == 40 ? 1 : -1];
typedef char WiiTevStageSize[sizeof(TevStage) == 140 ? 1 : -1];
typedef char WiiTevDescriptorSize[sizeof(TevDescriptor) == 2624 ? 1 : -1];
typedef char WiiTexgenOffset[(unsigned int)&((TevDescriptor *)0)->m_TexGens == 2264 ? 1 : -1];
typedef char WiiKonstOffset[(unsigned int)&((TevDescriptor *)0)->m_Konsts == 2568 ? 1 : -1];
#endif
