// Wii half of TSG's special effects: outline lines, plus the glow and translucent passes for hierarchies, skins
// and strips, all drawn through GX display lists and TEV set-ups.
#include "Simp_Wii_SpecialFX.h"
#include "Simp_Wii_RenderViews.h"
#include "Simp_Wii_TevHelpers.h"
#include "Asura_MemoryManagement_System.h"

#include "Asura_RGBA.h"
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
static Asura_RGBA SIMP_OUTLINE_COLOUR(0,0,0,1);
static Asura_RGBA SIMP_DARKEN_COLOUR(0,0,0,0.25f);
static TevDescriptor s_TevDesc_RenderStrip;
static TevDescriptor s_TevDesc_RenderStrip_AlphaTex;
static TevDescriptor s_TevDesc_RenderStrip_Glow;
static TevDescriptor s_TevDesc_RenderStrip_GlowAlphaTex;
static TevDescriptor s_TevDesc_RenderStrip_Translucent1a;
static TevDescriptor s_TevDesc_RenderStrip_Translucent1b;
static TevDescriptor s_TevDesc_RenderStrip_Translucent1b_AlphaTex;
static TevDescriptor s_TevDesc_RenderStrip_Translucent2;
static TevDescriptor s_TevDesc_RenderFilteredStrip;
static TevDescriptor s_TevDesc_RenderDarkenedStrip;
unsigned int Simp_Wii_SpecialFX::s_uCurrentDynamicID;
bool Simp_Wii_SpecialFX::s_bRenderWithGlow;

inline void WiiMatrixFromParts(float world[3][4], const Asura_Matrix_3x3 &orientation, const Asura_Vector_3 &position)
{
    world[0][0]=orientation.Element[0][0]; world[0][1]=orientation.Element[0][1]; world[0][2]=orientation.Element[0][2]; world[0][3]=position.x;
    world[1][0]=orientation.Element[1][0]; world[1][1]=orientation.Element[1][1]; world[1][2]=orientation.Element[1][2]; world[1][3]=position.y;
    world[2][0]=orientation.Element[2][0]; world[2][1]=orientation.Element[2][1]; world[2][2]=orientation.Element[2][2]; world[2][3]=position.z;
}

// Calls a display list when it has one.
// NOTE: the length is read inside the redundant null test, as in the original.
inline void WiiCallDisplayList(const void *data, const unsigned int &size)
{
    if (data) GXCallDisplayList(data,size);
}
// The colour word written for a vertex, with the glow tag.
// NOTE: these small inlines keep the original's temporaries; they emit no functions of their own.
inline unsigned int WiiEncodeVertexTag(unsigned int colour, bool glow)
{
    unsigned int low=colour&15;
    unsigned int high=(colour>>4)&15;
    unsigned int blue=glow ? 15 : 4;
    return (high<<20)|((low<<16)|(blue<<8));
}
inline unsigned int WiiHighestStripIndex(const Asura_GX_Hierarchy *hierarchy, unsigned int strip)
{ return hierarchy->m_pxStrips[strip].m_uHighestStripIndex; }

inline bool WiiModuleVisible(unsigned int module, unsigned char mask)
{
    return !Asura_Module_System::s_xHandler.RenderList ? false :
        (Asura_Module_System::s_xHandler.RenderList[module]&mask)!=0;
}



