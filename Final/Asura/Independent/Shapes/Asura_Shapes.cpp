// Shapes and shape instances. A shape holds its LOS collision mesh, render data and fragment hash from its chunk. A
// shape instance places a shape or an animated skin in the world and keeps its module list; renders it for each
// camera that can see it (or adds it to the sorted render); answers LOS tests.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Shape.h"
#include "Asura_Shape_Instance.h"
#include "Asura_Shape_System.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Collision_Box.h"
#include "Asura_CollisionMesh.h"
#include "Asura_Animation.h"
#include "Asura_Hierarchy.h"
#include "Asura_Bounding_Box.h"
#include "Asura_Matrix_3x3.h"
#include "Asura_Module.h"
#include "Asura_Camera.h"
#include "Asura_Render.h"
#include "Asura_SortedRender.h"
#include "Asura_Lighting_System.h"
#include "Asura_Hierarchy_System.h"
#include "Asura_RoundToInt.h"

static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

inline Asura_Shape *Asura_Shape_Handler::GetShape(unsigned int uHash)
{
    return m_xShapeTree.GetDataByHash(uHash, true);
}

Asura_Shape::Asura_Shape(unsigned int uHash, Asura_Chunk_Stream &xStream)
{
    m_uFlags = 0;
    m_uHashID = uHash;
    m_uFragmentHashID = 0;
    m_pxLOSCollisionData = 0;
    m_pxDynamicsCollisionMesh = 0;
    m_pxDynamicsCollisionData = 0;
    m_pxRenderData = 0;

    Asura_Chunk_Memory_Stream *pxMemoryStream = (Asura_Chunk_Memory_Stream *)&xStream;
    const char *pcChunkBuffer = (const char *)pxMemoryStream->GetAddress();

    unsigned int uFlags = *(const unsigned int *)pcChunkBuffer;
    pcChunkBuffer += 4;

    if (uFlags & 1) {
        m_pxLOSCollisionData = new Asura_CollisionMesh(pcChunkBuffer);
    }
    if (uFlags & 2) {
        m_pxRenderData = new Asura_Platform_Shape_RenderData(pcChunkBuffer);
    }
    if (uFlags & 4) {
        m_uFragmentHashID = *(const unsigned int *)pcChunkBuffer;
        pcChunkBuffer += 4;
    }
    if (uFlags & 8) {
        m_pxDynamicsCollisionMesh = new Asura_CollisionMesh(pcChunkBuffer);
    }
}

Asura_Shape::~Asura_Shape()
{
    delete m_pxLOSCollisionData;
    delete m_pxDynamicsCollisionMesh;
    delete m_pxDynamicsCollisionData;
    delete m_pxRenderData;
}

void Asura_Shape::SetShapeData(unsigned int uFlags, Asura_Bounding_Box *pxBB)
{
    m_uFlags = uFlags;
    if (pxBB) {
        if (!m_pxDynamicsCollisionData)
            m_pxDynamicsCollisionData = new Asura_Collision_Box(*pxBB);
        else
            m_pxDynamicsCollisionData->ChangeBB(*pxBB);
    }
}

Asura_Shape_Instance::Asura_Shape_Instance()
    : m_iLastKnownModule(-1), m_uIgnoreForThisPlayer(999), m_uRenderOnlyForThisPlayer(999),
      m_xLightingSolution(true, false)
{
    m_uFlags = 0;
    Platform_SetDefaultAmbientRGB();
    m_uShapeHashID = 0;
    m_pxTheShape = 0;
    m_pxAnimation = 0;
    m_pxParentAnimation = 0;
    m_ausModuleList[0] = 0xFFFF;
    m_xRotatedDisplacedBB.Reset();
    m_xPos.x = 1.0e30f;
    m_xPos.y = 1.0e30f;
    m_xPos.z = 1.0e30f;
    m_xOri.Identity();
    m_fAlpha = 1.0f;
    m_fAnimTimestep = -1.0f;
}

Asura_Shape_Instance::~Asura_Shape_Instance()
{
    if (m_pxAnimation) {
        m_pxAnimation->m_pxParent = 0;
        delete m_pxAnimation;
    }
}

