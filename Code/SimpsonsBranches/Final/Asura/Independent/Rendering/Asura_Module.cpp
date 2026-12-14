// Environment module handler. One render bit and one linked-in bit per camera for every environment module. Update
// follows the module links from the camera's module (or from the module tree around a position);
// CullRenderListForCurCam clears the render bits of linked-in modules outside the camera frustum; the culling lists
// collect the modules a bounding box touches.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Module.h"
#include "Asura_Environment_System.h"
#include "Asura_CollisionMesh.h"
#include "Asura_LBAABB_Tree.h"
#include "Asura_Bounding_Box.h"
#include "Asura_ResourceAllocator.h"
#include "Asura_Camera.h"
#include "Asura_Render.h"
#include "Asura_Maths.h"

static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

bool ForceRedrawAll;

Asura_Module_Handler *Asura_Module_Handler::s_pxCallbackHandler;
int Asura_Module_Handler::s_iLastModuleIndex = -1;
Asura_Module_Handler::ModuleTestCallbackFunction *Asura_Module_Handler::s_pModuleTestCallbackFunction;
Asura_Bounding_Box Asura_Module_Handler::s_xModuleTestBB;
unsigned short Asura_Module_Handler::s_ausModuleList[4];
unsigned short Asura_Module_Handler::s_usNumModulesInList;
unsigned short Asura_Module_Handler::s_ausVariableLengthModuleList[16];
unsigned short Asura_Module_Handler::s_usNumModulesInVariableList;
unsigned short Asura_Module_Handler::s_usMaxNumModulesInVariableList;
int Asura_Module_Handler::s_iVisibleModule = -1;
bool Asura_Module_Handler::s_bInNonExteriorModule;
Asura_Module_Handler::RenderFunction *Asura_Module_Handler::s_pfnRenderFunction;

inline void Asura_LBAABB_Tree::DeleteNodes()
{
    if (m_pxNodes)
    {
        delete[] m_pxNodes;
        m_pxNodes = 0;
    }
    m_pxNodes = 0;
}

static inline bool IntersectsDisplaced(const Asura_Bounding_Box &xBox, const Asura_Bounding_Box &xOther,
                                       const Asura_Vector_3 &xOffset)
{
    if (xBox.MaxX >= xOther.MinX + xOffset.x && xBox.MinX <= xOther.MaxX + xOffset.x &&
        xBox.MaxY >= xOther.MinY + xOffset.y && xBox.MinY <= xOther.MaxY + xOffset.y &&
        xBox.MaxZ >= xOther.MinZ + xOffset.z && xBox.MinZ <= xOther.MaxZ + xOffset.z)
    {
        return true;
    }
    return false;
}

inline Asura_Module_Handler::Asura_Module_Handler()
    : ModuleStorage(0), m_pxLBAABBModuleTree(0), m_puModuleTreeLBAABBConversionArray(0), NumberOfModules(0), RenderList(0),
      LinkedInList(0), ModuleStorageAllocated(false), ModuleLinkingLoaded(false), m_bInitialised(false), m_bUseModLinks(true),
      m_bUseFrustumCulling(true), m_bUseCameraPositionOverride(false), m_xCameraPositionOverride(Asura_Maths::ZeroVector3),
      m_pxEnv(0)
{
}

inline bool Asura_Module_Handler::IsModuleInFrustum(int iModule) const
{
    return Asura_Camera::IsSphereInFrustum(ModuleStorage[iModule].Centre, ModuleStorage[iModule].m_pxCollisionMesh->m_fBoundingRadius);
}

inline bool Asura_Module_Handler::IsModuleVisible(int iModule) const
{
    return IsModuleVisible(iModule, Asura_Camera::s_ucCameraIndexBitFlag);
}

inline void Asura_Module_Handler::ClearRenderAndLinkedInListsForCurCam()
{
    if (NumberOfModules && RenderList && LinkedInList)
    {
        int i;
        int iMask = ~Asura_Camera::s_ucCameraIndexBitFlag;
        int iNumberOfModules = GetNumberOfModules();
        for (i = 0; i < iNumberOfModules; i++)
        {
            RenderList[i] &= iMask;
            LinkedInList[i] &= iMask;
        }
    }
}