#pragma dont_inline on
void Simp_Wii_SpecialFX::Initialize()
{
    // NOTE: the colours are copied as the original does, with the first one 8-byte aligned.
    _GXColor red={255,0,0,0};
    _GXColor green={0,255,0,0}, blue={0,0,255,0};
    s_TevDesc_RenderFilteredStrip.SetPresentSwaps(0);
    s_TevDesc_RenderFilteredStrip.AddStage(TevStage(
        TevColourStage(GX_CC_ZERO,GX_CC_ZERO,GX_CC_ZERO,GX_CC_TEXC),
        TevAlphaStage(GX_CA_ZERO,GX_CA_ZERO,GX_CA_ZERO,GX_CA_ZERO,GX_TEVPREV,GX_TEV_ADD,GX_TB_ADDHALF,GX_CS_SCALE_2),
        GX_TEXCOORD0,GX_TEXMAP0,GX_COLOR0A0));
    s_TevDesc_RenderFilteredStrip.AddStage(TevStage(
        TevAlphaStage(GX_CA_ZERO,GX_CA_ZERO,GX_CA_ZERO,GX_CA_TEXA),GX_TEXCOORD0,GX_TEXMAP1,GX_COLOR0A0));
    s_TevDesc_RenderFilteredStrip.Stage(GX_TEVSTAGE1).SetTexSwap(GX_TEV_SWAP1);
    s_TevDesc_RenderFilteredStrip.SetNumColours(0);
    s_TevDesc_RenderFilteredStrip.SetNumTexGens(1);

    s_TevDesc_RenderDarkenedStrip.SetPresentSwaps(0);
    s_TevDesc_RenderDarkenedStrip.AddStage(TevStage(
        TevColourStage(GX_CC_ZERO,GX_CC_KONST,GX_CC_TEXC,GX_CC_ZERO),
        TevAlphaStage(GX_CA_ZERO,GX_CA_ZERO,GX_CA_ZERO,GX_CA_ZERO,GX_TEVPREV,GX_TEV_ADD,GX_TB_ADDHALF,GX_CS_SCALE_2),
        GX_TEXCOORD0,GX_TEXMAP0,GX_COLOR0A0));
    s_TevDesc_RenderDarkenedStrip.AddStage(TevStage(
        TevAlphaStage(GX_CA_ZERO,GX_CA_ZERO,GX_CA_ZERO,GX_CA_TEXA),GX_TEXCOORD0,GX_TEXMAP1,GX_COLOR0A0));
    s_TevDesc_RenderDarkenedStrip.Stage(GX_TEVSTAGE0).Colour().SetColourSel(GX_TEV_KCSEL_K0);
    s_TevDesc_RenderDarkenedStrip.Stage(GX_TEVSTAGE1).SetTexSwap(GX_TEV_SWAP1);
    s_TevDesc_RenderDarkenedStrip.SetKonst(GX_KCOLOR0,1-SIMP_DARKEN_COLOUR.m_fA,1-SIMP_DARKEN_COLOUR.m_fA,1-SIMP_DARKEN_COLOUR.m_fA,1);
    s_TevDesc_RenderDarkenedStrip.SetNumColours(0);
    s_TevDesc_RenderDarkenedStrip.SetNumTexGens(1);

    s_TevDesc_RenderStrip.SetPresentSwaps(0);
    s_TevDesc_RenderStrip_AlphaTex.SetPresentSwaps(0);
    s_TevDesc_RenderStrip_Translucent1a.SetPresentSwaps(0);
    s_TevDesc_RenderStrip_Translucent1b.SetPresentSwaps(0);
    s_TevDesc_RenderStrip_Translucent1b_AlphaTex.SetPresentSwaps(0);
    s_TevDesc_RenderStrip_Translucent2.SetPresentSwaps(0);
    s_TevDesc_RenderStrip.Konst(GX_KCOLOR0)=red;
    s_TevDesc_RenderStrip.Konst(GX_KCOLOR1)=blue;
    s_TevDesc_RenderStrip.AddStage(TevStage(
        TevColourStage(GX_CC_ZERO,GX_CC_TEXC,GX_CC_KONST,GX_CC_RASC),
        TevAlphaStage(GX_CA_ZERO,GX_CA_ZERO,GX_CA_ZERO,GX_CA_ZERO,GX_TEVPREV,GX_TEV_ADD,GX_TB_ADDHALF,GX_CS_SCALE_2),
        GX_TEXCOORD0,GX_TEXMAP0,GX_COLOR0A0));
    s_TevDesc_RenderStrip.SetNumColours(1);
    s_TevDesc_RenderStrip_AlphaTex=s_TevDesc_RenderStrip;
    s_TevDesc_RenderStrip.AddStage(TevStage(TevColourStage(GX_CC_ZERO,GX_CC_ONE,GX_CC_KONST,GX_CC_CPREV)));
    s_TevDesc_RenderStrip.Stage(GX_TEVSTAGE1).Colour().SetColourSel(GX_TEV_KCSEL_K1);
    s_TevDesc_RenderStrip.Stage(GX_TEVSTAGE1).SetTexSwap(GX_TEV_SWAP1);
    s_TevDesc_RenderStrip_AlphaTex.AddStage(TevStage(
        TevColourStage(GX_CC_ZERO,GX_CC_ONE,GX_CC_KONST,GX_CC_CPREV),
        TevAlphaStage(GX_CA_ZERO,GX_CA_TEXA,GX_CA_APREV,GX_CA_ZERO),GX_TEXCOORD0,GX_TEXMAP1));
    s_TevDesc_RenderStrip_AlphaTex.Stage(GX_TEVSTAGE1).SetTexSwap(GX_TEV_SWAP1);
    s_TevDesc_RenderStrip_AlphaTex.Stage(GX_TEVSTAGE1).Colour().SetColourSel(GX_TEV_KCSEL_K1);

    s_TevDesc_RenderStrip_Glow.AddStage(TevStage(
        TevColourStage(GX_CC_ZERO,GX_CC_TEXC,GX_CC_KONST,GX_CC_ZERO),
        TevAlphaStage(GX_CA_ZERO,GX_CA_ZERO,GX_CA_ZERO,GX_CA_ZERO,GX_TEVPREV,GX_TEV_ADD,GX_TB_ADDHALF,GX_CS_SCALE_2),
        GX_TEXCOORD0,GX_TEXMAP0));
    s_TevDesc_RenderStrip_Glow.AddStage(TevStage(TevColourStage(GX_CC_ZERO,GX_CC_ONE,GX_CC_KONST,GX_CC_CPREV)));
    s_TevDesc_RenderStrip_Glow.AddStage(TevStage(
        TevColourStage(GX_CC_ZERO,GX_CC_RASC,GX_CC_KONST,GX_CC_CPREV),GX_TEXCOORD_NULL,GX_TEXMAP_NULL,GX_COLOR0A0));
    s_TevDesc_RenderStrip_Glow.SetPresentSwaps(0);
    s_TevDesc_RenderStrip_Glow.SetNumColours(1);
    s_TevDesc_RenderStrip_Glow.SetNumTexGens(1);
    s_TevDesc_RenderStrip_Glow.Konst(GX_KCOLOR0)=red;
    s_TevDesc_RenderStrip_Glow.Konst(GX_KCOLOR1)=blue;
    s_TevDesc_RenderStrip_Glow.Konst(GX_KCOLOR2)=green;
    s_TevDesc_RenderStrip_Glow.Stage(GX_TEVSTAGE0).Colour().SetColourSel(GX_TEV_KCSEL_K0);
    s_TevDesc_RenderStrip_Glow.Stage(GX_TEVSTAGE1).Colour().SetColourSel(GX_TEV_KCSEL_K1);
    s_TevDesc_RenderStrip_Glow.Stage(GX_TEVSTAGE2).Colour().SetColourSel(GX_TEV_KCSEL_K2);

    s_TevDesc_RenderStrip_GlowAlphaTex.AddStage(TevStage(
        TevColourStage(GX_CC_ZERO,GX_CC_TEXC,GX_CC_KONST,GX_CC_ZERO),
        TevAlphaStage(GX_CA_TEXA,GX_CA_ZERO,GX_CA_ZERO,GX_CA_ZERO),GX_TEXCOORD0,GX_TEXMAP0));
    s_TevDesc_RenderStrip_GlowAlphaTex.AddStage(TevStage(
        TevColourStage(GX_CC_ZERO,GX_CC_ONE,GX_CC_KONST,GX_CC_CPREV),
        TevAlphaStage(GX_CA_ZERO,GX_CA_ZERO,GX_CA_ZERO,GX_CA_TEXA),GX_TEXCOORD0,GX_TEXMAP1));
    s_TevDesc_RenderStrip_GlowAlphaTex.AddStage(TevStage(
        TevColourStage(GX_CC_ZERO,GX_CC_RASC,GX_CC_KONST,GX_CC_CPREV),GX_TEXCOORD_NULL,GX_TEXMAP_NULL,GX_COLOR0A0));
    s_TevDesc_RenderStrip_GlowAlphaTex.SetPresentSwaps(0);
    s_TevDesc_RenderStrip_GlowAlphaTex.SetNumColours(1);
    s_TevDesc_RenderStrip_GlowAlphaTex.SetNumTexGens(1);
    s_TevDesc_RenderStrip_GlowAlphaTex.Konst(GX_KCOLOR0)=red;
    s_TevDesc_RenderStrip_GlowAlphaTex.Konst(GX_KCOLOR1)=blue;
    s_TevDesc_RenderStrip_GlowAlphaTex.Konst(GX_KCOLOR2)=green;
    s_TevDesc_RenderStrip_GlowAlphaTex.Stage(GX_TEVSTAGE0).Colour().SetColourSel(GX_TEV_KCSEL_K0);
    s_TevDesc_RenderStrip_GlowAlphaTex.Stage(GX_TEVSTAGE1).Colour().SetColourSel(GX_TEV_KCSEL_K1);
    // NOTE: the game really sets stage 1 again here, not stage 2.
    s_TevDesc_RenderStrip_GlowAlphaTex.Stage(GX_TEVSTAGE1).Colour().SetColourSel(GX_TEV_KCSEL_K2);
    s_TevDesc_RenderStrip_GlowAlphaTex.Stage(GX_TEVSTAGE2).SetTexSwap(GX_TEV_SWAP1);
    s_TevDesc_RenderStrip.SetNumTexGens(1);
    s_TevDesc_RenderStrip_AlphaTex.SetNumTexGens(1);

    s_TevDesc_RenderStrip_Translucent1a.SetKonst(GX_KCOLOR0,1,0,0,1);
    s_TevDesc_RenderStrip_Translucent1a.AddStage(TevStage(
        TevColourStage(GX_CC_ZERO,GX_CC_ZERO,GX_CC_ZERO,GX_CC_KONST),
        TevAlphaStage(GX_CA_ZERO,GX_CA_ZERO,GX_CA_ZERO,GX_CA_TEXA),GX_TEXCOORD0,GX_TEXMAP0));
    s_TevDesc_RenderStrip_Translucent1a.AddStage(TevStage(
        TevAlphaStage(GX_CA_ZERO,GX_CA_TEXA,GX_CA_APREV,GX_CA_ZERO),GX_TEXCOORD0,GX_TEXMAP1));
    s_TevDesc_RenderStrip_Translucent1b.SetKonst(GX_KCOLOR0,0,1,1,0);
    s_TevDesc_RenderStrip_Translucent1b.SetKonst(GX_KCOLOR1,0,0,0,0);
    s_TevDesc_RenderStrip_Translucent1b.AddStage(TevStage(
        TevColourStage(GX_CC_ZERO,GX_CC_ZERO,GX_CC_ZERO,GX_CC_KONST),
        TevAlphaStage(GX_CA_ZERO,GX_CA_ZERO,GX_CA_ZERO,GX_CA_TEXA),GX_TEXCOORD0,GX_TEXMAP0));
    s_TevDesc_RenderStrip_Translucent1b.Stage(GX_TEVSTAGE0).Colour().SetColourSel(GX_TEV_KCSEL_K1);
    s_TevDesc_RenderStrip_Translucent1b.SetNumColours(1);
    s_TevDesc_RenderStrip_Translucent1b_AlphaTex=s_TevDesc_RenderStrip_Translucent1b;
    s_TevDesc_RenderStrip_Translucent1b.AddStage(TevStage(
        TevColourStage(GX_CC_ZERO,GX_CC_RASC,GX_CC_KONST,GX_CC_CPREV),
        TevAlphaStage(GX_CA_ZERO,GX_CA_ZERO,GX_CA_ZERO,GX_CA_APREV),GX_TEXCOORD_NULL,GX_TEXMAP_NULL,GX_COLOR0A0));
    s_TevDesc_RenderStrip_Translucent1b_AlphaTex.AddStage(TevStage(
        TevColourStage(GX_CC_ZERO,GX_CC_RASC,GX_CC_KONST,GX_CC_CPREV),
        TevAlphaStage(GX_CA_ZERO,GX_CA_TEXA,GX_CA_APREV,GX_CA_ZERO),GX_TEXCOORD0,GX_TEXMAP1,GX_COLOR0A0));
    s_TevDesc_RenderStrip_Translucent1a.Stage(GX_TEVSTAGE1).SetTexSwap(GX_TEV_SWAP1);
    s_TevDesc_RenderStrip_Translucent1b_AlphaTex.Stage(GX_TEVSTAGE1).SetTexSwap(GX_TEV_SWAP1);
    s_TevDesc_RenderStrip_Translucent2.SetKonst(GX_KCOLOR3,1,1,1,0);
    s_TevDesc_RenderStrip_Translucent2.AddStage(TevStage(
        TevColourStage(GX_CC_ZERO,GX_CC_TEXC,GX_CC_KONST,GX_CC_ZERO),
        TevAlphaStage(GX_CA_ZERO,GX_CA_TEXA,GX_CA_KONST,GX_CA_ZERO),GX_TEXCOORD0,GX_TEXMAP0));
    s_TevDesc_RenderStrip_Translucent2.AddStage(TevStage(
        TevColourStage(GX_CC_ZERO,GX_CC_ONE,GX_CC_KONST,GX_CC_CPREV),
        TevAlphaStage(GX_CA_ZERO,GX_CA_APREV,GX_CA_TEXA,GX_CA_ZERO),GX_TEXCOORD0,GX_TEXMAP1));
    s_TevDesc_RenderStrip_Translucent2.Stage(GX_TEVSTAGE1).SetTexSwap(GX_TEV_SWAP1);
    s_TevDesc_RenderStrip_Translucent2.Stage(GX_TEVSTAGE0).Colour().SetColourSel(GX_TEV_KCSEL_K3);
    s_TevDesc_RenderStrip_Translucent2.Stage(GX_TEVSTAGE0).Alpha().SetAlphaSel(GX_TEV_KASEL_K3_A);
    s_TevDesc_RenderStrip_Translucent2.Stage(GX_TEVSTAGE1).Colour().SetColourSel(GX_TEV_KCSEL_K1);
    s_TevDesc_RenderStrip_Translucent2.Stage(GX_TEVSTAGE1).Alpha().SetAlphaSel(GX_TEV_KASEL_K1_A);
    s_TevDesc_RenderStrip_Translucent1a.SetNumTexGens(1);
    s_TevDesc_RenderStrip_Translucent1b.SetNumTexGens(1);
    s_TevDesc_RenderStrip_Translucent1b_AlphaTex.SetNumTexGens(1);
    s_TevDesc_RenderStrip_Translucent2.SetNumTexGens(1);
}
#pragma dont_inline reset