void Asura_Shape_Instance::SetShape(const unsigned int uShapeHashID)
{
    if (m_pxAnimation) {
        m_pxAnimation->m_pxParent = 0;
        delete m_pxAnimation;
        m_pxAnimation = 0;
    }
    if (m_uShapeHashID != uShapeHashID) {
        m_uShapeHashID = uShapeHashID;
        if (!uShapeHashID)
            m_pxTheShape = 0;
        else
            m_pxTheShape = Asura_Shape_System::s_xHandler.GetShape(uShapeHashID);
    }
}

void Asura_Shape_Instance::SetAnimationPointer(Asura_Animation *pxAnimation)
{
    if (m_pxAnimation) {
        m_pxAnimation->m_pxParent = 0;
        delete m_pxAnimation;
    }
    m_pxAnimation = pxAnimation;
}

void Asura_Shape_Instance::SetSkinAndAnimID(const unsigned int uSkinID, const unsigned int uAnimID,
                                            const int iAnimFlags, float fInitialAnimTime)
{
    if (m_uShapeHashID) {
        m_uShapeHashID = 0;
        m_pxTheShape = 0;
    }
    if (m_pxAnimation) {
        unsigned int uCurrentSkinID = 0;
        if (m_pxAnimation->Skin)
            uCurrentSkinID = m_pxAnimation->Skin->m_uNameHashID;
        if (uCurrentSkinID != uSkinID) {
            m_pxAnimation->SetSkin(uSkinID, false);
            if (m_pxAnimation->Skin)
                m_pxAnimation->m_xPrimaryWrapper.StartAnim2(uAnimID, iAnimFlags, 0.0f, -fInitialAnimTime);
        } else if (uAnimID != m_pxAnimation->m_xPrimaryWrapper.GetPrimaryAnimHashID()) {
            m_pxAnimation->m_xPrimaryWrapper.StartAnim2(uAnimID, iAnimFlags, 0.2f, -fInitialAnimTime);
        }
    } else {
        m_pxAnimation = new Asura_Animation(uSkinID);
        if (m_pxAnimation) {
            m_pxAnimation->m_xPrimaryWrapper.StartAnim2(uAnimID, iAnimFlags, 0.0f, -fInitialAnimTime);
            if (m_pxParentAnimation)
                m_pxAnimation->m_pxParent = m_pxParentAnimation;
        }
    }
}

void Asura_Shape_Instance::ChangeAnimation(const unsigned int uAnimID, const int iAnimFlags, float fTweenDuration)
{
    if (m_pxAnimation)
        m_pxAnimation->m_xPrimaryWrapper.StartAnim2(uAnimID, iAnimFlags, fTweenDuration, 0.0f);
}

void Asura_Shape_Instance::ChangeAnimation(const unsigned int uAnimID, const int iAnimFlags, float fTweenDuration,
                                           float fStartPos, float fEndPos)
{
    if (m_pxAnimation)
        m_pxAnimation->m_xPrimaryWrapper.PlayAnimToPos(uAnimID, fStartPos, fEndPos, iAnimFlags, fTweenDuration);
}

bool Asura_Shape_Instance::IsShape() const
{
    return m_pxTheShape != 0;
}

void Asura_Shape_Instance::SetNewPosAndOri(const Asura_Vector_3 &xPos, const Asura_Matrix_3x3 &xOri)
{
    m_xPos = xPos;
    m_xOri = xOri;
    if (m_pxTheShape) {
        m_xRotatedDisplacedBB.FromOBB(m_pxTheShape->m_pxLOSCollisionData->m_xBoundingBox, xOri, false);
        m_xRotatedDisplacedBB.Displace(m_xPos);
    }
}

void Asura_Shape_Instance::CalculateModuleList()
{
    Asura_Module_System::s_xHandler.TestModuleTree(m_xRotatedDisplacedBB, Asura_Module_System::CullingListModuleCallback);
    Asura_Module_System::s_xHandler.FillModuleList(m_ausModuleList);
}

void Asura_Shape_Instance::InvalidateModuleList()
{
    m_ausModuleList[0] = 0xFFFF;
}

