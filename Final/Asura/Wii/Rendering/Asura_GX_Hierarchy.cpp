// Wii hierarchy renderer. Hierarchy meshes live in a hash tree by name hash. Each strip is drawn with its own material,
// positioned by its bone, once per camera the hierarchy is visible from; from its display list or the mesh's indices.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_GX_HierarchyRenderer.h"
#include "Asura_GX_Hierarchy.h"
#include "Asura_FileAccess.h"
#include "Asura_Bounding_Box.h"
#include "Asura_Material.h"
#include "Asura_TextureAnimation.h"
#include "Asura_Hierarchy_System.h"
#include "Asura_GX.h"
#include "Asura_Render.h"
#include "Asura_Camera.h"
#include "RVL_GX.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_TemplateHashTree<Asura_GX_Hierarchy> Asura_GX_HierarchyRenderer::s_xHashTree;

void Asura_GX_HierarchyRenderer::Reset()
{
    s_xHashTree.Reset();
}

// Adds the hierarchy whose name hash leads its chunk and loads it.
bool Asura_GX_HierarchyRenderer::AddHierarchy(int fileHandle, int iChunkVersion)
{
    unsigned int uHashID;
    Asura_FileAccess::ReadData(fileHandle, &uHashID, 4, false);
    Asura_GX_Hierarchy *pxHier = s_xHashTree.AddNode(uHashID);
    pxHier->LoadFromChunk(fileHandle, iChunkVersion);
    return pxHier != 0;
}

// Material of the first strip that has one; -1 if none.
int Asura_GX_HierarchyRenderer::GetMaterialIndex(unsigned int uHash)
{
    Asura_GX_Hierarchy *pxHier = GetHierarchy(uHash);
    if (pxHier) {
        for (unsigned int uStrip = 0; uStrip < pxHier->m_uNumberOfStrips; uStrip++) {
            int iMaterialID = pxHier->m_pxStrips[uStrip].m_iMaterialID;
            if (iMaterialID != -1)
                return iMaterialID;
        }
    }
    return -1;
}

Asura_GX_Hierarchy *Asura_GX_HierarchyRenderer::GetHierarchy(unsigned int uHash)
{
    return s_xHashTree.GetDataByHash(uHash, true);
}

void Asura_GX_HierarchyRenderer::RenderHierarchy(unsigned int uHashID, unsigned int uCamVisFlags)
{
    Asura_GX_Hierarchy *pxHier = GetHierarchy(uHashID);
    if (pxHier) {
        pxHier->BeginRender();
        pxHier->Render(uCamVisFlags);
    }
}

