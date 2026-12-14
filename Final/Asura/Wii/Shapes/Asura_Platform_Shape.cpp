// Wii shape layer. Shape render data has no chunk data of its own (the 260-byte chunk block is skipped). A shape
// instance is drawn once per active camera that can see it, lit from its position's bounding box, through the GX
// position and normal matrices.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Shape.h"
#include "Asura_Shape_Instance.h"
#include "Asura_Bounding_Box.h"
#include "Asura_Material.h"
#include "Asura_GX.h"
#include "Asura_GX_ShapeRenderer.h"
#include "Asura_Render.h"
#include "Asura_Camera.h"
#include "RVL_GX.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Builds the GX position matrix from the instance's orientation and position.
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

static inline unsigned int MaterialFlags(int iMaterialID)
{
    const Asura_Material *pxMaterial = Asura_Material_System::GetMaterial(iMaterialID);
    return pxMaterial ? pxMaterial->m_uMaterialFlags : 0;
}

Asura_Platform_Shape_RenderData::Asura_Platform_Shape_RenderData(const char *&pcChunkBuffer)
{
    m_pxTheMesh = 0;
    pcChunkBuffer += 260;
}

int Asura_Platform_Shape_RenderData::GetChunkBufferSize()
{
    return 0;
}

void Asura_Platform_Shape_RenderData::FillInChunkBuffer(char *&pcChunkBuffer)
{
}

void Asura_Platform_Shape_RenderData::Load(unsigned int uHandle)
{
}

void Asura_Shape_Instance::Platform_SetAmbientRGB(const unsigned char ucA, const unsigned char ucR, const unsigned char ucG,
                                                  const unsigned char ucB)
{
    m_uAmbientARGB = (ucA << 24) | (ucR << 16) | (ucG << 8) | ucB;
}

void Asura_Shape_Instance::Platform_SetDefaultAmbientRGB()
{
    m_uFlags |= 0x20;
}

void Asura_Platform_Shape_RenderData::GetFragmentHashFromMesh(unsigned int &uHash) const
{
}

unsigned int Asura_Shape::Platform_GetMaterialIdx() const
{
    return Asura_GX_ShapeRenderer::GetShapeMaterial(m_uHashID);
}

// A shape is opaque unless its material is transparent or has flag 0x1000.
static inline bool IsMaterialOpaque(int iMaterial)
{
    return !(Asura_Material_System::IsMaterialTransparent(iMaterial) || (MaterialFlags(iMaterial) & 0x1000));
}

bool Asura_Shape::Platform_IsOpaque() const
{
    return IsMaterialOpaque(Asura_GX_ShapeRenderer::GetShapeMaterial(m_uHashID));
}

void Asura_Shape::Platform_Render(const Asura_Shape_Instance *pxShapeInst, unsigned int uFlags,
                                  unsigned int uCamVisFlags) const
{
    Asura_GX::Set3DProjection(true, false);

    Asura_Bounding_Box bb;
    bb.Reset();
    bb.Set(pxShapeInst->m_xPos);

    Mtx xPosTransform;
    MakePosTransform(xPosTransform, pxShapeInst->m_xOri, pxShapeInst->m_xPos);

    for (int iCam = Asura_Camera::GetNumberOfCameras(); iCam--;) {
        Asura_Camera::SetCameraIndex(iCam);
        if (Asura_Camera::IsCameraActive() && ((1 << iCam) & uCamVisFlags)) {
            Asura_Render::Platform_ApplyCameraSettings();
            Asura_GX::SetUpEntityLights(bb, 0, 0);
            GXSetChanCtrl(GX_ALPHA0, GX_TRUE, GX_SRC_VTX, GX_SRC_REG, 0, GX_DF_NONE, GX_AF_NONE);
            Mtx mv;
            Mtx mvi;
            PSMTXConcat(Asura_GX::s_xViewMatrix, xPosTransform, mv);
            GXLoadPosMtxImm(mv, 0);
            PSMTXInverse(mv, mvi);
            PSMTXTranspose(mvi, mv);
            GXLoadNrmMtxImm(mv, 0);
            Asura_GX_ShapeRenderer::RenderShape(m_uHashID, uCamVisFlags, pxShapeInst->m_fAlpha);
        }
    }
}
