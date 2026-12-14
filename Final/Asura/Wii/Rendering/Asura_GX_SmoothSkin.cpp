// Wii smooth-skin renderer. Skins live in a hash tree by name hash. Per frame, a skin's packed vertices are moved by
// their bones (up to several weighted bones per vertex) into the shared render buffer; the skin's display list then
// draws them once per camera it is visible from.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_GX_SmoothSkinRenderer.h"
#include "Asura_GX_SmoothSkin.h"
#include "Asura_FileAccess.h"
#include "Asura_Bounding_Box.h"
#include "Asura_Material.h"
#include "Asura_Hierarchy.h"
#include "Asura_Hierarchy_System.h"
#include "Asura_GX.h"
#include "Asura_Render.h"
#include "Asura_Camera.h"
#include "RVL_GX.h"
#include "RVL_Mtx.h"
#include "RVL_OS.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_TemplateHashTree<Asura_GX_SmoothSkin> Asura_GX_SmoothSkinRenderer::s_xHashTree;

Asura_GX_SmoothSkin_Output_Vertex Asura_GX_SmoothSkin_RenderBuffer::s_axRenderVertices[40000];
unsigned int Asura_GX_SmoothSkin_RenderBuffer::s_auRenderVertexPtr[128];
volatile unsigned int Asura_GX_SmoothSkin_RenderBuffer::s_pxRenderVertexGPUIndex;
unsigned int Asura_GX_SmoothSkin_RenderBuffer::s_pxRenderVertexCPUIndex;

// The bones' current transforms, from each bone's rest pose to its place in the world.
static Mtx g_xBones[45];

// The GPU has finished with the oldest frame's vertices.
void Asura_GX_SmoothSkin_RenderBuffer::IncrementGPUPtr()
{
    s_pxRenderVertexGPUIndex = (s_pxRenderVertexGPUIndex + 1) & 127;
}

// CPU moves on to the next frame's vertices; the GPU moves its index on once it has drawn these.
void Asura_GX_SmoothSkin_RenderBuffer::PostRenderVerts()
{
    s_pxRenderVertexCPUIndex = (s_pxRenderVertexCPUIndex + 1) & 127;
    GXPixModeSync();
    Asura_GX::AddDrawSyncCallback(Asura_GX::GPU_CALLBACK_SMOOTHSKIN_RENDERBUFFER);
    GXPixModeSync();
}

// Takes the next uNumberOfVertices vertices of the buffer for the CPU's frame, wrapping to the start if they'd run
// off the end. Waits while the GPU is still reading any of them.
void Asura_GX_SmoothSkin_RenderBuffer::AllocateRenderVertices(unsigned int uNumberOfVertices)
{
    unsigned int uStart = s_auRenderVertexPtr[s_pxRenderVertexCPUIndex];
    unsigned int uGPUPtr = s_auRenderVertexPtr[s_pxRenderVertexGPUIndex];
    unsigned int uOldStart = uStart;
    if (uStart + uNumberOfVertices > 40000) {
        s_auRenderVertexPtr[s_pxRenderVertexCPUIndex] = 0;
        uStart = 0;
    }

    if (s_pxRenderVertexCPUIndex != s_pxRenderVertexGPUIndex &&
        ((uGPUPtr >= uStart && uGPUPtr < uStart + uNumberOfVertices) || (uOldStart != uStart && uGPUPtr >= uOldStart))) {
        unsigned int uEnd = uStart + uNumberOfVertices;
        while (s_pxRenderVertexCPUIndex != s_pxRenderVertexGPUIndex &&
               ((s_auRenderVertexPtr[s_pxRenderVertexGPUIndex] >= uStart &&
                 s_auRenderVertexPtr[s_pxRenderVertexGPUIndex] <= uEnd) ||
                (uOldStart != uStart && s_auRenderVertexPtr[s_pxRenderVertexGPUIndex] >= uOldStart)))
            OSYieldThread();
    }

    s_auRenderVertexPtr[(s_pxRenderVertexCPUIndex + 1) & 127] = uStart + uNumberOfVertices;
}

