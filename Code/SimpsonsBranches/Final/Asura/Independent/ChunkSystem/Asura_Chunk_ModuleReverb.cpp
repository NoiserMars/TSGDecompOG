// The module reverb chunk: the default reverb and each module's reverb.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Chunk_ModuleReverb.h"
#include "Asura_FileAccess.h"
#include "Asura_ModuleReverb_System.h"
#include "Asura_Module_System.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

bool Asura_Chunk_ModuleReverb::Process(int iFileHandle) const
{
    Asura_ModuleReverb_System::s_xHandler.m_xDefaultReverb.m_iReverbType = m_iDefaultReverb;
    if (m_iNumberOfModules) {
        Asura_ModuleIndex_Conversion::CheckNumberOfModules(m_iNumberOfModules,
                                                           Asura_Module_System::s_xHandler.NumberOfModules);
        Asura_ModuleReverb_System::s_xHandler.AllocateModuleData(Asura_Module_System::s_xHandler.NumberOfModules);
        for (int i = 0; i < m_iNumberOfModules; i++) {
            int iReverbType;
            Asura_FileAccess::ReadData(iFileHandle, &iReverbType, 4, false);
            int iModuleIndex = Asura_ModuleIndex_Conversion::ConvertIndex(i);
            if (iModuleIndex >= 0)
                Asura_ModuleReverb_System::s_xHandler.SetModuleReverbType(iModuleIndex, iReverbType);
        }
    }
    Asura_ModuleIndex_Conversion::ClearArray();
    return true;
}
