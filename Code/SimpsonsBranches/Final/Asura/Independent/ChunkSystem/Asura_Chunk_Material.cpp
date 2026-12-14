// Material chunk: every material with its textures. Version 1 adds project flags, 2 a second texture layer, 3 normal
// maps, 4 the animation hash, 5 specular maps. Material names chunk is refused.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Chunk_Material.h"
#include "Asura_FileAccess.h"
#include "Asura_ChunkLoading_System.h"
#include "Asura_Texture_Management.h"
#include "Asura_Material.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

bool Asura_Chunk_Material::Process(int iFileHandle) const
{
    Asura_Material_System::NewConversionList(m_iNumberOfMaterials);
    for (int i = 0; i < m_iNumberOfMaterials; i++) {
        int iNumTextures;
        Asura_Material *pxMaterial;
        int iMaterialIndex;
        iMaterialIndex = Asura_Material_System::CreateMaterial(i);
        if (iMaterialIndex == -1)
            return false;
        pxMaterial = Asura_Material_System::GetMaterial(iMaterialIndex);
        iNumTextures = (Version >= 2) ? 2 : 1;
        for (int iTexture = 0; iTexture < iNumTextures; iTexture++) {
            Asura_FileAccess::ReadData(iFileHandle, &pxMaterial->m_iTextureID[iTexture], 4, false);
            if (Version >= 3)
                Asura_FileAccess::ReadData(iFileHandle, &pxMaterial->m_iNormalMapID[iTexture], 4, false);
            if (Version >= 5)
                Asura_FileAccess::ReadData(iFileHandle, &pxMaterial->m_iSpecularMapID[iTexture], 4, false);
        }
        Asura_FileAccess::ReadData(iFileHandle, &pxMaterial->m_uMaterialFlags, 4, false);
        if (Version < 1)
            pxMaterial->m_uProjectFlags = 0;
        else
            Asura_FileAccess::ReadData(iFileHandle, &pxMaterial->m_uProjectFlags, 4, false);
        if (Version < 4)
            pxMaterial->m_uAnimHash = 0;
        else
            Asura_FileAccess::ReadData(iFileHandle, &pxMaterial->m_uAnimHash, 4, false);
        for (int j = 0; j < 2; j++) {
            if (pxMaterial->m_iTextureID[j] != -1)
                pxMaterial->m_iTextureID[j] = Asura_Texture_Management::ConvertIndex(pxMaterial->m_iTextureID[j]);
            if (pxMaterial->m_iNormalMapID[j] != -1)
                pxMaterial->m_iNormalMapID[j] = Asura_Texture_Management::ConvertIndex(pxMaterial->m_iNormalMapID[j]);
            if (pxMaterial->m_iSpecularMapID[j] != -1)
                pxMaterial->m_iSpecularMapID[j] =
                    Asura_Texture_Management::ConvertIndex(pxMaterial->m_iSpecularMapID[j]);
        }
        Asura_ChunkLoading_System::YieldBackgroundProcessing();
    }
    return true;
}

bool Asura_Chunk_MaterialNames::Process(int iFileHandle) const
{
    return false;
}