void Asura_GX_SmoothSkinRenderer::Reset()
{
    s_xHashTree.Reset();
}

// Adds the skin whose name hash leads its chunk and loads it.
bool Asura_GX_SmoothSkinRenderer::AddSmoothSkin(int fileHandle, unsigned int uChunkVersion, unsigned int uChunkFlags)
{
    unsigned int uHashID;
    Asura_FileAccess::ReadData(fileHandle, &uHashID, 4, false);
    Asura_GX_SmoothSkin *pxSkin = s_xHashTree.AddNode(uHashID);
    pxSkin->LoadFromChunk(fileHandle, uChunkVersion, uChunkFlags);
    return pxSkin != 0;
}

// The skin's material; -1 when there is no such skin.
int Asura_GX_SmoothSkinRenderer::GetMaterialIndex(unsigned int uHash)
{
    const Asura_GX_SmoothSkin *pxSkin = GetSkin(uHash);
    if (pxSkin)
        return pxSkin->m_iMaterialID;
    return -1;
}

const Asura_GX_SmoothSkin *Asura_GX_SmoothSkinRenderer::GetSkin(unsigned int uHash)
{
    return s_xHashTree.GetDataByHash(uHash, true);
}

void Asura_GX_SmoothSkinRenderer::RenderSmoothSkin(unsigned int uHashID, unsigned int uCamVisFlags, int iTexIDOverride)
{
    const Asura_GX_SmoothSkin *pxSkin = GetSkin(uHashID);
    if (pxSkin) {
        pxSkin->BeginRender(iTexIDOverride);
        pxSkin->Render(uCamVisFlags);
    }
}

