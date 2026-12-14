// Module reverb. Each module may carry a reverb type (-1: none). A position gets its module's reverb, or the default
// if the module has none, the module data doesn't match the loaded environment, or the module is unknown.
// Releasing the data (dtor, Shutdown, Reset, reallocation) is one inline sequence.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ModuleReverb_System.h"
#include "Asura_Module_System.h"
#include "Asura_ResourceAllocator.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_ModuleReverb_Handler Asura_ModuleReverb_System::s_xHandler;

Asura_ModuleReverb_Handler::~Asura_ModuleReverb_Handler()
{
    ClearModuleData();
}

void Asura_ModuleReverb_Handler::AllocateModuleData(int iNumberOfModules)
{
    if (m_pxModuleReverbArray)
        ClearModuleData();
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_MODULE_REVERB);
    if (!iNumberOfModules)
        m_pxModuleReverbArray = 0;
    else
        m_pxModuleReverbArray = new Asura_ModuleReverb[iNumberOfModules];
    Asura_ResourceAllocator::PopResource();
    if (m_pxModuleReverbArray) {
        m_iNumberOfModules = iNumberOfModules;
        for (int i = 0; i < m_iNumberOfModules; i++)
            m_pxModuleReverbArray[i].m_iReverbType = -1;
    }
}

void Asura_ModuleReverb_Handler::SetModuleReverbType(int iModule, int iReverbType)
{
    if (m_pxModuleReverbArray && iModule >= 0 && iModule < m_iNumberOfModules)
        m_pxModuleReverbArray[iModule].m_iReverbType = iReverbType;
}

void Asura_ModuleReverb_System::Initialise()
{
}

void Asura_ModuleReverb_System::Shutdown()
{
    s_xHandler.ClearModuleData();
}

void Asura_ModuleReverb_System::Reset()
{
    s_xHandler.ClearModuleData();
}

Asura_ModuleReverb *Asura_ModuleReverb_System::GetReverbSettings(const Asura_Vector_3 *pxPosition)
{
    Asura_ModuleReverb *pxReverb;
    if (!pxPosition) {
        pxReverb = 0;
    } else {
        pxReverb = &s_xHandler.m_xDefaultReverb;
        if (s_xHandler.m_pxModuleReverbArray &&
            s_xHandler.m_iNumberOfModules == Asura_Module_System::s_xHandler.NumberOfModules) {
            int iModule = Asura_Module_System::s_xHandler.GetModuleIndexFromPosition(*pxPosition, -1, false);
            if (iModule >= 0 && iModule < s_xHandler.m_iNumberOfModules &&
                s_xHandler.m_pxModuleReverbArray[iModule].m_iReverbType != -1) {
                pxReverb = s_xHandler.m_pxModuleReverbArray;
                pxReverb += iModule;
            }
        }
    }
    return pxReverb;
}