inline void Asura_Module_Handler::AddAllModulesWithoutModLinkingToRenderListForCurCam()
{
    for (int i = 0; i < NumberOfModules; i++)
    {
        RenderList[i] |= Asura_Camera::s_ucCameraIndexBitFlag;
    }
}

inline void Asura_Module_Handler::AddAllModulesToRenderListForCurCam()
{
    if (NumberOfModules && RenderList && LinkedInList)
    {
        int i;
        unsigned int uCurCamBitFlag = Asura_Camera::s_ucCameraIndexBitFlag;
        for (i = 0; i < NumberOfModules; i++)
        {
            RenderList[i] |= uCurCamBitFlag;
        }
    }
}

inline void Asura_Module_Handler::InitTreeForSingleModule(int iModule)
{
    Asura_Module &xModule = ModuleStorage[iModule];
    Asura_Vector_3 xCentre = xModule.m_pxCollisionMesh->GetBoundingBox().CalculateCentre();
    xModule.Centre = xCentre + xModule.Position;
}

inline void Asura_Module_Handler::InitAllModuleTrees()
{
    for (int i = 0; i < NumberOfModules; i++)
    {
        InitTreeForSingleModule(i);
    }
}

Asura_Module_Handler::~Asura_Module_Handler()
{
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_MODULE);
    if (RenderList)
    {
        delete[] RenderList;
        RenderList = 0;
    }
    if (LinkedInList)
    {
        delete[] LinkedInList;
        LinkedInList = 0;
    }
    Asura_LBAABB_Tree *pxTree = m_pxLBAABBModuleTree;
    if (pxTree)
    {
        Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_MODULE);
        pxTree->DeleteNodes();
        Asura_ResourceAllocator::PopResource();
        delete m_pxLBAABBModuleTree;
    }
    if (m_puModuleTreeLBAABBConversionArray)
    {
        delete[] m_puModuleTreeLBAABBConversionArray;
        m_puModuleTreeLBAABBConversionArray = 0;
    }
    Platform_Shutdown();
    if (ModuleStorageAllocated && ModuleStorage)
    {
        delete[] ModuleStorage;
        ModuleStorage = 0;
    }
    Asura_ResourceAllocator::PopResource();
}

void Asura_Module_Handler::AllocateModuleStorage(Asura_Environment &xEnvironment)
{
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_MODULE);
    if (!ModuleStorageAllocated)
    {
        NumberOfModules = xEnvironment.NumberOfModules;
        ModuleStorageAllocated = true;
        if (!NumberOfModules)
        {
            ModuleStorage = 0;
        }
        else
        {
            ModuleStorage = new Asura_Module[NumberOfModules];
        }
    }
    Asura_ResourceAllocator::PopResource();
}

void Asura_Module_Handler::PreLoad()
{
    if (m_bInitialised)
    {
        return;
    }

    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_MODULE);
    m_bInitialised = true;
    ModuleLinkingLoaded = false;
    m_pxEnv = Asura_Environment_System::s_pxCurrentEnvironment;
    AllocateModuleStorage(*m_pxEnv);

    if (!NumberOfModules)
    {
        RenderList = 0;
    }
    else
    {
        RenderList = new unsigned char[NumberOfModules];
    }
    if (!NumberOfModules)
    {
        LinkedInList = 0;
    }
    else
    {
        LinkedInList = new unsigned char[NumberOfModules];
    }

    for (int i = 0; i < NumberOfModules; i++)
    {
        RenderList[i] = 0;
        LinkedInList[i] = 0;
    }

    for (int iModule = 0; iModule < NumberOfModules; iModule++)
    {
        Asura_Module &xModule = ModuleStorage[iModule];
        if (xModule.VisibleModules)
        {
            delete[] xModule.VisibleModules;
            xModule.VisibleModules = 0;
        }
        xModule.NumberOfVisibleModules = 0;
        xModule.VisibleModulesArraySize = 0;
    }

    InitAllModuleTrees();

    ForceRedrawAll = false;
    s_usNumModulesInList = 0;
    Platform_Initialise();
    Asura_ResourceAllocator::PopResource();
}