// Reads the skin. After version 2, chunks say whether the vertices carry normals and bring the display list. Older
// ones always carry normals and get a display list built from their indices.
void Asura_GX_SmoothSkin::LoadFromChunk(int fileHandle, unsigned int uChunkVersion, unsigned int uChunkFlags)
{
    Asura_FileAccess::ReadData(fileHandle, &m_iMaterialID, 4, false);
    m_iMaterialID = Asura_Material_System::ConvertIndex(m_iMaterialID);

    if (uChunkVersion > 2) {
        unsigned int uIncludeNormals = 1;
        Asura_FileAccess::ReadData(fileHandle, &uIncludeNormals, 4, false);
        m_bIncludeNormals = uIncludeNormals == 1;
        unsigned int uDisplayListSize;
        Asura_FileAccess::ReadData(fileHandle, &uDisplayListSize, 4, false);
        m_xDisplayListBlock.Initialise(uDisplayListSize, false);
        Asura_FileAccess::ReadData(fileHandle, &m_uNumberOfIndices, 4, false);
        m_uNumberOfIndices += 2;
    } else {
        m_bIncludeNormals = true;
        Asura_FileAccess::ReadData(fileHandle, &m_uNumberOfIndices, 4, false);
    }
    Asura_FileAccess::ReadData(fileHandle, &m_uNumberOfVertices, 4, false);
    Asura_FileAccess::ReadData(fileHandle, &m_uNumberOfBoneInfos, 4, false);

    if (uChunkVersion < 1) {
        m_uNumberOfElements = 1;
    } else {
        Asura_FileAccess::ReadData(fileHandle, &m_uNumberOfElements, 4, false);
    }

    if (uChunkVersion < 2) {
        m_uColourDepth = 0;
    } else {
        Asura_FileAccess::ReadData(fileHandle, &m_uColourDepth, 4, false);
    }

    if (m_uColourDepth) {
        m_pucColours = new unsigned char[m_uColourDepth * m_uNumberOfVertices];
        Asura_FileAccess::ReadData(fileHandle, m_pucColours, m_uColourDepth * m_uNumberOfVertices, false);
    } else {
        m_pucColours = 0;
    }

    if (uChunkVersion > 2 && m_xDisplayListBlock.m_uSize)
        m_pusIndices = 0;
    else
        m_pusIndices = new unsigned short[m_uNumberOfIndices];
    m_pxVertices = new Asura_GX_SmoothSkin_Vertex[m_uNumberOfVertices];
    m_pxTexInfo = new Asura_GX_SmoothSkin_TexInfo[m_uNumberOfVertices];
    m_pxBoneInfo = new Asura_GX_SmoothSkin_BoneInfo[m_uNumberOfBoneInfos];
    m_pxElements = new Asura_GX_SmoothSkin_Element[m_uNumberOfElements];

    if (uChunkVersion < 1) {
        m_pxElements[0].m_iElementID = 0;
        m_pxElements[0].m_uMaxIndex = m_uNumberOfIndices;
    } else {
        Asura_FileAccess::ReadData(fileHandle, m_pxElements, m_uNumberOfElements * sizeof(Asura_GX_SmoothSkin_Element),
                                   false);
    }

    for (unsigned int u = 0; u < m_uNumberOfVertices; u++) {
        Asura_FileAccess::ReadData(fileHandle, &m_pxVertices[u], 6, false);
        if (m_bIncludeNormals)
            Asura_FileAccess::ReadData(fileHandle, &m_pxVertices[u].m_cNX, 4, false);
    }
    Asura_FileAccess::ReadData(fileHandle, m_pxTexInfo, m_uNumberOfVertices * sizeof(Asura_GX_SmoothSkin_TexInfo), false);
    Asura_FileAccess::ReadData(fileHandle, m_pxBoneInfo, m_uNumberOfBoneInfos * sizeof(Asura_GX_SmoothSkin_BoneInfo),
                               false);

    if (uChunkVersion > 2 && m_xDisplayListBlock.m_uSize) {
        Asura_GX_DisplayList::Iterator xIt(m_xDisplayListBlock);
        xIt.ReadFromFile(fileHandle, m_xDisplayListBlock.m_uSize);
        xIt.Finalize(m_xDisplayListBlock, false);
    } else {
        Asura_FileAccess::ReadData(fileHandle, m_pusIndices, m_uNumberOfIndices * sizeof(unsigned short), false);
    }

    // The first version stores each bone index multiplied by three.
    if (uChunkVersion == 0) {
        for (unsigned int u = 0; u < m_uNumberOfBoneInfos; u++)
            m_pxBoneInfo[u].m_ucBoneIndex /= 3;
    }

    // A strip of every index: position, normal, colour (if there are colours), texture coordinate.
    if (uChunkVersion <= 2) {
        m_xDisplayListBlock.Initialise(m_uNumberOfIndices * ((m_uColourDepth ? 2 : 0) + 6) + 3, true);
        Asura_GX_DisplayList::Iterator xIt(m_xDisplayListBlock);
        xIt.WriteU8(0x9c);
        xIt.WriteU16(m_uNumberOfIndices);
        const unsigned short *pusIndex = m_pusIndices;
        for (unsigned int u = 0; u < m_uNumberOfIndices; u++) {
            xIt.WriteU16(*pusIndex);
            if (m_bIncludeNormals)
                xIt.WriteU16(*pusIndex);
            if (m_uColourDepth)
                xIt.WriteU16(*pusIndex);
            xIt.WriteU16(*pusIndex);
            pusIndex++;
        }
        xIt.Finalize(m_xDisplayListBlock, true);
    }
}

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