void Simp_Wii_SpecialFX::RenderFilteredEnvironment()
{
    Asura_GX_Environment::RenderSetup();
    for(int i=0;i<Asura_Camera::s_iNumberOfCameras;++i) {
        if (Asura_Camera::IsCameraActive(i)) {
            Asura_Camera::SetCameraIndex(i);
            Asura_Render::ApplyCameraSettings();
            unsigned int count=Asura_Module_System::s_xHandler.NumberOfModules;
            for(unsigned int module=0;module<count;++module) {
                if (WiiModuleVisible(module,Asura_Camera::s_ucCameraIndexBitFlag)) RenderFilteredModule(module);
            }
        }
    }
}

#pragma dont_inline on
void Simp_Wii_SpecialFX::RenderFilteredModule(unsigned int uModule)
{
    const Asura_GX_Env_Mesh *pxMesh=&Asura_GX_Environment::s_pxMeshStorage[uModule];
    pxMesh->SetupLighting();
    pxMesh->SetupArrays(uModule);
    for(unsigned int i=0;i<pxMesh->m_uNumberOfStrips;++i) {
        const Asura_GX_Env_Tristrip *pxStrip=&pxMesh->m_pxStrips[i];
        unsigned int project=Asura_Material_System::GetProjectFlags(pxStrip->m_iMaterialID);
        unsigned int initialFlags=Asura_Material_System::GetMaterialFlags(pxStrip->m_iMaterialID);
        if (((project&0x100)||(pxStrip->m_uStripFlags&1)) && !(initialFlags&0x80000)) {
            int iMaterialID=pxStrip->m_iMaterialID;
            unsigned int flags=Asura_Material_System::GetMaterialFlags(iMaterialID);
            Asura_GX_Texture_Management::SetTextureIndexTLUT(0,Asura_Material_System::GetTextureID(iMaterialID,0),g_xSimpsonsPaletteTlutObj);
            Asura_TextureAnimationOutput xTextureAnim;
            if (Asura_Material_System::GetTextureAnimationState(iMaterialID,0,&xTextureAnim)) {
                Asura_GX::InitialiseTevStages(flags,0,0,&xTextureAnim);
                s_TevDesc_RenderDarkenedStrip.Texgen(GX_TEXCOORD0).SetMtx(30);
                s_TevDesc_RenderFilteredStrip.Texgen(GX_TEXCOORD0).SetMtx(30);
            } else {
                Asura_GX::InitialiseTevStages(flags,0,0,0);
                s_TevDesc_RenderDarkenedStrip.Texgen(GX_TEXCOORD0).SetMtx(60);
                s_TevDesc_RenderFilteredStrip.Texgen(GX_TEXCOORD0).SetMtx(60);
            }
            if (flags&2) {
                Asura_Render::CurrentStates.RequestAlphaTest(true,10);
                Asura_Render::CurrentStates.RequestTranslucencyMode(ASURA_TRANSLUCENCY_OFF);
                if (pxStrip->m_uStripFlags&1) {
                    s_TevDesc_RenderDarkenedStrip.SetNumStages(Asura_GX::IsAlphaTextureLoaded()?2:1);
                    s_TevDesc_RenderDarkenedStrip.Dispatch();
                } else {
                    s_TevDesc_RenderFilteredStrip.SetNumStages(Asura_GX::IsAlphaTextureLoaded()?2:1);
                    s_TevDesc_RenderFilteredStrip.Dispatch();
                }
            } else {
                Asura_Render::CurrentStates.RequestAlphaTest(false,10);
                if (pxStrip->m_uStripFlags&1) {
                    s_TevDesc_RenderDarkenedStrip.SetNumStages(1);
                    s_TevDesc_RenderDarkenedStrip.Dispatch();
                } else {
                    s_TevDesc_RenderFilteredStrip.SetNumStages(1);
                    s_TevDesc_RenderFilteredStrip.Dispatch();
                }
            }
            pxStrip->Render(true);
        }
    }
}
#pragma dont_inline reset


