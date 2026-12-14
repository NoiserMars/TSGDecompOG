// Platform hierarchy renderers, keyed on the current skin's name hash. With s_bJustRenderForCurCam set, only the
// current camera's bit is rendered.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Hierarchy_System.h"
#include "Asura_Hierarchy_Skin.h"
#include "Asura_GX_HierarchyRenderer.h"
#include "Asura_GX_SmoothSkinRenderer.h"
#include "Asura_Material.h"
#include "Asura_Camera.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

void Asura_Hierarchy_System::Platform_Initialise()
{
}

void Asura_Hierarchy_System::Platform_Reset()
{
}

void Asura_Hierarchy_System::Platform_Shutdown()
{
}

void Asura_Hierarchy_System::Platform_RenderSkin(const Asura_Animation *pxAnimation, float fLOD, int iTexIDOverride,
                                                 unsigned int uFlags, unsigned int uCameras,
                                                 const Asura_Vector_3 &xLightDirection, float fAlpha, const void *pData)
{
    if (s_bJustRenderForCurCam)
        uFlags = 1 << Asura_Camera::s_uCameraIndex;
    Asura_GX_SmoothSkinRenderer::RenderSmoothSkin(s_pxSkin->m_uNameHashID, uFlags, iTexIDOverride);
}

void Asura_Hierarchy_System::Platform_RenderHierarchy(const Asura_Animation *pxAnimation, unsigned int uFlags,
                                                      unsigned int uCameras, const Asura_Vector_3 &xLightDirection,
                                                      float fAlpha, const int iLOD, const void *pData)
{
    if (s_bJustRenderForCurCam)
        uFlags = 1 << Asura_Camera::s_uCameraIndex;
    Asura_GX_HierarchyRenderer::RenderHierarchy(s_pxSkin->m_uNameHashID, uFlags);
}

int Asura_Hierarchy_Skin::Platform_GetTextureIndex() const
{
    int iMaterialIndex;
    if (NumberOfVertices)
        iMaterialIndex = Asura_GX_SmoothSkinRenderer::GetMaterialIndex(Asura_Hierarchy_System::s_pxSkin->m_uNameHashID);
    else
        iMaterialIndex = Asura_GX_HierarchyRenderer::GetMaterialIndex(Asura_Hierarchy_System::s_pxSkin->m_uNameHashID);
    return Asura_Material_System::GetTextureID(iMaterialIndex, 0);
}

bool Asura_Hierarchy_Skin::Platform_IsOpaque() const
{
    return true;
}