inline bool Asura_Shape_Instance::IsSphereInFrustum()
{
    const Asura_CollisionMesh *pxMesh = m_pxTheShape->m_pxLOSCollisionData;
    return Asura_Camera::IsSphereInFrustum(m_xPos + pxMesh->m_xBoundingBox.CalculateCentre() * m_xOri,
                                           pxMesh->m_fBoundingRadius);
}

// Whether any module in a shape's 0xffff-terminated four-entry list is visible to the current camera.
inline bool IsAnyListedModuleVisible(const unsigned short *pusModuleList)
{
    bool bVisible = false;
    for (int i = 0; i < 4; i++) {
        if (pusModuleList[i] == 0xFFFF)
            break;
        if (Asura_Module_System::s_xHandler.IsModuleVisible(pusModuleList[i], Asura_Camera::s_ucCameraIndexBitFlag)) {
            bVisible = true;
            break;
        }
    }
    return bVisible;
}

void Asura_Shape_Instance::Render(unsigned int uCamVisFlags)
{
    if (!Asura_Render::s_abSystemEnabled[ASURA_RENDER_SYSTEM_OBJECTS])
        return;

    unsigned int uPlayer;
    const Asura_Shape *pxShape = m_pxTheShape;
    Asura_Animation *pxAnim = m_pxAnimation;

    if (!pxShape && !pxAnim)
        return;
    if (1.0e30f == m_xPos.x)
        return;

    if (pxShape) {
        if (pxShape->m_uFlags & 4)
            return;
        if (!uCamVisFlags) {
            unsigned int uCam = Asura_Camera::GetNumberOfCameras();
            while (uCam-- != 0) {
                uCamVisFlags <<= 1;
                bool bIsAttachedToAnim = m_pxParentAnimation != 0;
                if (bIsAttachedToAnim && Asura_Hierarchy_System::s_bJustRenderForCurCam &&
                    uCam != Asura_Camera::s_uCameraIndex)
                    continue;
                Asura_Camera::SetCameraIndex(uCam);
                if (!Asura_Camera::IsCameraActive())
                    continue;
                uPlayer = Asura_Camera::s_pxCurrentCamera->EntityToIgnore;
                if (m_uRenderOnlyForThisPlayer != 999 && uPlayer != m_uRenderOnlyForThisPlayer)
                    continue;
                if (bIsAttachedToAnim && uPlayer == m_pxParentAnimation->GetRootParentEntityGUID())
                    continue;
                if (uPlayer == m_uIgnoreForThisPlayer)
                    continue;
                if (m_ausModuleList[0] != 0xFFFF) {
                    if (!(m_uFlags & 0x40)) {
                        if (!IsAnyListedModuleVisible(m_ausModuleList))
                            continue;
                    }
                    if (!(m_uFlags & 0x800) && !IsSphereInFrustum())
                        continue;
                } else {
                    if (!(m_uFlags & 0x800) && !IsSphereInFrustum())
                        continue;
                    if (!(m_uFlags & 0x40) &&
                        !Asura_Module_System::s_xHandler.DoesBBIntersectVisibleModule(m_xRotatedDisplacedBB,
                                                                                    &m_iLastKnownModule))
                        continue;
                }
                uCamVisFlags |= 1;
            }
        }
        if (!uCamVisFlags)
            return;
        if (Asura_SortedRender::m_bActive) {
            Asura_SortedRender::AddShape(this, uCamVisFlags);
            return;
        }
        unsigned int uARGB = RoundToInt(255.0f * m_fAlpha) << 24;
        if (m_uFlags & 0x80)
            uARGB |= 0x808080;
        else
            uARGB |= m_uFlags & 0x20 ? Asura_Lighting_System::s_uEntityAmbientRGB : m_uAmbientARGB & 0xFFFFFF;
        pxShape->Project_Render(this, uARGB, uCamVisFlags);
        return;
    }

    unsigned int uRenderFlags = 0;
    if (m_uFlags & 0x81) {
        uRenderFlags |= 0x4000000;
        if (m_uFlags & 0x80) {
            pxAnim->SetRGB(0.5f, 0.5f, 0.5f, true);
        } else {
            unsigned int uRGB = m_uFlags & 0x20 ? Asura_Lighting_System::s_uEntityAmbientRGB : m_uAmbientARGB;
            pxAnim->SetRGB((float)((uRGB >> 16) & 0xFF) / 255.0f, (float)((uRGB >> 8) & 0xFF) / 255.0f,
                           (float)(uRGB & 0xFF) / 255.0f, true);
        }
    }
    if (m_uFlags & 2)
        uRenderFlags |= 0x40000000;
    if (m_uFlags & 0x40)
        uRenderFlags |= 0x20000000;
    if (m_uFlags & 0x400)
        uRenderFlags |= 0x8000000;
    if (m_uFlags & 0x800)
        uRenderFlags |= 0x10000000;

    pxAnim->SetAlpha(m_fAlpha, true);
    if (m_uFlags & 0x200) {
        Asura_Vector_3 xPos = m_xPos;
        Asura_Matrix_3x3 xMat = m_xOri;
        Asura_Vector_3 xPosOffset;
        Asura_Quat xQuatOffset;
        if (pxAnim->GetMovementOffset(&xPosOffset, &xQuatOffset)) {
            Asura_Matrix_3x3 xMatOffset;
            xQuatOffset.ToMatrix(xMatOffset);
            xPos = xPos + xPosOffset * xMat;
            xMat = xMat * xMatOffset;
        }
        pxAnim->Update(xPos, xMat, m_fAnimTimestep, uRenderFlags);
    } else {
        pxAnim->Update(m_xPos, m_xOri, m_fAnimTimestep, uRenderFlags);
    }
}