void Asura_Module_Handler::Reset()
{
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_MODULE);
    m_pxEnv = 0;
    if (RenderList)
    {
        delete[] RenderList;
        RenderList = 0;
    }
    if (LinkedInList)
    {
        delete[] LinkedInList;
        LinkedInList = 0;
    }
    Asura_LBAABB_Tree *pxTree = m_pxLBAABBModuleTree;
    if (pxTree)
    {
        Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_MODULE);
        pxTree->DeleteNodes();
        Asura_ResourceAllocator::PopResource();
        delete m_pxLBAABBModuleTree;
        m_pxLBAABBModuleTree = 0;
    }
    if (m_puModuleTreeLBAABBConversionArray)
    {
        delete[] m_puModuleTreeLBAABBConversionArray;
        m_puModuleTreeLBAABBConversionArray = 0;
    }
    Platform_Shutdown();
    if (ModuleStorageAllocated && ModuleStorage)
    {
        delete[] ModuleStorage;
        ModuleStorage = 0;
    }
    NumberOfModules = 0;
    ModuleStorageAllocated = false;
    ModuleLinkingLoaded = false;
    m_bInitialised = false;
    Asura_ResourceAllocator::PopResource();
}

Asura_LBAABB_Tree *Asura_Module_Handler::CreateLBAABBModuleTree()
{
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_MODULE);
    delete m_pxLBAABBModuleTree;
    m_pxLBAABBModuleTree = new Asura_LBAABB_Tree;
    Asura_ResourceAllocator::PopResource();
    return m_pxLBAABBModuleTree;
}

unsigned int *Asura_Module_Handler::CreateModuleTreeLBAABBConversionArray(const unsigned int uNumNodes)
{
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_MODULE);
    if (m_puModuleTreeLBAABBConversionArray)
    {
        delete[] m_puModuleTreeLBAABBConversionArray;
        m_puModuleTreeLBAABBConversionArray = 0;
    }
    if (!uNumNodes)
    {
        m_puModuleTreeLBAABBConversionArray = 0;
    }
    else
    {
        m_puModuleTreeLBAABBConversionArray = new unsigned int[uNumNodes];
    }
    Asura_ResourceAllocator::PopResource();
    return m_puModuleTreeLBAABBConversionArray;
}

static bool g_bFirstRenderListModuleFound;
static bool g_bUpdateLinkedModules_InNonExteriorModule;

void Asura_Module_Handler::AddLinksFromModule(const unsigned int uModule)
{
    unsigned int uCamBitFlag = Asura_Camera::s_ucCameraIndexBitFlag;
    if (m_pxEnv->Modules[uModule].m_uModuleFlags & 2)
    {
        return;
    }

    bool bNonExteriorModule = !(m_pxEnv->Modules[uModule].m_uModuleFlags & 4);
    if (bNonExteriorModule != g_bUpdateLinkedModules_InNonExteriorModule)
    {
        if (bNonExteriorModule)
        {
            g_bUpdateLinkedModules_InNonExteriorModule = true;
            Asura_Module_System::s_xHandler.ClearRenderAndLinkedInListsForCurCam();
        }
        else
        {
            return;
        }
    }
    else if (g_bFirstRenderListModuleFound)
    {
        Asura_Module_System::s_xHandler.ClearRenderAndLinkedInListsForCurCam();
    }
    g_bFirstRenderListModuleFound = false;

    if (!(RenderList[uModule] & uCamBitFlag))
    {
        RenderList[uModule] |= uCamBitFlag;
    }
    LinkedInList[uModule] |= uCamBitFlag;
    m_pxEnv->m_uReqdRegionsThisFrame |= m_pxEnv->Modules[uModule].m_uReqdRegions;

    const Asura_Module &xModule = ModuleStorage[uModule];
    int *piVisModules = xModule.VisibleModules;
    for (int i = xModule.NumberOfVisibleModules; i != 0; i--)
    {
        int iOtherModuleIdx = *piVisModules++;
        if (iOtherModuleIdx < NumberOfModules)
        {
            if (!(RenderList[iOtherModuleIdx] & uCamBitFlag))
            {
                RenderList[iOtherModuleIdx] |= uCamBitFlag;
                m_pxEnv->m_uVisRegionsThisFrame |= 1 << m_pxEnv->Modules[iOtherModuleIdx].m_uRegion;
            }
            LinkedInList[iOtherModuleIdx] |= uCamBitFlag;
        }
    }
}

