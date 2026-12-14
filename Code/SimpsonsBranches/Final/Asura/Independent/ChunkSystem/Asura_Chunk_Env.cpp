// Environment module list chunk. One environment per level; each module record has the module's position, region
// words and an optional collision mesh, read through a temporary buffer.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Chunk_Env.h"
#include "Asura_FileAccess.h"
#include "Asura_ChunkLoading_System.h"
#include "Asura_ResourceAllocator.h"
#include "Asura_Environment_System.h"
#include "Asura_Module_System.h"
#include "Asura_CollisionMesh.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Allocates the environment's modules, marks the environment valid.
static inline void AllocateModules(Asura_Environment *pxEnvironment, int iNumberOfModules)
{
    pxEnvironment->Valid = true;
    pxEnvironment->Modules = new Asura_Environment_Module[iNumberOfModules];
    pxEnvironment->NumberOfModules = iNumberOfModules;
}

bool Asura_Chunk_Environment_ModuleList::Process(int fileHandle)
{
    const char *envname = Asura_FileAccess::ReadString(fileHandle, 0, 0);
    Asura_Module_Handler &xModuleHandler = Asura_Module_System::s_xHandler;
    if (Asura_Environment_System::s_xEnvironmentTree.m_iNumberOfNodes)
        return false;
    Asura_Environment *pxEnvironment = Asura_Environment_System::CreateEnvironment(envname);
    if (!pxEnvironment)
        return false;
    Asura_Environment_System::s_pxCurrentEnvironment = pxEnvironment;
    AllocateModules(pxEnvironment, NumberOfModules);
    xModuleHandler.AllocateModuleStorage(*pxEnvironment);
    Asura_Environment_Module *dest = pxEnvironment->Modules;
    for (int iModule = 0; iModule < NumberOfModules; iModule++) {
        Asura_FileAccess::ReadString(fileHandle, 0, 0);
        Asura_Module &xDestModule = xModuleHandler.ModuleStorage[iModule];
        Asura_FileAccess::ReadData(fileHandle, &xDestModule.Position, 12, false);
        Asura_FileAccess::ReadData(fileHandle, &dest->m_uRegion, 4, false);
        Asura_FileAccess::ReadData(fileHandle, &dest->m_uReqdRegions, 4, false);
        Asura_FileAccess::ReadData(fileHandle, &dest->m_uModuleFlags, 4, false);
        int iChunkSize = 0;
        Asura_FileAccess::ReadData(fileHandle, &iChunkSize, 4, false);
        if (iChunkSize > 0) {
            Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_TEMPORARY);
            char *acChunkBuffer;
            Asura_ResourceAllocator::AllocateMemoryBlock(acChunkBuffer, iChunkSize, 1, ASURA_ALIGN_4_BYTE);
            Asura_FileAccess::ReadData(fileHandle, acChunkBuffer, iChunkSize, false);
            const char *pcChunkBuffer = acChunkBuffer;
            xDestModule.m_pxCollisionMesh = new Asura_CollisionMesh(pcChunkBuffer);
            Asura_ResourceAllocator::DeallocateMemoryBlock(acChunkBuffer);
            Asura_ResourceAllocator::PopResource();
        }
        dest++;
        Asura_ChunkLoading_System::YieldBackgroundProcessing();
    }
    return true;
}