void Simp_Wii_SpecialFX::SetupEntityTevStages()
{
    switch((s_bRenderWithGlow?1:0)+(Asura_GX::IsAlphaTextureLoaded()?2:0)) {
    case 0:
        s_TevDesc_RenderStrip.Konst(GX_KCOLOR1).b=(s_uCurrentDynamicID<<4)&0x70;
        s_TevDesc_RenderStrip.Dispatch(); break;
    case 1:
        s_TevDesc_RenderStrip_Glow.Konst(GX_KCOLOR1).b=(s_uCurrentDynamicID<<4)&0x70;
        s_TevDesc_RenderStrip_Glow.Dispatch(); break;
    case 2:
        s_TevDesc_RenderStrip_AlphaTex.Konst(GX_KCOLOR1).b=(s_uCurrentDynamicID<<4)&0x70;
        s_TevDesc_RenderStrip_AlphaTex.Dispatch(); break;
    case 3:
        s_TevDesc_RenderStrip_GlowAlphaTex.Konst(GX_KCOLOR1).b=(s_uCurrentDynamicID<<4)&0x70;
        s_TevDesc_RenderStrip_GlowAlphaTex.Dispatch(); break;
    }
    Asura_Render::CurrentStates.RequestTranslucencyMode(ASURA_TRANSLUCENCY_OFF);
}