void Asura_Module_Handler::Update(const Asura_Vector_3 *pxPosition, const int *piModule)
{
    unsigned int uCurCamBitFlag = Asura_Camera::s_ucCameraIndexBitFlag;
    if (!NumberOfModules || !RenderList || !LinkedInList)
    {
        return;
    }
    {
        if (m_bUseModLinks)
        {
            if (!pxPosition)
            {
                pxPosition = &Asura_Camera::GetPosition();
            }
            if (piModule)
            {
                Asura_Module_System::s_xHandler.ClearRenderAndLinkedInListsForCurCam();
                AddLinksFromModule(*piModule);
            }
            else
            {
                Asura_Bounding_Box viewBoundingBox;
                viewBoundingBox.Reset();
                viewBoundingBox.Set(*pxPosition);
                if (m_pxLBAABBModuleTree)
                {
                    TestModuleTree(viewBoundingBox, BuildRenderListInternalCallback);
                }
            }
        }
        else
        {
            for (int i = 0; i < NumberOfModules; i++)
            {
                RenderList[i] |= uCurCamBitFlag;
            }
        }
    }
}

void Asura_Module_Handler::CullRenderListForCurCam()
{
    if (!NumberOfModules || !RenderList || !LinkedInList)
    {
        return;
    }

    unsigned int uCurCamBitFlag = Asura_Camera::s_ucCameraIndexBitFlag;
    Asura_Vector_3 xOldCameraPos = Asura_Camera::GetPosition();
    if (m_bUseCameraPositionOverride)
    {
        Asura_Camera::SetPosition(m_xCameraPositionOverride);
    }

    for (int i = 0; i < NumberOfModules; i++)
    {
        if (uCurCamBitFlag & LinkedInList[i])
        {
            bool bVisible;
            if (m_bUseFrustumCulling)
            {
                bVisible = IsModuleInFrustum(i);
            }
            else
            {
                bVisible = true;
            }
            if (bVisible)
            {
                RenderList[i] |= uCurCamBitFlag;
            }
            else
            {
                RenderList[i] &= ~uCurCamBitFlag;
            }
        }
    }

    Asura_Camera::SetPosition(xOldCameraPos);
}

void Asura_Module_Handler::TestModuleTree(const Asura_Bounding_Box &xBB, void (*pfnOutputCallback)(unsigned int))
{
    Asura_Module_Handler *pxOldHandler = s_pxCallbackHandler;
    s_pxCallbackHandler = this;
    s_xModuleTestBB = xBB;
    s_pModuleTestCallbackFunction = pfnOutputCallback;
    if (m_pxLBAABBModuleTree)
    {
        m_pxLBAABBModuleTree->TestTreeWithBB(xBB, ModuleTestInternalCallback, 0);
    }
    s_pxCallbackHandler = pxOldHandler;
}

inline void Asura_Module_Handler::ModuleTestCallback(const unsigned int uIndex)
{
    unsigned int uModule = m_puModuleTreeLBAABBConversionArray[uIndex];
    if (IntersectsDisplaced(s_xModuleTestBB, ModuleStorage[uModule].m_pxCollisionMesh->GetBoundingBox(),
                            ModuleStorage[uModule].Position))
    {
        s_pModuleTestCallbackFunction(uModule);
    }
}

void Asura_Module_Handler::CullingListModuleCallback(unsigned int uModule)
{
    if (!m_bInitialised)
    {
        return;
    }
    unsigned int uFlags = m_pxEnv->Modules[uModule].m_uModuleFlags;
    if (uFlags & 2)
    {
        return;
    }

    if (s_usNumModulesInList)
    {
        bool bExterior = (uFlags >> 2) & 1;
        bool bFirstExterior = s_ausModuleList[0] != 0xFFFF && (m_pxEnv->Modules[s_ausModuleList[0]].m_uModuleFlags & 4);
        if (bExterior != bFirstExterior)
        {
            if (bExterior)
            {
                return;
            }
            s_usNumModulesInList = 0;
        }
    }

    if (s_usNumModulesInList == 4)
    {
        s_ausModuleList[0] = 0xFFFF;
        return;
    }
    s_ausModuleList[s_usNumModulesInList++] = uModule;
}