// Export flags (older chunks: positions and normals) -> vertex format -> strips -> vertices -> display lists or
// indices.
void Asura_GX_Hierarchy::LoadFromChunk(int fileHandle, int iChunkVersion)
{
    if (iChunkVersion < 1) {
        int iMaterialID = 0;
        Asura_FileAccess::ReadData(fileHandle, &iMaterialID, 4, false);
    }
    if (iChunkVersion < 2)
        m_uHierarchyExportFlags = 5;
    else
        Asura_FileAccess::ReadData(fileHandle, &m_uHierarchyExportFlags, 4, false);

    m_iVertexSize = 6;
    m_iNormalOffset = -1;
    m_iColourOffset = -1;
    m_iUVOffset = -1;
    if (m_uHierarchyExportFlags & 1) {
        m_iNormalOffset = 6;
        m_iVertexSize = 12;
    }
    if (m_uHierarchyExportFlags & 2) {
        if (m_iVertexSize & 3)
            m_iVertexSize += 4 - (m_iVertexSize & 3);
        m_iColourOffset = m_iVertexSize;
        m_iVertexSize += 4;
    }
    if (m_uHierarchyExportFlags & 4) {
        m_iUVOffset = m_iVertexSize;
        m_iVertexSize += 4;
    }

    Asura_FileAccess::ReadData(fileHandle, &m_uNumberOfStrips, 4, false);
    if (m_uHierarchyExportFlags & 8) {
        unsigned int uDisplayListMem;
        Asura_FileAccess::ReadData(fileHandle, &uDisplayListMem, 4, false);
        m_xDisplayListBlock.Initialise(uDisplayListMem, false);
        m_uTotalIndices = 0;
    } else {
        Asura_FileAccess::ReadData(fileHandle, &m_uTotalIndices, 4, false);
    }
    Asura_FileAccess::ReadData(fileHandle, &m_uNumberOfVertices, 4, false);
    m_pxStrips = new Asura_GX_Hierarchy_Strip[m_uNumberOfStrips];

    if (iChunkVersion < 1) {
        int iMaterialID = Asura_Material_System::ConvertIndex(0);
        for (unsigned int uStrip = 0; uStrip < m_uNumberOfStrips; uStrip++) {
            m_pxStrips[uStrip].m_iMaterialID = iMaterialID;
            Asura_FileAccess::ReadData(fileHandle, &m_pxStrips[uStrip].m_uHighestStripIndex, 4, false);
        }
    } else {
        Asura_GX_DisplayListBlock::Iterator xIt(m_xDisplayListBlock);
        unsigned int uHighestIndex = 0;
        for (unsigned int uStrip = 0; uStrip < m_uNumberOfStrips; uStrip++) {
            Asura_FileAccess::ReadData(fileHandle, &m_pxStrips[uStrip].m_iMaterialID, 4, false);
            m_pxStrips[uStrip].m_iMaterialID = Asura_Material_System::ConvertIndex(m_pxStrips[uStrip].m_iMaterialID);
            if (m_uHierarchyExportFlags & 8) {
                unsigned int uSize;
                Asura_FileAccess::ReadData(fileHandle, &uSize, 4, false);
                m_pxStrips[uStrip].SetDisplayList(xIt.Allocate(uSize), uSize);
                if (iChunkVersion > 2)
                    Asura_FileAccess::ReadData(fileHandle, &m_pxStrips[uStrip].m_uTriangleCount, 4, false);
                else
                    m_pxStrips[uStrip].m_uTriangleCount = 0;
            } else {
                Asura_FileAccess::ReadData(fileHandle, &m_pxStrips[uStrip].m_uHighestStripIndex, 4, false);
                m_pxStrips[uStrip].m_uTriangleCount = m_pxStrips[uStrip].m_uHighestStripIndex - uHighestIndex - 2;
            }
            uHighestIndex = m_pxStrips[uStrip].m_uHighestStripIndex;
        }
        xIt.Finalize(m_xDisplayListBlock);
    }

    m_pxVertices = new char[m_uNumberOfVertices * m_iVertexSize];
    Asura_FileAccess::ReadData(fileHandle, m_pxVertices, m_uNumberOfVertices * m_iVertexSize, false);
    if (m_uHierarchyExportFlags & 8) {
        Asura_GX_DisplayList::Iterator xListIt(m_xDisplayListBlock);
        xListIt.ReadFromFile(fileHandle, m_xDisplayListBlock.m_uSize);
        xListIt.Finalize(m_xDisplayListBlock, false);
        m_pusIndices = 0;
        if (iChunkVersion < 3) {
            // Older chunks have no triangle counts; each strip's vertex count comes from its GXBegin command.
            for (unsigned int uStrip = 0; uStrip < m_uNumberOfStrips; uStrip++)
                m_pxStrips[uStrip].m_uTriangleCount =
                    *(unsigned short *)((unsigned char *)m_pxStrips[uStrip].m_pDisplayList + 1) - 2;
        }
    } else {
        m_pusIndices = new unsigned short[m_uTotalIndices];
        Asura_FileAccess::ReadData(fileHandle, m_pusIndices, m_uTotalIndices * 2, false);
    }
}

// Frees the strips, indices, vertices and display lists.
inline Asura_GX_Hierarchy::~Asura_GX_Hierarchy()
{
    delete[] m_pxStrips;
    m_pxStrips = 0;
    delete[] m_pusIndices;
    m_pusIndices = 0;
    delete[] (char *)m_pxVertices;
    m_xDisplayListBlock.Release();
}

// Lights the hierarchy from the bounding box of its bones and sets the opaque render states.
#pragma auto_inline off
void Asura_GX_Hierarchy::BeginRender() const
{
    Asura_GX::Set3DProjection(true, false);
    Asura_Bounding_Box xBB;
    xBB.Reset();
    for (unsigned int u = 0; u < m_uNumberOfStrips; u++)
        xBB.Set(Asura_Hierarchy_System::GetWorldspaceBonePos(u));
    Asura_GX::SetUpEntityLights(xBB, 0, 0);
    Asura_Render::CurrentStates.RequestCullMode(ASURA_CULLMODE_CCW);
    Asura_Render::CurrentStates.RequestZBufferEnabled(true);
    Asura_Render::CurrentStates.RequestZBufferWriteEnabled(true);
    Asura_Render::CurrentStates.RequestZBufferCompareMode(ASURA_ZBUFFERCMP_LESSEQUAL);
    Asura_Render::CurrentStates.RequestAlphaTest(true, 10);
}
#pragma auto_inline reset

// Builds the GX position matrix from a bone's orientation and position.
static inline void MakePosTransform(Mtx afTransform, Asura_Matrix_3x3 xOri, Asura_Vector_3 xPos)
{
    afTransform[0][0] = xOri.Element[0][0];
    afTransform[0][1] = xOri.Element[0][1];
    afTransform[0][2] = xOri.Element[0][2];
    afTransform[0][3] = xPos.x;
    afTransform[1][0] = xOri.Element[1][0];
    afTransform[1][1] = xOri.Element[1][1];
    afTransform[1][2] = xOri.Element[1][2];
    afTransform[1][3] = xPos.y;
    afTransform[2][0] = xOri.Element[2][0];
    afTransform[2][1] = xOri.Element[2][1];
    afTransform[2][2] = xOri.Element[2][2];
    afTransform[2][3] = xPos.z;
}

// Draws a strip from its display list, when it has one.
static inline void CallDisplayList(const Asura_GX_Hierarchy_Strip *pxStrip)
{
    if (pxStrip->m_pDisplayList)
        GXCallDisplayList(pxStrip->m_pDisplayList, pxStrip->m_uDisplayListSize);
}

