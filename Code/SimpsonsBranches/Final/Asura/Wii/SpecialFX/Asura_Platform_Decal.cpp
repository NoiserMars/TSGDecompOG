// Wii decals. Collected in a list of vertex buffers, each with its decal template; drawn as one triangle strip per
// buffer for every active camera, using the camera's projection with its [2][2] term cleared.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Decal_System.h"
#include "Asura_Decal_Handler.h"
#include "Asura_Render.h"
#include "Asura_RenderStates.h"
#include "Asura_Camera.h"
#include "Asura_GX.h"
#include "RVL_GX.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Only the decal template's texture index is read here.
#include "Asura_Decal_Template.h"

// Decal vertex: position + texture coordinate (20 bytes).
class Asura_GX_DecalVertex {
public:
    float X;
    float Y;
    float Z;
    float U;
    float V;
};

// Strip of up to 1024 decal vertices sharing one decal template. The buffers form a list, drawn and freed as a whole.
class Asura_GX_DecalBuffer {
public:
    ~Asura_GX_DecalBuffer()
    {
        delete m_pxNextDecalBuffer;
    }

    void Render()
    {
        Asura_Render::CurrentStates.RequestTextureIndex(0, m_pxDecalTemplate->m_iTextureIndex);
        for (int i = 0; i < Asura_Camera::GetNumberOfCameras(); ++i) {
            Asura_Camera::SetCameraIndex(i);
            if (Asura_Camera::IsCameraActive()) {
                Asura_Render::ApplyCameraSettings();
                float (*pafProjMatrix)[4] = Asura_GX::s_xProjMatrix;
                float xProjMatrix[4][4];
                PSMTXCopy(pafProjMatrix, xProjMatrix);
                xProjMatrix[2][2] = 0.0f;
                GXSetProjection(xProjMatrix, GX_PERSPECTIVE);
                GXBegin(GX_TRIANGLESTRIP, GX_VTXFMT3, m_uNumberOfStripTris + 2);
                for (unsigned int u = 0; u < m_uNumberOfStripTris + 2; ++u) {
                    GXPosition3f32(m_axVertices[u].X, m_axVertices[u].Y, m_axVertices[u].Z);
                    GXTexCoord2f32(m_axVertices[u].U, m_axVertices[u].V);
                }
                const unsigned int uNumberOfStripTris = m_uNumberOfStripTris;
                Asura_Render::s_aiNumberOfTrianglesRendered[10] += uNumberOfStripTris;
                Asura_Render::s_iNumTriPassesRendered += uNumberOfStripTris;
                GXSetProjection(pafProjMatrix, GX_PERSPECTIVE);
            }
        }
        if (m_pxNextDecalBuffer)
            m_pxNextDecalBuffer->Render();
    }

    Asura_GX_DecalVertex m_axVertices[1024];                 // 0x0000
    unsigned int m_uMaxNumberOfIndices;                      // 0x5000
    unsigned int m_uVertexStripIndex;                        // 0x5004
    unsigned int m_uNumberOfStripTris;                       // 0x5008 triangles in the strip
    unsigned int m_uCurrentIndex;                            // 0x500C
    unsigned int m_uMaxIndex;                                // 0x5010
    const Asura_Decal_Template *m_pxDecalTemplate;           // 0x5014 the template whose texture the strip uses
    Asura_GX_DecalBuffer *m_pxNextDecalBuffer;               // 0x5018 the next buffer in the list
};
typedef char AsuraGXDecalBufferSize[sizeof(Asura_GX_DecalBuffer) == 20508 ? 1 : -1];

// The head of the list of decal buffers.
Asura_GX_DecalBuffer *g_pxFirstDecalBuffer;

void Asura_Decal_System::Platform_Initialise()
{
    g_pxFirstDecalBuffer = 0;
}

void Asura_Decal_System::Platform_Reset()
{
    delete g_pxFirstDecalBuffer;
    g_pxFirstDecalBuffer = 0;
}

void Asura_Decal_System::Platform_Shutdown()
{
    delete g_pxFirstDecalBuffer;
    g_pxFirstDecalBuffer = 0;
}

void Asura_Decal_Handler::Platform_Render()
{
    if (!g_pxFirstDecalBuffer)
        return;
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    GXSetNumChans(1);
    GXSetNumTexGens(1);
    GXSetNumTevStages(1);
    GXSetTevSwapMode(GX_TEVSTAGE0, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY, GX_FALSE, 125);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GXSetTevOp(GX_TEVSTAGE0, GX_DECAL);
    Asura_Render::CurrentStates.RequestTranslucencyMode(ASURA_TRANSLUCENCY_DOUBLECOLOUR);
    Asura_Render::CurrentStates.RequestCullMode(ASURA_CULLMODE_NONE);
    Asura_Render::CurrentStates.RequestZBufferEnabled(true);
    Asura_Render::CurrentStates.RequestZBufferWriteEnabled(false);
    Asura_Render::CurrentStates.RequestZBufferCompareMode(ASURA_ZBUFFERCMP_LESSEQUAL);
    g_pxFirstDecalBuffer->Render();
    Asura_Render::CurrentStates.RequestZBufferWriteEnabled(true);
}