void Asura_Module_Handler::FillModuleList(unsigned short *pusList)
{
    for (int i = 0; i < s_usNumModulesInList; i++)
    {
        pusList[i] = s_ausModuleList[i];
    }
    if (s_usNumModulesInList < 4)
    {
        pusList[s_usNumModulesInList] = 0xFFFF;
    }
    s_usNumModulesInList = 0;
}

void Asura_Module_Handler::SetLengthOfVariableLengthCullingList(const unsigned short usLength)
{
    s_usMaxNumModulesInVariableList = usLength > 16 ? 16 : usLength;
}

void Asura_Module_Handler::VariableLengthCullingListCallback(unsigned int uModule)
{
    if (!m_bInitialised)
    {
        return;
    }
    unsigned int uFlags = m_pxEnv->Modules[uModule].m_uModuleFlags;
    if (uFlags & 2)
    {
        return;
    }

    if (s_usNumModulesInVariableList)
    {
        bool bExterior = (uFlags >> 2) & 1;
        bool bFirstExterior = false;
        if (s_ausVariableLengthModuleList[0] != 0xFFFF &&
            (m_pxEnv->Modules[s_ausVariableLengthModuleList[0]].m_uModuleFlags & 4))
        {
            bFirstExterior = true;
        }
        if (bExterior != bFirstExterior)
        {
            if (bExterior)
            {
                return;
            }
            s_usNumModulesInVariableList = 0;
        }
    }

    if (s_usNumModulesInVariableList == s_usMaxNumModulesInVariableList)
    {
        s_ausVariableLengthModuleList[0] = 0xFFFF;
        return;
    }
    s_ausVariableLengthModuleList[s_usNumModulesInVariableList++] = uModule;
}

bool Asura_Module_Handler::FillVariableLengthModuleList(unsigned short *pusList)
{
    bool bOK = true;
    if (s_ausVariableLengthModuleList[0] == 0xFFFF && s_usNumModulesInVariableList)
    {
        bOK = false;
    }
    for (int i = 0; i < s_usNumModulesInVariableList; i++)
    {
        pusList[i] = s_ausVariableLengthModuleList[i];
    }
    if (s_usNumModulesInVariableList < 16)
    {
        pusList[s_usNumModulesInVariableList] = 0xFFFF;
    }
    s_usNumModulesInVariableList = 0;
    return bOK;
}

bool Asura_Module_Handler::DoesBBIntersectVisibleModule(const Asura_Bounding_Box &xBox, int *piLastKnownModule)
{
    if (piLastKnownModule)
    {
        int iLastKnownModule = *piLastKnownModule;
        if (iLastKnownModule > -1 && iLastKnownModule < NumberOfModules &&
            !(m_pxEnv->Modules[iLastKnownModule].m_uModuleFlags & 4) && IsModuleVisible(iLastKnownModule) &&
            IntersectsDisplaced(xBox, ModuleStorage[iLastKnownModule].m_pxCollisionMesh->GetBoundingBox(),
                                ModuleStorage[iLastKnownModule].Position))
        {
            return true;
        }
    }

    s_iVisibleModule = -1;
    s_bInNonExteriorModule = false;
    TestModuleTree(xBox, CullingTestModuleInternalCallback);
    if (piLastKnownModule)
    {
        *piLastKnownModule = s_iVisibleModule;
    }
    return s_iVisibleModule != -1;
}

inline void Asura_Module_Handler::CullingTestModuleCallback(const unsigned int uModule)
{
    if (!m_bInitialised)
    {
        return;
    }
    unsigned int uFlags = m_pxEnv->Modules[uModule].m_uModuleFlags;
    if (uFlags & 2)
    {
        return;
    }

    bool bExterior = (uFlags & 4) != 0;
    if (!bExterior && !s_bInNonExteriorModule)
    {
        s_bInNonExteriorModule = true;
        s_iVisibleModule = -1;
    }
    if (bExterior && s_bInNonExteriorModule)
    {
        return;
    }
    if (IsModuleVisible(uModule))
    {
        s_iVisibleModule = uModule;
    }
}