// Per-bone transform from the rest pose: world orientation * inverse rest orientation, plus the position that moves
// its rest position to its world position.
void Asura_GX_SmoothSkin::CalculateBoneOffsets() const
{
    for (int b = 0; b < Asura_Hierarchy_System::s_pxSkin->NumberOfBones; b++) {
        Asura_Hierarchy_System::s_axBoneOri[b] =
            Asura_Hierarchy_System::GetWorldspaceBoneOri(b) * Asura_Hierarchy_System::s_pxSkin->BoneRestOrientation[b];
        Asura_Hierarchy_System::s_axBonePos[b] =
            Asura_Hierarchy_System::GetWorldspaceBonePos(b) -
            Asura_Hierarchy_System::s_pxSkin->BoneRestPosition[b] * Asura_Hierarchy_System::s_axBoneOri[b];

        MakePosTransform(g_xBones[b], Asura_Hierarchy_System::s_axBoneOri[b], Asura_Hierarchy_System::s_axBonePos[b]);
    }
}

// Moves every vertex by its bones into this frame's run of the render buffer. Several bones -> blended by weight;
// a simply-rendered skin uses only each vertex's first bone.
void Asura_GX_SmoothSkin::CalculateAndConvertVertexPositions(const bool bRenderSimple) const
{
    float fWeight;
    Asura_Vector_3 xTempVector;
    unsigned char ucTotalWeight;
    Asura_Vector_3 xSkinPosition;
    Asura_Vector_3 xSkinNormal;
    float (*pxBoneMatrix)[4];
    unsigned char ucBoneInfoWeight;
    volatile float fTempReg;    // the x / y pair as it passes through a paired-single register

    // Positions are signed 16-bit with 10 fraction bits, normals signed bytes with 6.
    asm volatile ("mtspr 918, %0" : : "r"(0x0a070a07));
    asm volatile ("mtspr 919, %0" : : "r"(0x06060606));

    unsigned int uNumberOfVertices = m_uNumberOfVertices;
    Asura_GX_SmoothSkin_RenderBuffer::AllocateRenderVertices(uNumberOfVertices);
    const Asura_GX_SmoothSkin_BoneInfo *pxBoneInfo = m_pxBoneInfo;
    const Asura_GX_SmoothSkin_Vertex *pxSkinVertex = m_pxVertices;
    Asura_GX_SmoothSkin_Output_Vertex *pxRenderVertex =
        &Asura_GX_SmoothSkin_RenderBuffer::s_axRenderVertices
             [Asura_GX_SmoothSkin_RenderBuffer::s_auRenderVertexPtr
                  [Asura_GX_SmoothSkin_RenderBuffer::s_pxRenderVertexCPUIndex]];

    unsigned int uVertex = 0;
    if (uNumberOfVertices != 0) {
        for (; uVertex < uNumberOfVertices; uVertex++) {
            asm volatile ("psq_l %0, 0(%1), 0, 6\n\tpsq_st %0, 0(%2), 0, 0"
                          : "=f"(fTempReg)
                          : "b"(pxSkinVertex), "b"(&xSkinPosition), "0"(fTempReg));
            asm volatile ("psq_l %0, 4(%1), 1, 6" : "=f"(xSkinPosition.z) : "b"(pxSkinVertex));
            if (m_bIncludeNormals) {
                asm volatile ("psq_l %0, 6(%1), 0, 7\n\tpsq_st %0, 0(%2), 0, 0"
                              : "=f"(fTempReg)
                              : "b"(pxSkinVertex), "b"(&xSkinNormal), "0"(fTempReg));
                asm volatile ("psq_l %0, 8(%1), 1, 7" : "=f"(xSkinNormal.z) : "b"(pxSkinVertex));
            }

            pxBoneMatrix = g_xBones[pxBoneInfo->m_ucBoneIndex];
            ucBoneInfoWeight = pxBoneInfo->m_ucBoneWeight;
            ucTotalWeight = ucBoneInfoWeight;
            if (m_bIncludeNormals)
                PSMTXMultVecSR(pxBoneMatrix, (const Vec *)&xSkinNormal, (Vec *)&pxRenderVertex->m_xNormal);
            PSMTXMultVec(pxBoneMatrix, (const Vec *)&xSkinPosition, (Vec *)&pxRenderVertex->m_xPosition);

            if (ucTotalWeight < 255) {
                if (!bRenderSimple) {
                    asm volatile ("psq_l %0, 0(%1), 1, 2" : "=f"(fWeight) : "b"(&ucBoneInfoWeight));
                    PSVECScale((const Vec *)&pxRenderVertex->m_xPosition, (Vec *)&pxRenderVertex->m_xPosition,
                               0.00392157f * fWeight);
                    do {
                        pxBoneInfo++;
                        ucTotalWeight += pxBoneInfo->m_ucBoneWeight;
                        PSMTXMultVec(g_xBones[pxBoneInfo->m_ucBoneIndex], (const Vec *)&xSkinPosition,
                                     (Vec *)&xTempVector);
                        asm volatile ("psq_l %0, 1(%1), 1, 2" : "=f"(fWeight) : "b"(pxBoneInfo));
                        PSVECScale((const Vec *)&xTempVector, (Vec *)&xTempVector, 0.00392157f * fWeight);
                        PSVECAdd((const Vec *)&pxRenderVertex->m_xPosition, (const Vec *)&xTempVector,
                                 (Vec *)&pxRenderVertex->m_xPosition);
                    } while (ucTotalWeight < 255);
                } else {
                    do {
                        pxBoneInfo++;
                        ucTotalWeight += pxBoneInfo->m_ucBoneWeight;
                    } while (ucTotalWeight < 255);
                }
            }

            pxBoneInfo++;
            pxSkinVertex++;
            pxRenderVertex++;
        }
    }

    unsigned int uCPUIndex = Asura_GX_SmoothSkin_RenderBuffer::s_pxRenderVertexCPUIndex;
    unsigned int uFirst = Asura_GX_SmoothSkin_RenderBuffer::s_auRenderVertexPtr[uCPUIndex];
    DCStoreRangeNoSync(&Asura_GX_SmoothSkin_RenderBuffer::s_axRenderVertices[uFirst],
                       (Asura_GX_SmoothSkin_RenderBuffer::s_auRenderVertexPtr[(uCPUIndex + 1) & 127] - uFirst) *
                           sizeof(Asura_GX_SmoothSkin_Output_Vertex));
}