// Adds the triangles to one render system's tally and to the frame's total.
static inline void AddTriangles(int iSystem, int iTriangles)
{
    Asura_Render::s_aiNumberOfTrianglesRendered[iSystem] += iTriangles;
    Asura_Render::s_iNumTriPassesRendered += iTriangles;
}

void Asura_GX_Hierarchy::Render(unsigned int uCamVisFlags) const
{
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_INDEX16);
    if (m_uHierarchyExportFlags & 1)
        GXSetVtxDesc(GX_VA_NRM, GX_INDEX16);
    if (m_uHierarchyExportFlags & 2)
        GXSetVtxDesc(GX_VA_CLR0, GX_INDEX16);
    if (m_uHierarchyExportFlags & 4)
        GXSetVtxDesc(GX_VA_TEX0, GX_INDEX16);
    GXSetNumChans(1);
    GXSetNumTexGens(1);
    GXSetArray(GX_VA_POS, m_pxVertices, m_iVertexSize);
    if (m_uHierarchyExportFlags & 1)
        GXSetArray(GX_VA_NRM, (char *)m_pxVertices + m_iNormalOffset, m_iVertexSize);
    if (m_uHierarchyExportFlags & 2)
        GXSetArray(GX_VA_CLR0, (char *)m_pxVertices + m_iColourOffset, m_iVertexSize);
    if (m_uHierarchyExportFlags & 4)
        GXSetArray(GX_VA_TEX0, (char *)m_pxVertices + m_iColourOffset, m_iVertexSize);
    GXInvalidateVtxCache();

    for (int iCam = Asura_Camera::GetNumberOfCameras(); iCam--;) {
        if (!((1 << iCam) & uCamVisFlags))
            continue;
        Asura_Camera::SetCameraIndex(iCam);
        if (!Asura_Camera::IsCameraActive())
            continue;
        Asura_Render::Platform_ApplyCameraSettings();
        unsigned int uIndex = 0;
        const Asura_GX_Hierarchy_Strip *pxStrip = m_pxStrips;
        for (unsigned int u = 0; u < m_uNumberOfStrips; u++, pxStrip++) {
            unsigned int uHighestIndex = pxStrip->m_uHighestStripIndex;
            unsigned int uNumIndices = uHighestIndex - (u ? pxStrip[-1].m_uHighestStripIndex : 0);
            if (!uNumIndices)
                continue;
            int iMaterialID = pxStrip->m_iMaterialID;
            Asura_Render::CurrentStates.RequestTextureIndex(0, Asura_Material_System::GetTextureID(iMaterialID, 0));
            unsigned int uMaterialFlags = Asura_Material_System::GetMaterialFlags(iMaterialID);
            Asura_TextureAnimationOutput xOutput;
            if (Asura_Material_System::GetTextureAnimationState(iMaterialID, 0, &xOutput))
                Asura_GX::InitialiseTevStages(uMaterialFlags, 0, 0, &xOutput);
            else
                Asura_GX::InitialiseTevStages(uMaterialFlags, 0, 0, 0);
            if (uMaterialFlags & 2)
                Asura_Render::CurrentStates.RequestTranslucencyMode(ASURA_TRANSLUCENCY_NORMAL);
            else
                Asura_Render::CurrentStates.RequestTranslucencyMode(ASURA_TRANSLUCENCY_OFF);

            Mtx xPosTransform;
            MakePosTransform(xPosTransform, Asura_Hierarchy_System::GetWorldspaceBoneOri(u),
                             Asura_Hierarchy_System::GetWorldspaceBonePos(u));
            Mtx mv;
            Mtx mvi;
            PSMTXConcat(Asura_GX::s_xViewMatrix, xPosTransform, mv);
            GXLoadPosMtxImm(mv, 0);
            PSMTXInverse(mv, mvi);
            PSMTXTranspose(mvi, mv);
            GXLoadNrmMtxImm(mv, 0);

            if (pxStrip->m_pDisplayList) {
                CallDisplayList(pxStrip);
            } else {
                switch (m_uHierarchyExportFlags) {
                case 5:
                    GXBegin(GX_TRIANGLESTRIP, GX_VTXFMT1, (unsigned short)uNumIndices);
                    break;
                case 6:
                    GXBegin(GX_TRIANGLESTRIP, GX_VTXFMT6, (unsigned short)uNumIndices);
                    break;
                }
                for (; uIndex < uHighestIndex; uIndex++) {
                    GXPosition1x16(m_pusIndices[uIndex]);
                    if (m_uHierarchyExportFlags & 1)
                        GXNormal1x16(m_pusIndices[uIndex]);
                    if (m_uHierarchyExportFlags & 2)
                        GXColor1x16(m_pusIndices[uIndex]);
                    if (m_uHierarchyExportFlags & 4)
                        GXTexCoord1x16(m_pusIndices[uIndex]);
                }
                GXEnd();
            }
        }
        AddTriangles(3, pxStrip->m_uTriangleCount);
    }
    GXSetTevSwapMode(GX_TEVSTAGE1, GX_TEV_SWAP0, GX_TEV_SWAP0);
}