int Asura_Module_Handler::GetModuleIndexFromPosition(const Asura_Vector_3 &position, int last_known_module_id,
                                                      const bool bCheckScenery)
{
    if (last_known_module_id >= 0 && last_known_module_id < NumberOfModules &&
        !(m_pxEnv->Modules[last_known_module_id].m_uModuleFlags & 4))
    {
        Asura_Vector_3 local_position = position - ModuleStorage[last_known_module_id].Position;
        Asura_CollisionMesh *pxMesh = ModuleStorage[last_known_module_id].m_pxCollisionMesh;
        if (pxMesh && pxMesh->GetBoundingBox().Contains(local_position))
        {
            return last_known_module_id;
        }
    }

    s_iLastModuleIndex = -1;
    if (HasLBAABBModuleTree())
    {
        Asura_Bounding_Box xBB;
        xBB.Reset();
        xBB.Set(position);
        if (bCheckScenery)
        {
            TestModuleTree(xBB, ModuleIndexIncludingSceneryFromPositionInternalCallback);
        }
        else
        {
            TestModuleTree(xBB, ModuleIndexFromPositionInternalCallback);
        }
    }
    return s_iLastModuleIndex;
}

inline void Asura_Module_Handler::ModuleIndexIncludingSceneryFromPositionCallback(const unsigned int uModule)
{
    if (!IsExteriorModule(uModule) || s_iLastModuleIndex == -1)
    {
        s_iLastModuleIndex = uModule;
    }
}

inline void Asura_Module_Handler::ModuleIndexFromPositionCallback(const unsigned int uModule)
{
    const Asura_Environment *pxEnv = m_pxEnv;
    if (!pxEnv)
    {
        return;
    }
    unsigned int uFlags = pxEnv->Modules[uModule].m_uModuleFlags;
    if (uFlags & 2)
    {
        return;
    }
    bool bExterior = false;
    if (pxEnv && (uFlags & 4))
    {
        bExterior = true;
    }
    if (!bExterior || s_iLastModuleIndex == -1)
    {
        s_iLastModuleIndex = uModule;
    }
}

const Asura_Module *Asura_Module_Handler::GetModuleData(int iModule) const
{
    return &ModuleStorage[iModule];
}

bool Asura_Module_Handler::IsExteriorModule(unsigned int uModule) const
{
    bool bExterior = false;
    if (m_pxEnv && (m_pxEnv->Modules[uModule].m_uModuleFlags & 4))
    {
        bExterior = true;
    }
    return bExterior;
}

bool Asura_Module_System::UseModLinks = true;
Asura_Module_Handler Asura_Module_System::s_xHandler;

void Asura_Module_System::Initialise()
{
}

void Asura_Module_System::Shutdown()
{
    s_xHandler.Reset();
}

void Asura_Module_System::Reset()
{
    s_xHandler.Reset();
}

void Asura_Module_System::Render()
{
    if (Asura_Render::s_abSystemEnabled[ASURA_RENDER_SYSTEM_ENV])
    {
        if (Asura_Module_Handler::s_pfnRenderFunction)
        {
            Asura_Module_Handler::s_pfnRenderFunction(&s_xHandler);
        }
        else
        {
            s_xHandler.Platform_BeginRender();
            s_xHandler.Platform_Render();
            s_xHandler.Platform_EndRender();
        }
    }
}

void Asura_Module_System::Update(const Asura_Vector_3 *pxPosition, const int *piModule)
{
    g_bFirstRenderListModuleFound = true;
    g_bUpdateLinkedModules_InNonExteriorModule = false;
    if (UseModLinks)
    {
        s_xHandler.Update(pxPosition, piModule);
    }
    else
    {
        s_xHandler.AddAllModulesToRenderListForCurCam();
    }
    s_xHandler.CullRenderListForCurCam();
}

Asura_Module::Asura_Module()
{
    VisibleModules = 0;
    VisibleModulesArraySize = 0;
    NumberOfVisibleModules = 0;
    m_pxCollisionMesh = 0;
}

Asura_Module::~Asura_Module()
{
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_MODULE);
    if (VisibleModules)
    {
        delete[] VisibleModules;
        VisibleModules = 0;
    }
    delete m_pxCollisionMesh;
    Asura_ResourceAllocator::PopResource();
}
