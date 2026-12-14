// Sorted-render queue. Between Start and End, shapes and animations are queued as items in a fixed storage block; End
// builds a binary tree from the queue by sort key and draws it in order. Opaque items sort by texture. Translucent
// ones are queued once per camera that sees them, keyed far to near from that camera.
#include "Asura_MemoryManagement_System.h"
#include "Asura_SortedRender.h"
#include "Asura_Animation.h"
#include "Asura_Camera.h"
#include "Asura_ClientEntity_Glass.h"
#include "Asura_Hierarchy.h"
#include "Asura_Hierarchy_System.h"
#include "Asura_Material.h"
#include "Asura_RoundToInt.h"
#include "Asura_Shape.h"
#include "Asura_Shape_Instance.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

bool Asura_SortedRender::m_bActive;
int Asura_SortedRender::s_iQueueSize;
Asura_SortedRenderItem *Asura_SortedRender::s_apxRenderQueue[300];
unsigned int Asura_SortedRender::s_uStorageUsed;
char Asura_SortedRender::s_acRenderItemStorage[16384];

// Translucent item key: far items first, by distance from the camera in thousandths.
inline void Asura_SortedRenderItem::SetupAlphaSortKey(int iCamera, const Asura_Vector_3 &xPosition)
{
    Asura_Camera::SetCameraIndex(iCamera);
    float fDistance = (xPosition - Asura_Camera::s_pxCurrentCamera->Position).Magnitude();
    if (fDistance > 2000000.0f)
        fDistance = 2000000.0f;
    m_uSortKey = -1 - RoundToInt(fDistance * 1000.0f);
}

inline void Asura_SortedRenderItem_Shape::Render() const
{
    m_pxSI->Render(m_uCamVisFlags);
}

inline void Asura_SortedRenderItem_Glass::Render() const
{
    m_pxGlass->Platform_Render(m_uCamVisFlags);
}

void Asura_SortedRender::Start()
{
    m_bActive = true;
    s_iQueueSize = 0;
    s_uStorageUsed = 0;
}

// Builds a binary tree from the queue on the sort key (equal keys go lower or higher by successive bits of the queue
// index), then draws it.
void Asura_SortedRender::End()
{
    if (m_bActive)
    {
        m_bActive = false;
        if (s_iQueueSize)
        {
            Asura_SortedRenderItem *pxRoot = s_apxRenderQueue[0];
            for (int i = 1; i < s_iQueueSize; i++)
            {
                Asura_SortedRenderItem *pxToAdd = s_apxRenderQueue[i];
                Asura_SortedRenderItem **ppxInsertionPoint = &pxRoot;
                int iDepthSinceEqual = 0;
                while (*ppxInsertionPoint)
                {
                    bool bHigher;
                    if (pxToAdd->m_uSortKey > (*ppxInsertionPoint)->m_uSortKey)
                    {
                        bHigher = true;
                    }
                    else if (pxToAdd->m_uSortKey < (*ppxInsertionPoint)->m_uSortKey)
                    {
                        bHigher = false;
                    }
                    else
                    {
                        bHigher = (i & (1 << iDepthSinceEqual)) != 0;
                        iDepthSinceEqual++;
                    }
                    ppxInsertionPoint = bHigher ? &(*ppxInsertionPoint)->m_pxHigher : &(*ppxInsertionPoint)->m_pxLower;
                }
                *ppxInsertionPoint = pxToAdd;
            }
            pxRoot->RenderRecursive();
        }
    }
}

void Asura_SortedRender::AddShape(Asura_Shape_Instance *pxSI, unsigned int uCamVisFlags)
{
    if (m_bActive)
    {
        Asura_Shape *pxShape = pxSI->m_pxTheShape;
        bool bAlphaSort = true;
        if (1.0f == pxSI->GetAlpha() && pxShape->Platform_IsOpaque())
            bAlphaSort = false;

        if (bAlphaSort)
        {
            unsigned int uCameraBit;
            int iCamera = Asura_Camera::GetNumberOfCameras();
            uCameraBit = 1 << (iCamera - 1);
            while (iCamera--)
            {
                if (uCameraBit & uCamVisFlags)
                {
                    Asura_SortedRenderItem_Shape *pxShapeItem =
                        (Asura_SortedRenderItem_Shape *)AllocateSpace(sizeof(Asura_SortedRenderItem_Shape));
                    pxShapeItem->Set(pxSI);
                    s_apxRenderQueue[s_iQueueSize++] = pxShapeItem;
                    pxShapeItem->m_uCamVisFlags = uCameraBit;
                    pxShapeItem->SetupAlphaSortKey(iCamera, pxSI->GetPosition());
                }
                uCameraBit >>= 1;
            }
        }
        else
        {
            Asura_SortedRenderItem_Shape *pxShapeItem =
                (Asura_SortedRenderItem_Shape *)AllocateSpace(sizeof(Asura_SortedRenderItem_Shape));
            pxShapeItem->Set(pxSI);
            s_apxRenderQueue[s_iQueueSize++] = pxShapeItem;
            pxShapeItem->m_uCamVisFlags = uCamVisFlags;
            pxShapeItem->SetupSortKey((Asura_Material_System::GetTextureID(pxShape->Platform_GetMaterialIdx(), 0) + 1), bAlphaSort);
        }
    }
}