// Sets the alpha test and the depth write of a skin pass.
static void SetSkinPassStates(bool bAlphaTest, bool bDepthWrite)
{
    Asura_Render::CurrentStates.RequestAlphaTest(bAlphaTest,10);
    Asura_Render::CurrentStates.RequestZBufferWriteEnabled(bDepthWrite);
}

#pragma dont_inline on
void Simp_Wii_SpecialFX::RenderTaggedSmoothSkin(unsigned int uCamVisFlags, int iTexIDOverride)
{
    const Asura_GX_SmoothSkin *pxSkin=Asura_GX_SmoothSkinRenderer::GetSkin(Asura_Hierarchy_System::s_pxSkin->m_uNameHashID);
    if (pxSkin && !(Asura_Material_System::GetMaterialFlags(pxSkin->GetMaterialID()) & 0x80000)) {
        pxSkin->BeginRender(iTexIDOverride);
        iTexIDOverride=iTexIDOverride!=-1 ? iTexIDOverride : Asura_Material_System::GetTextureID(pxSkin->GetMaterialID(),0);
        Asura_GX_Texture_Management::SetTextureIndexUnfiltered(0,iTexIDOverride);
        Asura_Render::CurrentStates.RequestAlphaTest(Asura_Material_System::IsMaterialTransparent(pxSkin->GetMaterialID()),10);
        SetupEntityTevStages();
        GXSetChanCtrl(GX_COLOR0,GX_FALSE,GX_SRC_REG,GX_SRC_VTX,0,GX_DF_NONE,GX_AF_NONE); GXSetChanCtrl(GX_ALPHA0,GX_FALSE,GX_SRC_REG,GX_SRC_REG,0,GX_DF_NONE,GX_AF_NONE);
        pxSkin->CalculateBoneOffsets();
        pxSkin->CalculateAndConvertVertexPositions(pxSkin->ShouldRenderSimple(uCamVisFlags));
        GXInvalidateVtxCache(); GXClearVtxDesc();
        GXSetVtxDesc(GX_VA_POS,GX_INDEX16);
        if (pxSkin->GetIncludeNormals()) GXSetVtxDesc(GX_VA_NRM,GX_INDEX16);
        else GXSetVtxDesc(GX_VA_NRM,GX_NONE);
        GXSetVtxDesc(GX_VA_TEX0,GX_INDEX16); GXSetVtxDesc(GX_VA_CLR0,GX_INDEX16);
        pxSkin->SetupArrays();
        int iCam=Asura_Camera::GetNumberOfCameras();
        while(iCam--) {
            if (Asura_Camera::IsCameraActive(iCam) && ((1<<iCam)&uCamVisFlags)) {
                Asura_Camera::SetCameraIndex(iCam);
                Asura_Render::ApplyCameraSettings();
                RenderTaggedSkinStrip(pxSkin);
            }
        }
        Asura_Render::CurrentStates.RequestZBufferCompareMode(ASURA_ZBUFFERCMP_LESSEQUAL);
        Asura_GX_SmoothSkin_RenderBuffer::PostRenderVerts();
    }
}
#pragma dont_inline reset

#pragma dont_inline on
void Simp_Wii_SpecialFX::RenderTranslucentSmoothSkin(unsigned int uCamVisFlags, int iTexIDOverride, unsigned int uPass, float fAlpha)
{
    const Asura_GX_SmoothSkin *pxSkin=Asura_GX_SmoothSkinRenderer::GetSkin(Asura_Hierarchy_System::s_pxSkin->m_uNameHashID);
    if (pxSkin && !(Asura_Material_System::GetMaterialFlags(pxSkin->GetMaterialID()) & 0x80000)) {
        pxSkin->BeginRender(iTexIDOverride);
        iTexIDOverride=iTexIDOverride!=-1 ? iTexIDOverride : Asura_Material_System::GetTextureID(pxSkin->GetMaterialID(),0);
        switch(uPass) {
        case 0: Asura_GX_Texture_Management::SetTextureIndexUnfiltered(0,iTexIDOverride); break;
        case 1: Asura_GX_Texture_Management::SetTextureIndexTLUT(0,iTexIDOverride,g_xSimpsonsPaletteTlutObj); break;
        }
        GXSetChanCtrl(GX_COLOR0,GX_FALSE,GX_SRC_REG,GX_SRC_VTX,0,GX_DF_NONE,GX_AF_NONE); GXSetChanCtrl(GX_ALPHA0,GX_FALSE,GX_SRC_REG,GX_SRC_REG,0,GX_DF_NONE,GX_AF_NONE);
        pxSkin->CalculateBoneOffsets();
        pxSkin->CalculateAndConvertVertexPositions(pxSkin->ShouldRenderSimple(uCamVisFlags));
        GXInvalidateVtxCache(); GXClearVtxDesc();
        GXSetVtxDesc(GX_VA_POS,GX_INDEX16);
        if (pxSkin->GetIncludeNormals()) GXSetVtxDesc(GX_VA_NRM,GX_INDEX16); else GXSetVtxDesc(GX_VA_NRM,GX_NONE);
        GXSetVtxDesc(GX_VA_TEX0,GX_INDEX16); GXSetVtxDesc(GX_VA_CLR0,GX_INDEX16); pxSkin->SetupArrays();
        int iCam=Asura_Camera::GetNumberOfCameras();
        while(iCam--) {
            if (Asura_Camera::IsCameraActive(iCam) && ((1<<iCam)&uCamVisFlags)) {
                Asura_Camera::SetCameraIndex(iCam); Asura_Render::ApplyCameraSettings();
                switch(uPass) {
                case 0:
                    if (fAlpha>0) Asura_Render::CurrentStates.RequestZBufferWriteEnabled(true);
                    else Asura_Render::CurrentStates.RequestZBufferWriteEnabled(false);
                    RenderTranslucentSkinStrip_FirstPass(pxSkin); break;
                case 1:
                    if (fAlpha>0) RenderTranslucentSkinStrip_SecondPass(pxSkin,fAlpha);
                    break;
                }
            }
        }
        Asura_GX_SmoothSkin_RenderBuffer::PostRenderVerts();
        Asura_Render::CurrentStates.RequestZBufferCompareMode(ASURA_ZBUFFERCMP_LESSEQUAL);
    }
}
#pragma dont_inline reset

