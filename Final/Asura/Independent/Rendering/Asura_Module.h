#ifndef ASURA_MODULE_H
#define ASURA_MODULE_H

// Environment modules: the level's modules, their visibility links and bounding-box tree, and the per-camera
// render list built from them.
#include "Asura_StreamValueViews.h"     // Asura_Vector_3

class Asura_CollisionMesh;
// Environment module: collision mesh, modules visible from it, centre and position.
class Asura_Module {
public:
    Asura_Module();
    ~Asura_Module();
    Asura_CollisionMesh *m_pxCollisionMesh;
    int *VisibleModules;
    int NumberOfVisibleModules;
    int VisibleModulesArraySize;
    Asura_Vector_3 Centre;
    Asura_Vector_3 Position;
};
typedef char AsuraModuleSize[sizeof(Asura_Module) == 40 ? 1 : -1];
class Asura_LBAABB_Tree;
class Asura_Environment;
class Asura_Bounding_Box;

//-----------------------------------------------------------------------------
// Purpose: Module handler.
//-----------------------------------------------------------------------------
// Stores the level's modules and their bounding-box tree. Builds each camera's render list (module links + frustum
// culling), finds the module at a position, fills module lists for bounding-box tests. The static callbacks forward
// tree-walk results to the handler being processed.
class Asura_Module_Handler {
    friend class Asura_Module_System;
public:
    Asura_Module_Handler();
    ~Asura_Module_Handler();
    void AllocateModuleStorage(Asura_Environment &xEnvironment);
    void PreLoad();
    void Reset();
    void Update(const Asura_Vector_3 *pxPosition, const int *piModule);
    void TestModuleTree(const Asura_Bounding_Box &xBB, void (*pfnOutputCallback)(unsigned int));
    void CullingListModuleCallback(unsigned int uModule);
    void FillModuleList(unsigned short *pusList);
    void SetLengthOfVariableLengthCullingList(const unsigned short usLength);
    bool FillVariableLengthModuleList(unsigned short *pusList);
private:
    void VariableLengthCullingListCallback(unsigned int uModule);
public:
    bool DoesBBIntersectVisibleModule(const Asura_Bounding_Box &xBox, int *piLastKnownModule);
    Asura_LBAABB_Tree *CreateLBAABBModuleTree();
    int GetModuleIndexFromPosition(const Asura_Vector_3 &position, int last_known_module_id, const bool bCheckScenery);
    // False with no render list; else whether the module's render-list entry has any of the mask's bits.
    bool IsModuleVisible(int iModule, unsigned int uMask) const {
        return RenderList==0 ? false : (uMask&RenderList[iModule])!=0;
    }
    bool IsModuleVisible(int iModule) const;
    bool IsModuleInFrustum(int iModule) const;
    const Asura_Module *GetModuleData(int iModule) const;
    bool IsExteriorModule(unsigned int uModule) const;
    int GetNumberOfModules() const { return NumberOfModules; }
    bool HasLBAABBModuleTree() const { return m_pxLBAABBModuleTree != 0; }
    unsigned int *CreateModuleTreeLBAABBConversionArray(const unsigned int uNumNodes);
private:
    void AddLinksFromModule(const unsigned int uModule);
public:
    void CullRenderListForCurCam();
private:
    void InitAllModuleTrees();
    void InitTreeForSingleModule(int iModule);
    // Defined in Asura_Module.cpp.
    void ClearRenderAndLinkedInListsForCurCam();
    void AddAllModulesWithoutModLinkingToRenderListForCurCam();
public:
    void AddAllModulesToRenderListForCurCam();
private:
    void CullingTestModuleCallback(const unsigned int uModule);
    void ModuleIndexFromPositionCallback(const unsigned int uModule);
    void ModuleIndexIncludingSceneryFromPositionCallback(const unsigned int uModule);
    void ModuleTestCallback(const unsigned int uIndex);
    static void BuildRenderListInternalCallback(const unsigned int uModule) { s_pxCallbackHandler->AddLinksFromModule(uModule); }
    static void CullingTestModuleInternalCallback(const unsigned int uModule)
    {
        s_pxCallbackHandler->CullingTestModuleCallback(uModule);
    }
    static void ModuleIndexFromPositionInternalCallback(const unsigned int uIndex)
    {
        s_pxCallbackHandler->ModuleIndexFromPositionCallback(uIndex);
    }
    static void ModuleIndexIncludingSceneryFromPositionInternalCallback(const unsigned int uModule)
    {
        s_pxCallbackHandler->ModuleIndexIncludingSceneryFromPositionCallback(uModule);
    }
    static void ModuleTestInternalCallback(const unsigned int uIndex) { s_pxCallbackHandler->ModuleTestCallback(uIndex); }
public:
    // Platform hooks; on the Wii only Platform_Render does anything.
    void Platform_BeginRender();
    void Platform_Render();
    void Platform_EndRender();
private:
    void Platform_Initialise();
    void Platform_Shutdown();

public:
    typedef void ModuleTestCallbackFunction(const unsigned int);
    typedef void RenderFunction(const Asura_Module_Handler *);
private:
    static Asura_Module_Handler *s_pxCallbackHandler;                   // the handler the static callbacks forward to
    static int s_iLastModuleIndex;
    static ModuleTestCallbackFunction *s_pModuleTestCallbackFunction;
    static Asura_Bounding_Box s_xModuleTestBB;
    static unsigned short s_ausModuleList[4];
    static unsigned short s_usNumModulesInList;
    static unsigned short s_ausVariableLengthModuleList[16];
    static unsigned short s_usNumModulesInVariableList;
    static unsigned short s_usMaxNumModulesInVariableList;
    static int s_iVisibleModule;
    static bool s_bInNonExteriorModule;
public:
    static RenderFunction *s_pfnRenderFunction;                         // the environment render (Simp_SpecialFX sets it)

    Asura_Module *ModuleStorage;
    Asura_LBAABB_Tree *m_pxLBAABBModuleTree;
private:
    unsigned int *m_puModuleTreeLBAABBConversionArray;
public:
    int NumberOfModules;                            // 0xC
    unsigned char *RenderList;                      // 0x10 a visibility mask per module
    unsigned char *LinkedInList;
    bool ModuleStorageAllocated;
    bool ModuleLinkingLoaded;
private:
    bool m_bInitialised;
public:
    bool m_bUseModLinks;
private:
    bool m_bUseFrustumCulling;
    bool m_bUseCameraPositionOverride;
    Asura_Vector_3 m_xCameraPositionOverride;      // 0x20
    Asura_Environment *m_pxEnv;                     // 0x2C
};
typedef char AsuraModuleHandlerSize[sizeof(Asura_Module_Handler) == 48 ? 1 : -1];

// Module system: static service around the one module handler.
class Asura_Module_System {
public:
    static void Initialise();
    static void Shutdown();
    static void Reset();
    static void Render();
    static void Update(const Asura_Vector_3 *pxPosition, const int *piModule);
    // Forwards to the handler.
    static void CullingListModuleCallback(const unsigned int uModule) { s_xHandler.CullingListModuleCallback(uModule); }
    static void VariableLengthCullingListCallback(const unsigned int uModule)
    {
        s_xHandler.VariableLengthCullingListCallback(uModule);
    }

    static Asura_Module_Handler s_xHandler;
    static bool UseModLinks;
};

#endif