void Asura_SortedRender::AddAnimation(Asura_Animation *pxAnimation, const Asura_Vector_3 &_xPosition,
                                      const Asura_Matrix_3x3 &_xOrient, unsigned int uCamVisFlags,
                                      unsigned int uRenderFlags, const Asura_Vector_3 &_xBSCentre, float fBSRadius)
{
    if (m_bActive)
    {
        Asura_Hierarchy_Skin *pxSkin = pxAnimation->Skin;
        bool bAlphaSort = true;
        Asura_Vector_3 xPosition = _xPosition;
        Asura_Matrix_3x3 xOrient = _xOrient;
        Asura_Vector_3 xBSCentre = _xBSCentre;
        if (1.0f == pxAnimation->GetAlpha() && pxSkin->Platform_IsOpaque())
            bAlphaSort = false;
        Asura_SortedRenderItem_Type eType = ASURA_SORTEDRENDERITEM_TYPE_ANIMATION_HIERARCHICAL;
        if (pxSkin->NumberOfVertices)
            eType = ASURA_SORTEDRENDERITEM_TYPE_ANIMATION_SMOOTH_SKIN;

        if (bAlphaSort)
        {
            unsigned int uCameraBit;
            int iCamera = Asura_Camera::GetNumberOfCameras();
            uCameraBit = 1 << (iCamera - 1);
            while (iCamera--)
            {
                if ((uCameraBit & uCamVisFlags) &&
                    (!Asura_Hierarchy_System::s_bJustRenderForCurCam || iCamera == Asura_Camera::s_uCameraIndex))
                {
                    Asura_SortedRenderItem_Animation *pxAnimItem =
                        (Asura_SortedRenderItem_Animation *)AllocateSpace(sizeof(Asura_SortedRenderItem_Animation));
                    pxAnimItem->Set(eType, pxAnimation, xPosition, xOrient, uCameraBit, uRenderFlags, xBSCentre);
                    s_apxRenderQueue[s_iQueueSize++] = pxAnimItem;
                    pxAnimItem->m_fBSRadius = fBSRadius;
                    pxAnimItem->SetupAlphaSortKey(iCamera, xPosition);
                }
                uCameraBit >>= 1;
            }
        }
        else
        {
            Asura_SortedRenderItem_Animation *pxAnimItem =
                (Asura_SortedRenderItem_Animation *)AllocateSpace(sizeof(Asura_SortedRenderItem_Animation));
            pxAnimItem->Set(eType, pxAnimation, xPosition, xOrient, uCamVisFlags, uRenderFlags, xBSCentre);
            s_apxRenderQueue[s_iQueueSize++] = pxAnimItem;
            pxAnimItem->m_fBSRadius = fBSRadius;
            pxAnimItem->SetupSortKey((pxSkin->Platform_GetTextureIndex() + 1), bAlphaSort);
            if (bAlphaSort && pxAnimation && pxAnimation->m_pxParent)
                pxAnimItem->m_uSortKey |= 0x40000000;
        }
    }
}

// In-order draw: lower branch, this item, higher branch.
void Asura_SortedRenderItem::RenderRecursive() const
{
    if (m_pxLower)
        m_pxLower->RenderRecursive();
    switch (m_eType)
    {
    case ASURA_SORTEDRENDERITEM_TYPE_SHAPE:
        ((const Asura_SortedRenderItem_Shape *)this)->Render();
        break;
    case ASURA_SORTEDRENDERITEM_TYPE_ANIMATION_SMOOTH_SKIN:
    case ASURA_SORTEDRENDERITEM_TYPE_ANIMATION_HIERARCHICAL:
        ((const Asura_SortedRenderItem_Animation *)this)->Render();
        break;
    case ASURA_SORTEDRENDERITEM_TYPE_GLASS:
        ((const Asura_SortedRenderItem_Glass *)this)->Render();
        break;
    }
    if (m_pxHigher)
        m_pxHigher->RenderRecursive();
}

void Asura_SortedRenderItem_Animation::Render() const
{
    Asura_Hierarchy_System::Render(m_pxAnimation, m_xPosition, m_xOrient, m_uCamVisFlags, m_uRenderFlags, m_xBSCentre,
                                   m_fBSRadius, true);
}