unsigned int Simp_Wii_SpecialFX::GetEncodedTagColour(int id, bool glow)
{
    unsigned int red=((id >> 4) & 15) << 20;
    unsigned int green=(id & 15) << 16;
    unsigned int blue=glow ? 15 : 4;
    return red | (green | (blue << 8));
}

void Simp_Wii_SpecialFX::RenderTaggedSkinStrip(const Asura_GX_SmoothSkin *pxSkin)
{
    if (pxSkin->m_xDisplayListBlock.m_pucData) GXCallDisplayList(pxSkin->m_xDisplayListBlock.m_pucData,pxSkin->m_xDisplayListBlock.m_uSize);
    unsigned int triangles=pxSkin->m_uNumberOfIndices-2;
    Asura_Render::s_aiNumberOfTrianglesRendered[4]+=triangles;
    Asura_Render::s_iNumTriPassesRendered+=triangles;
}

// TEV set-ups for the translucent strip passes: first stage, second stage (with or without the alpha texture),
// and the second pass at the given opacity.
inline void WiiSetupTranslucentFirstStage()
{
    s_TevDesc_RenderStrip_Translucent1a.SetNumStages(Asura_GX::IsAlphaTextureLoaded()+1);
    s_TevDesc_RenderStrip_Translucent1a.Dispatch();
}
inline void WiiSetupTranslucentSecondPass(float fAlpha)
{
    s_TevDesc_RenderStrip_Translucent2.Konst(GX_KCOLOR3).a=(unsigned int)(255.0f*fAlpha);
    s_TevDesc_RenderStrip_Translucent2.SetNumStages(Asura_GX::IsAlphaTextureLoaded()+1);
    s_TevDesc_RenderStrip_Translucent2.Dispatch();
}
inline void WiiSetupTranslucentSecondStage()
{
    if(Asura_GX::IsAlphaTextureLoaded()) {
        s_TevDesc_RenderStrip_Translucent1b_AlphaTex.Konst(GX_KCOLOR1).b=(Simp_Wii_SpecialFX::s_uCurrentDynamicID<<4)&0x70;
        s_TevDesc_RenderStrip_Translucent1b_AlphaTex.Dispatch();
    } else {
        s_TevDesc_RenderStrip_Translucent1b.Konst(GX_KCOLOR1).b=(Simp_Wii_SpecialFX::s_uCurrentDynamicID<<4)&0x70;
        s_TevDesc_RenderStrip_Translucent1b.Dispatch();
    }
}

void Simp_Wii_SpecialFX::RenderTranslucentSkinStrip_FirstPass(const Asura_GX_SmoothSkin *pxSkin)
{
    WiiSetupTranslucentFirstStage();
    Asura_Render::CurrentStates.RequestAlphaTest(true,10);
    Asura_Render::CurrentStates.RequestTranslucencyMode(ASURA_TRANSLUCENCY_OFF);
    GXSetBlendMode(GX_BM_BLEND,GX_BL_ZERO,GX_BL_SRCCLR,GX_LO_SET);
    RenderTaggedSkinStrip(pxSkin);
    WiiSetupTranslucentSecondStage();
    Asura_Render::CurrentStates.RequestAlphaTest(true,10);
    Asura_Render::CurrentStates.RequestTranslucencyMode(ASURA_TRANSLUCENCY_OFF);
    GXSetBlendMode(GX_BM_BLEND,GX_BL_ONE,GX_BL_ONE,GX_LO_SET);
    RenderTaggedSkinStrip(pxSkin);
}

void Simp_Wii_SpecialFX::RenderTranslucentSkinStrip_SecondPass(const Asura_GX_SmoothSkin *skin,float opacity)
{
    WiiSetupTranslucentSecondPass(opacity);
    Asura_Render::CurrentStates.RequestAlphaTest(false,10);
    Asura_Render::CurrentStates.RequestTranslucencyMode(ASURA_TRANSLUCENCY_NORMAL);
    Asura_Render::CurrentStates.RequestZBufferWriteEnabled(false);
    GXSetBlendMode(GX_BM_BLEND,GX_BL_SRCALPHA,GX_BL_INVSRCALPHA,GX_LO_SET);
    RenderTaggedSkinStrip(skin);
}

#pragma auto_inline off
static void SetupHierarchyForRender(const Asura_GX_Hierarchy *hierarchy)
{
    hierarchy->BeginRender();
    GXSetChanCtrl(GX_COLOR0,GX_FALSE,GX_SRC_REG,GX_SRC_VTX,0,GX_DF_NONE,GX_AF_NONE);
    GXSetChanCtrl(GX_ALPHA0,GX_FALSE,GX_SRC_REG,GX_SRC_REG,0,GX_DF_NONE,GX_AF_NONE);
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS,GX_INDEX16); GXSetVtxDesc(GX_VA_CLR0,GX_DIRECT); GXSetVtxDesc(GX_VA_TEX0,GX_INDEX16);
    GXSetNumChans(1); GXSetNumTexGens(1);
    const char *vertices=(const char *)hierarchy->m_pxVertices;
    int stride=hierarchy->m_iVertexSize;
    GXSetArray(GX_VA_POS,vertices,stride);
    GXSetArray(GX_VA_TEX0,vertices+hierarchy->m_iUVOffset,stride);
    GXInvalidateVtxCache();
}
#pragma auto_inline reset

