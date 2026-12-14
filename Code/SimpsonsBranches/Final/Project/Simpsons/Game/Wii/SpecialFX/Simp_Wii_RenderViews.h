#ifndef SIMP_WII_RENDER_VIEWS_H
#define SIMP_WII_RENDER_VIEWS_H
// Wii render types shared by the game's Wii rendering files: texture animation output, smooth skins, hierarchy
// strips and hierarchies, plus the GX calls they use.
#include "Asura_Vector_3.h"
#include "Asura_Matrix_3x3.h"
#include "Asura_Render.h"
#include "Asura_Material.h"
#include "Asura_Camera.h"
#include "Asura_Module_System.h"
#include "Asura_TextureAnimation.h"
#include "Asura_GX.h"
#include "Asura_GX_SmoothSkin.h"
#include "Asura_GX_SmoothSkinRenderer.h"
#include "Asura_GX_Hierarchy.h"
#include "Asura_GX_HierarchyRenderer.h"
#include "Asura_Hierarchy_System.h"
#include "RVL_GX.h"
#include "Asura_GX_Texture_Management.h"
#include "Asura_GX_Environment.h"

// Layout checks
#define WII_VIEW_OFFSET(type,member,value) typedef char type##_##member##_offset[(unsigned int)&((type*)0)->member==value?1:-1]
WII_VIEW_OFFSET(Asura_Render_States,ZBufferCompareMode,20);
WII_VIEW_OFFSET(Asura_Render_States,ZBufferWriteEnabled,24);
WII_VIEW_OFFSET(Asura_Render_States,AlphaTest,36);
WII_VIEW_OFFSET(Asura_Render_States,m_iAlphaTestRef,44);
WII_VIEW_OFFSET(Asura_GX_SmoothSkin,m_bIncludeNormals,48);
WII_VIEW_OFFSET(Asura_GX_SmoothSkin,m_xDisplayListBlock,52);
WII_VIEW_OFFSET(Asura_GX_Hierarchy_Strip,m_pDisplayList,16);
typedef char WiiHierarchyStripSize[sizeof(Asura_GX_Hierarchy_Strip)==20?1:-1];
typedef char WiiCameraStorageStride[sizeof(Asura_CameraData)==136?1:-1];
WII_VIEW_OFFSET(Asura_Module_Handler,NumberOfModules,12);
WII_VIEW_OFFSET(Asura_Module_Handler,RenderList,16);
WII_VIEW_OFFSET(Asura_Frustum_Planes,m_bInvalid,4);
#undef WII_VIEW_OFFSET
#endif
