#ifndef ASURA_HIERARCHY_SYSTEM_H
#define ASURA_HIERARCHY_SYSTEM_H

#include "Asura_Vector_3.h"
#include "Asura_Matrix_3x3.h"
#include "Asura_Hierarchy_Skin.h"

class Asura_Animation;
class Asura_Hierarchy_Tween;

// Engine hierarchy render flags (low byte belongs to the project).
enum Asura_HierarchyRenderFlags {
    ASURA_HIERARCHY_RENDER_MASK_PROJECT = 0x000000ff,
    ASURA_HIERARCHY_RENDER_MASK_ENGINE = 0xffffff00,
    ASURA_HIERARCHY_RENDER_UPDATEBONESALWAYS = 0x01000000,
    ASURA_HIERARCHY_RENDER_DONTRENDER = 0x02000000,
    ASURA_HIERARCHY_RENDER_FORCE_AMBIENT_COLOUR_ONLY = 0x04000000,
    ASURA_HIERARCHY_RENDER_BONES_IN_WORLDSPACE = 0x08000000,
    ASURA_HIERARCHY_RENDER_NO_FRUSTUM_TEST = 0x10000000,
    ASURA_HIERARCHY_RENDER_NO_MODULELINK_TEST = 0x20000000,
    ASURA_HIERARCHY_RENDER_NO_SHADOW = 0x40000000,
    ASURA_HIERARCHY_RENDER_NO_SOUND = 0x80000000
};

//-----------------------------------------------------------------------------
// Purpose: Hierarchy system (static service).
//-----------------------------------------------------------------------------
// Renders animated hierarchies and skins through the platform / project hooks and the render callbacks. Also gives
// a bone's world-space position and orientation.
class Asura_Hierarchy_System {
    friend struct Asura_SortedRenderItem_Animation;
    friend class Asura_Animation;
    friend class Asura_Animation_System;
    static void Initialise();
    static void Shutdown();
    static void Reset();
public:
    static bool BonesToWorldspaceFromTweenStorage();
private:
    static void RenderAnimation(Asura_Animation *pxAnim, const Asura_Vector_3 &xPos,
                                const Asura_Matrix_3x3 &xOri, unsigned int uRenderFlags);
    static void Render(Asura_Animation *pxAnimation, const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xOrient,
                       unsigned int uCamVisFlags, unsigned int uRenderFlags, const Asura_Vector_3 &xBSCentre, float fBSRadius,
                       bool bUpdateGlobals);
public:
    static Asura_Matrix_3x3 GetWorldspaceBoneOri(int iBoneIdx);
    static Asura_Vector_3 GetWorldspaceBonePos(int iBoneIdx);
private:
    static void Platform_Initialise();
    static void Platform_Reset();
    static void Platform_Shutdown();
public:
    static void Platform_RenderSkin(const Asura_Animation *pxAnimation, float fLOD, int iTexIDOverride, unsigned int uFlags,
                                    unsigned int uCameras, const Asura_Vector_3 &xLightDirection, float fAlpha,
                                    const void *pData);
    static void Platform_RenderHierarchy(const Asura_Animation *pxAnimation, unsigned int uFlags, unsigned int uCameras,
                                         const Asura_Vector_3 &xLightDirection, float fAlpha, const int iLOD,
                                         const void *pData);
private:
    static void Project_Initialise();
    static void Project_Shutdown();
    static void Project_Reset();
public:
    static void Project_RenderSkin(const Asura_Animation *pxAnimation, unsigned int uCamVisFlags, unsigned int uRenderFlags,
                                   const Asura_Vector_3 &xLightDirection, float fAlpha);
    static void Project_RenderHierarchy(const Asura_Animation *pxAnimation, unsigned int uCamVisFlags, unsigned int uRenderFlags,
                                        const Asura_Vector_3 &xLightDirection, float fAlpha);
    static Asura_Hierarchy_Skin *Project_AllocateSkin();

    static Asura_Hierarchy_Skin *s_pxSkin;
    static bool s_bJustRenderForCurCam;   // read by the Wii render hooks
    // Turns culling off; set by the menu's animation element around its model render.
    static bool s_bNoCulling;
    static bool s_bBoneUpdatesEnabled;
    static Asura_Hierarchy_Tween *s_pxTweenStorage;
    static bool s_bBonesInWorldspace;
    static const Asura_Matrix_3x3 *s_pxOri;
    static const Asura_Vector_3 *s_pxPos;
    static Asura_Vector_3 s_axBonePos[45];
    static Asura_Matrix_3x3 s_axBoneOri[45];
    static void (*s_pfnHierarchyRenderFunction)(const Asura_Animation *, unsigned int, unsigned int, const Asura_Vector_3 &, float);
    static void (*s_pfnSkinRenderFunction)(const Asura_Animation *, unsigned int, unsigned int, const Asura_Vector_3 &, float);
};

#endif
