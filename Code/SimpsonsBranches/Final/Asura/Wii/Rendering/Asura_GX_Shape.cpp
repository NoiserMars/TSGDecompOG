// Wii shape renderer. Shapes live in a hash tree by hash ID; each is an indexed triangle strip drawn with one
// material at a given alpha.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_GX_ShapeRenderer.h"
#include "Asura_HashTree.h"
#include "Asura_Render.h"
#include "Asura_Material.h"
#include "Asura_GX.h"
#include "RVL_GX.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_HashTree *Asura_GX_ShapeRenderer::s_pxHashTree;
bool Asura_GX_ShapeRenderer::s_bInitialised;
Asura_GX_Shape **Asura_GX_ShapeRenderer::s_ppxShapeStorage;
unsigned int Asura_GX_ShapeRenderer::s_uNumberOfShapes;

// Frees every stored shape and empties the hash tree.
void Asura_GX_ShapeRenderer::Reset()
{
    if (!s_pxHashTree || !s_ppxShapeStorage) return;
    s_pxHashTree->Reset();
    for (int i = 0; i < 128; i++) {
        if (s_ppxShapeStorage[i]) {
            delete s_ppxShapeStorage[i];
            s_ppxShapeStorage[i] = 0;
        }
    }
    s_uNumberOfShapes = 0;
}

void Asura_GX_ShapeRenderer::RenderShape(unsigned int uHashID, unsigned int uCamVisFlags, float fAlpha)
{
    if (!s_bInitialised) return;
    int iIndex;
    if (s_pxHashTree->FindNodeIndexByHash(uHashID, false, iIndex)) {
        if (s_ppxShapeStorage[iIndex]) {
            s_ppxShapeStorage[iIndex]->Render(uCamVisFlags, fAlpha);
        }
    }
}

// Returns the shape's material, 0 for an unknown shape and -1 before the renderer is set up.
int Asura_GX_ShapeRenderer::GetShapeMaterial(unsigned int uHashID)
{
    if (!s_bInitialised) return -1;
    int iIndex;
    if (s_pxHashTree->FindNodeIndexByHash(uHashID, false, iIndex)) {
        if (s_ppxShapeStorage[iIndex]) {
            return s_ppxShapeStorage[iIndex]->m_iMaterialID;
        }
    }
    return 0;
}

// Adds the triangles to one render system's tally and to the frame's total.
static inline void AddTriangles(int iSystem, int iTriangles)
{
    Asura_Render::s_aiNumberOfTrianglesRendered[iSystem] += iTriangles;
    Asura_Render::s_iNumTriPassesRendered += iTriangles;
}

// Draws the strip with the material's texture and TEV stages; white vertex colour carries the alpha; alpha test if
// the material asks for it.
void Asura_GX_Shape::Render(unsigned int uCamVisFlags, float fAlpha)
{
    GXSetTevSwapMode(GX_TEVSTAGE0, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevSwapMode(GX_TEVSTAGE1, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevSwapMode(GX_TEVSTAGE2, GX_TEV_SWAP0, GX_TEV_SWAP0);
    unsigned int uAlpha = (unsigned int)(fAlpha * 255.0f);
    if (uAlpha > 255) uAlpha = 255;
    unsigned int diffuse = 0xffffff00 | uAlpha;

    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_INDEX16);
    GXSetVtxDesc(GX_VA_NRM, GX_INDEX16);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX0, GX_INDEX16);
    GXSetNumChans(1);
    GXSetNumTexGens(1);

    GXSetNumTevStages(1);

    GXSetArray(GX_VA_POS, &m_pxVertices->m_xPosition, sizeof(Asura_GX_Shape_Vertex));
    GXSetArray(GX_VA_NRM, &m_pxVertices->m_xNormal, sizeof(Asura_GX_Shape_Vertex));

    GXSetArray(GX_VA_TEX0, &m_pxVertices->m_fU, sizeof(Asura_GX_Shape_Vertex));

    GXInvalidateVtxCache();

    Asura_Render::CurrentStates.RequestTranslucencyMode(ASURA_TRANSLUCENCY_NORMAL);
    if (Asura_Render::CurrentStates.m_eCullMode != ASURA_CULLMODE_CCW) Asura_Render::CurrentStates.SetCullMode(ASURA_CULLMODE_CCW);
    Asura_Render::CurrentStates.RequestTextureIndex(0, Asura_Material_System::GetTextureID(m_iMaterialID, 0));
    unsigned int uMaterialFlags = Asura_Material_System::GetMaterialFlags(m_iMaterialID);
    Asura_GX::InitialiseTevStages(uMaterialFlags, 0, 0, 0);
    if (uMaterialFlags & 2) {
        Asura_Render::CurrentStates.RequestAlphaTest(true, 10);
    } else {
        Asura_Render::CurrentStates.RequestAlphaTest(false, 10);
    }

    GXBegin(GX_TRIANGLESTRIP, GX_VTXFMT3, (unsigned short)m_uNumberOfIndices);
    for (unsigned int uIndex = 0; uIndex < m_uNumberOfIndices; uIndex++) {
        GXPosition1x16(m_pusIndices[uIndex]);
        GXNormal1x16(m_pusIndices[uIndex]);
        GXColor1u32(diffuse);
        GXTexCoord1x16(m_pusIndices[uIndex]);
    }
    GXEnd();
    AddTriangles(8, m_uNumberOfIndices - 2);
}