void Asura_Shape_Instance::RenderShadow(const unsigned int uCamVisFlags)
{
}

bool Asura_Shape_Instance::LOSTest(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xOrient,
                                   const Asura_LOS_InputData *pxInput,
                                   Asura_LOS_OutputData *pxOutput) const
{
    if (m_pxTheShape && m_pxTheShape->m_pxLOSCollisionData)
        return m_pxTheShape->m_pxLOSCollisionData->LOSTest(xPosition, xOrient, pxInput, pxOutput);
    if (m_pxAnimation) {
        if (m_uFlags & 0x200) {
            Asura_Vector_3 xPos = xPosition;
            Asura_Matrix_3x3 xMat = xOrient;
            Asura_Vector_3 xPosOffset;
            Asura_Quat xQuatOffset;
            if (m_pxAnimation->GetMovementOffset(&xPosOffset, &xQuatOffset)) {
                Asura_Matrix_3x3 xMatOffset;
                xQuatOffset.ToMatrix(xMatOffset);
                xPos = xPos + xPosOffset * xMat;
                xMat = xMat * xMatOffset;
            }
            return m_pxAnimation->LOSTest(xPos, xMat, pxInput, pxOutput);
        }
        return m_pxAnimation->LOSTest(xPosition, xOrient, pxInput, pxOutput);
    }
    return false;
}

unsigned int Asura_Shape_Instance::GetShapeOrSkinHashID() const
{
    if (m_pxTheShape)
        return m_uShapeHashID;
    if (m_pxAnimation && m_pxAnimation->Skin)
        return m_pxAnimation->Skin->m_uNameHashID;
    return 0;
}

bool Asura_Shape_Instance::GetMarkerLocationFromHash(unsigned int uHash, Asura_Vector_3 *pxPosition,
                                                     Asura_Matrix_3x3 *pxOrientation, bool bWorldSpace,
                                                     int iIndex) const
{
    if (m_pxAnimation == 0) {
        return false;
    } else {
        return m_pxAnimation->GetMarkerLocationFromHash(uHash, pxPosition, pxOrientation, bWorldSpace, iIndex);
    }
}

void Asura_Shape_Instance::SetTextureAnimSequence(unsigned int uSequence)
{
    if (m_pxAnimation)
        m_pxAnimation->m_xTextureAnimController.SetSequence(uSequence);
}

void Asura_Shape_Instance::SetTextureAnimSpeed(float fSpeed)
{
    if (m_pxAnimation)
        m_pxAnimation->m_xTextureAnimController.m_fSpeed = fSpeed;
}