// Lights the skin from its bounding box at the hierarchy's position; sets render states and texture stage.
void Asura_GX_SmoothSkin::BeginRender(int iTexIDOverride) const
{
    Asura_GX::Set3DProjection(true, false);

    Asura_Bounding_Box xBB;
    xBB.Reset();
    xBB.Set(Asura_Hierarchy_System::s_pxSkin->m_xBB.CalculateCentre() + *Asura_Hierarchy_System::s_pxPos);
    Asura_GX::SetUpEntityLights(xBB, 0, 0);

    Asura_Render::CurrentStates.RequestZBufferEnabled(true);
    Asura_Render::CurrentStates.RequestZBufferWriteEnabled(true);
    Asura_Render::CurrentStates.RequestZBufferCompareMode(ASURA_ZBUFFERCMP_LESSEQUAL);
    Asura_Render::CurrentStates.RequestTranslucencyMode(ASURA_TRANSLUCENCY_OFF);
    Asura_Render::CurrentStates.RequestCullMode(ASURA_CULLMODE_CCW);
    Asura_Render::CurrentStates.RequestAlphaTest(false, 10);
    Asura_Render::CurrentStates.RequestTextureIndex(
        0, iTexIDOverride != -1 ? iTexIDOverride : Asura_Material_System::GetTextureID(m_iMaterialID, 0));

    GXSetNumChans(1);
    GXSetNumTexGens(1);
    GXSetNumTevStages(1);
    GXSetTevSwapMode(GX_TEVSTAGE0, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);

    GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, 60, GX_FALSE, 125);

    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_TEXC, GX_CC_RASC, GX_CC_ZERO);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_2, GX_TRUE, GX_TEVPREV);

    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
}

