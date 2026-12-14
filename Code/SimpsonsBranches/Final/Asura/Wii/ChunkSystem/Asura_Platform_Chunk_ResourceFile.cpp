// Wii resource-file chunk loader. Subtypes: 0 environment, 1 nothing, 2 hierarchy, 3 smooth skin,
// 4 alpha mapping, 5 streamed sounds; anything else is skipped.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Chunk_ResourceFile.h"
#include "Asura_GX_Environment.h"
#include "Asura_GX_HierarchyRenderer.h"
#include "Asura_GX_SmoothSkinRenderer.h"
#include "Asura_GX_Texture_Management.h"
#include "Asura_FileAccess.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

bool Asura_Chunk_ResourceFile::Platform_Process(int iFileHandle, const char *pcBuffer)
{
    bool bSuccess;
    switch (SubType) {
    case 0:
        bSuccess = Asura_GX_Environment::Initialise(iFileHandle);
        break;
    case 1:
        bSuccess = false;
        break;
    case 2:
        bSuccess = Asura_GX_HierarchyRenderer::AddHierarchy(iFileHandle, Version);
        break;
    case 3:
        bSuccess = Asura_GX_SmoothSkinRenderer::AddSmoothSkin(iFileHandle, Version, Flags);
        break;
    case 4:
        bSuccess = Asura_GX_Texture_Management::InitialiseAlphaMapping(iFileHandle);
        break;
    case 5:
        bSuccess = static_cast<Asura_Chunk_ResourceFile_Wii_StreamedSounds *>(this)->Process(iFileHandle);
        break;
    default:
        bSuccess = false;
        Asura_FileAccess::SkipData(iFileHandle, FileSize);
        break;
    }
    return bSuccess;
}