// Loads the GX matrices for a hierarchy's node.
static void SetupHierarchyMatrix(unsigned int u)
{
    float world[3][4], transformed[3][4], inverse[3][4];
    WiiMatrixFromParts(world,Asura_Hierarchy_System::GetWorldspaceBoneOri(u),Asura_Hierarchy_System::GetWorldspaceBonePos(u));
    PSMTXConcat(Asura_GX::s_xViewMatrix,world,transformed);
    GXLoadPosMtxImm(transformed,0);
    PSMTXInverse(transformed,inverse);
    PSMTXTranspose(inverse,transformed);
    GXLoadNrmMtxImm(transformed,0);
}

static void PushHierarchyDataToGPU(const Asura_GX_Hierarchy *hierarchy, unsigned int strip, unsigned int &index)
{
    if (hierarchy->m_pxStrips[strip].m_pDisplayList) {
        WiiCallDisplayList(hierarchy->m_pxStrips[strip].m_pDisplayList,hierarchy->m_pxStrips[strip].m_uDisplayListSize);
    } else {
        unsigned int end=WiiHighestStripIndex(hierarchy,strip);
        const unsigned short *indices=hierarchy->m_pusIndices;
        GXBegin(GX_TRIANGLESTRIP,GX_VTXFMT6,end-index);
        int stride=hierarchy->m_iVertexSize;
        while(index<end) {
            *(volatile unsigned short *)0xcc008000=indices[index];
            unsigned int colour=*(const unsigned int *)((const char *)hierarchy->m_pxVertices+hierarchy->m_iColourOffset+stride*indices[index]);
            *(volatile unsigned int *)0xcc008000=WiiEncodeVertexTag(colour,(colour&0xff00)==0xff00);
            *(volatile unsigned short *)0xcc008000=indices[index];
            ++index;
        }
    }
    unsigned int triangles=hierarchy->m_pxStrips[strip].m_uTriangleCount;
    Asura_Render::s_aiNumberOfTrianglesRendered[3]+=triangles;
    Asura_Render::s_iNumTriPassesRendered+=triangles;
}

#pragma dont_inline on
void Simp_Wii_SpecialFX::RenderTaggedHierarchy(unsigned int uCamVisFlags, int iTexIDOverride)
{
    const Asura_GX_Hierarchy *pxHier=Asura_GX_HierarchyRenderer::GetHierarchy(Asura_Hierarchy_System::s_pxSkin->m_uNameHashID);
    if (pxHier) {
        SetupHierarchyForRender(pxHier);
        int camera=Asura_Camera::GetNumberOfCameras();
        while(camera--) {
            if (Asura_Camera::IsCameraActive(camera) && ((1<<camera)&uCamVisFlags)) {
                Asura_Camera::SetCameraIndex(camera); Asura_Render::ApplyCameraSettings();
                unsigned int index=0;
                int lastMaterial=-1;
                unsigned int numStrips=pxHier->GetNumStrips();
                for(unsigned int strip=0;strip<numStrips;++strip) {
                    int material=pxHier->GetMaterialID(strip);
                    if (!(Asura_Material_System::GetMaterialFlags(material)&0x80000)) {
                        if (lastMaterial!=material) {
                            Asura_GX_Texture_Management::SetTextureIndexUnfiltered(0,iTexIDOverride!=-1?iTexIDOverride:Asura_Material_System::GetTextureID(material,0));
                            SetupEntityTevStages();
                            Asura_Render::CurrentStates.RequestAlphaTest(Asura_Material_System::IsMaterialTransparent(material),10);
                            lastMaterial=material;
                            Asura_TextureAnimationOutput anim;
                            float matrix[3][4];
                            if (Asura_Material_System::GetTextureAnimationState(material,0,&anim)) {
                                PSMTXTrans(matrix,anim.m_fUOffset,anim.m_fVOffset,0);
                                GXLoadTexMtxImm(matrix,30,GX_MTX2x4); GXSetTexCoordGen(GX_TEXCOORD0,GX_TG_MTX2x4,GX_TG_TEX0,30);
                            } else GXSetTexCoordGen(GX_TEXCOORD0,GX_TG_MTX2x4,GX_TG_TEX0,60);
                        }
                        SetupHierarchyMatrix(strip);
                        PushHierarchyDataToGPU(pxHier,strip,index);
                    }
                }
            }
        }
    }
}
#pragma dont_inline reset