// Simple rendering (first bones only) unless a camera that can see the skin is close to it.
bool Asura_GX_SmoothSkin::ShouldRenderSimple(unsigned int uCamVisFlags) const
{
    bool bRenderSimple = true;
    for (int iCam = Asura_Camera::GetNumberOfCameras(); iCam--;) {
        if (Asura_Camera::IsCameraActive(iCam) && ((1 << iCam) & uCamVisFlags)) {
            Asura_Camera::SetCameraIndex(iCam);
            float fDistance = (Asura_Camera::GetPosition() - *Asura_Hierarchy_System::s_pxPos).Magnitude();
            fDistance *= Asura_Camera::s_axCameraStorage[(unsigned int)iCam].m_fLODMetric;
            if (fDistance < 20.0f)
                bRenderSimple = false;
        }
    }
    return bRenderSimple;
}

// Points GX at this frame's run of the render buffer, the texture coordinates and the colours.
void Asura_GX_SmoothSkin::SetupArrays() const
{
    bool bIncludeNormals = m_bIncludeNormals;
    PPCSync();
    Asura_GX_SmoothSkin_Output_Vertex *pxRenderVertices =
        &Asura_GX_SmoothSkin_RenderBuffer::s_axRenderVertices
             [Asura_GX_SmoothSkin_RenderBuffer::s_auRenderVertexPtr
                  [Asura_GX_SmoothSkin_RenderBuffer::s_pxRenderVertexCPUIndex]];
    GXSetArray(GX_VA_POS, pxRenderVertices, sizeof(Asura_GX_SmoothSkin_Output_Vertex));
    if (bIncludeNormals)
        GXSetArray(GX_VA_NRM, &pxRenderVertices->m_xNormal, sizeof(Asura_GX_SmoothSkin_Output_Vertex));
    GXSetArray(GX_VA_TEX0, m_pxTexInfo, sizeof(Asura_GX_SmoothSkin_TexInfo));
    GXSetArray(GX_VA_CLR0, m_pucColours, (unsigned char)m_uColourDepth);
}

// Adds the triangles to one render system's tally and to the frame's total.
static inline void AddTriangles(int iSystem, int iTriangles)
{
    Asura_Render::s_aiNumberOfTrianglesRendered[iSystem] += iTriangles;
    Asura_Render::s_iNumTriPassesRendered += iTriangles;
}

// Moves the skin's vertices for this frame and draws its display list once per camera it is visible from.
void Asura_GX_SmoothSkin::Render(unsigned int uCamVisFlags) const
{
    CalculateBoneOffsets();
    CalculateAndConvertVertexPositions(ShouldRenderSimple(uCamVisFlags));

    GXInvalidateVtxCache();
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_INDEX16);
    if (m_bIncludeNormals)
        GXSetVtxDesc(GX_VA_NRM, GX_INDEX16);
    else
        GXSetVtxDesc(GX_VA_NRM, GX_NONE);
    GXSetVtxDesc(GX_VA_TEX0, GX_INDEX16);
    SetupArrays();

    for (int iCam = Asura_Camera::GetNumberOfCameras(); iCam--;) {
        if (Asura_Camera::IsCameraActive(iCam) && ((1 << iCam) & uCamVisFlags)) {
            Asura_Camera::SetCameraIndex(iCam);
            Asura_Render::Platform_ApplyCameraSettings();
            if (m_xDisplayListBlock.m_pucData)
                GXCallDisplayList(m_xDisplayListBlock.m_pucData, m_xDisplayListBlock.m_uSize);
            AddTriangles(4, m_uNumberOfIndices - 2);
        }
    }

    Asura_Render::CurrentStates.RequestZBufferCompareMode(ASURA_ZBUFFERCMP_LESSEQUAL);
    Asura_GX_SmoothSkin_RenderBuffer::PostRenderVerts();
}