void Simp_Wii_SpecialFX::RenderTranslucentHierarchyStrip_FirstPass(const Asura_GX_Hierarchy *pxHier, int iTexIDOverride)
{
    unsigned int count=pxHier->GetNumStrips();
    int lastMaterial=-1;
    {
        unsigned int strip=0;
        unsigned int index=0;
        for(;strip<count;++strip) {
            int material=pxHier->GetMaterialID(strip);
            if(!(Asura_Material_System::GetMaterialFlags(material)&0x80000) &&
               !(Asura_Material_System::GetProjectFlags(material)&0x800)) {
                if(lastMaterial!=material) {
                    Asura_GX_Texture_Management::SetTextureIndexUnfiltered(0,iTexIDOverride!=-1?iTexIDOverride:Asura_Material_System::GetTextureID(material,0));
                    lastMaterial=material;
                    WiiSetupTranslucentFirstStage();
                    Asura_Render::CurrentStates.RequestAlphaTest(true,10);
                    Asura_Render::CurrentStates.RequestTranslucencyMode(ASURA_TRANSLUCENCY_OFF);
                    GXSetBlendMode(GX_BM_BLEND,GX_BL_ZERO,GX_BL_SRCCLR,GX_LO_SET);
                    Asura_TextureAnimationOutput animation;
                    float matrix[3][4];
                    if(Asura_Material_System::GetTextureAnimationState(material,0,&animation)) {
                        PSMTXTrans(matrix,animation.m_fUOffset,animation.m_fVOffset,0);
                        GXLoadTexMtxImm(matrix,30,GX_MTX2x4);
                        GXSetTexCoordGen2(GX_TEXCOORD0,GX_TG_MTX2x4,GX_TG_TEX0,30,GX_FALSE,125);
                    } else GXSetTexCoordGen2(GX_TEXCOORD0,GX_TG_MTX2x4,GX_TG_TEX0,60,GX_FALSE,125);
                }
                SetupHierarchyMatrix(strip);
                PushHierarchyDataToGPU(pxHier,strip,index);
            }
        }
    }
    lastMaterial=-1;
    {
        unsigned int strip=0;
        unsigned int index=0;
        for(;strip<count;++strip) {
            int material=pxHier->GetMaterialID(strip);
            if(!(Asura_Material_System::GetMaterialFlags(material)&0x80000) &&
               !(Asura_Material_System::GetProjectFlags(material)&0x800)) {
                if(lastMaterial!=material) {
                    Asura_GX_Texture_Management::SetTextureIndexUnfiltered(0,iTexIDOverride!=-1?iTexIDOverride:Asura_Material_System::GetTextureID(material,0));
                    lastMaterial=material;
                    WiiSetupTranslucentSecondStage();
                    Asura_Render::CurrentStates.RequestAlphaTest(true,10);
                    Asura_Render::CurrentStates.RequestTranslucencyMode(ASURA_TRANSLUCENCY_OFF);
                    GXSetBlendMode(GX_BM_BLEND,GX_BL_ONE,GX_BL_ONE,GX_LO_SET);
                    Asura_TextureAnimationOutput animation;
                    float matrix[3][4];
                    if(Asura_Material_System::GetTextureAnimationState(material,0,&animation)) {
                        PSMTXTrans(matrix,animation.m_fUOffset,animation.m_fVOffset,0);
                        GXLoadTexMtxImm(matrix,30,GX_MTX2x4);
                        GXSetTexCoordGen2(GX_TEXCOORD0,GX_TG_MTX2x4,GX_TG_TEX0,30,GX_FALSE,125);
                    } else GXSetTexCoordGen2(GX_TEXCOORD0,GX_TG_MTX2x4,GX_TG_TEX0,60,GX_FALSE,125);
                }
                SetupHierarchyMatrix(strip);
                PushHierarchyDataToGPU(pxHier,strip,index);
            }
        }
    }
}

void Simp_Wii_SpecialFX::RenderTranslucentHierarchyStrip_SecondPass(const Asura_GX_Hierarchy *pxHier, float fAlpha, int iTexIDOverride)
{
    unsigned int count=pxHier->GetNumStrips();
    int lastMaterial=-1;
    unsigned int strip=0;
    unsigned int index=0;
    for(;strip<count;++strip) {
        int material=pxHier->GetMaterialID(strip);
        if(!(Asura_Material_System::GetMaterialFlags(material)&0x80000)) {
            if(lastMaterial!=material) {
                Asura_GX_Texture_Management::SetTextureIndexTLUT(0,iTexIDOverride!=-1?iTexIDOverride:Asura_Material_System::GetTextureID(material,0),g_xSimpsonsPaletteTlutObj);
                lastMaterial=material;
                WiiSetupTranslucentSecondPass(fAlpha);
                Asura_Render::CurrentStates.RequestAlphaTest(false,10);
                Asura_Render::CurrentStates.RequestTranslucencyMode(ASURA_TRANSLUCENCY_NORMAL);
                Asura_Render::CurrentStates.RequestZBufferWriteEnabled(false);
                GXSetBlendMode(GX_BM_BLEND,GX_BL_SRCALPHA,GX_BL_INVSRCALPHA,GX_LO_SET);
                Asura_TextureAnimationOutput animation;
                float matrix[3][4];
                if(Asura_Material_System::GetTextureAnimationState(material,0,&animation)) {
                    PSMTXTrans(matrix,animation.m_fUOffset,animation.m_fVOffset,0);
                    GXLoadTexMtxImm(matrix,30,GX_MTX2x4);
                    GXSetTexCoordGen2(GX_TEXCOORD0,GX_TG_MTX2x4,GX_TG_TEX0,30,GX_FALSE,125);
                } else GXSetTexCoordGen2(GX_TEXCOORD0,GX_TG_MTX2x4,GX_TG_TEX0,60,GX_FALSE,125);
            }
            SetupHierarchyMatrix(strip);
            PushHierarchyDataToGPU(pxHier,strip,index);
        }
    }
}

void Simp_Wii_SpecialFX::RenderTranslucentHierarchy(unsigned int cameras, unsigned int pass, unsigned int flags, float opacity, int texture)
{
    const Asura_GX_Hierarchy *hierarchy=Asura_GX_HierarchyRenderer::GetHierarchy(Asura_Hierarchy_System::s_pxSkin->m_uNameHashID);
    if (hierarchy) {
        SetupHierarchyForRender(hierarchy);
        int camera=Asura_Camera::s_iNumberOfCameras;
        while(camera--) {
            if (Asura_Camera::IsCameraActive(camera) && ((1<<camera)&cameras)) {
                Asura_Camera::SetCameraIndex(camera);
                Asura_Render::ApplyCameraSettings();
                switch(pass) {
                case 0:
                    if (opacity>0 && !(flags&0x10000)) Asura_Render::CurrentStates.RequestZBufferWriteEnabled(true);
                    else Asura_Render::CurrentStates.RequestZBufferWriteEnabled(false);
                    RenderTranslucentHierarchyStrip_FirstPass(hierarchy,texture); break;
                case 1:
                    if (opacity>0) RenderTranslucentHierarchyStrip_SecondPass(hierarchy,opacity,texture);
                    break;
                }
            }
        }
    }
}
