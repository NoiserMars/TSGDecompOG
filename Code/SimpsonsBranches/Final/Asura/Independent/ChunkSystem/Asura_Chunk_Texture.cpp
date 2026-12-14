// Texture chunks: the level's texture names and flags. Before version 3 each texture also gets a material; version 0
// flag words carry material flags (mask 0x5E87) that move to the material.
// NOTE: the range test is written 0 <= newIndex, as the original evaluates it.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Chunk_Texture.h"
#include "Asura_FileAccess.h"
#include "Asura_ChunkLoading_System.h"
#include "Asura_Texture_Management.h"
#include "Asura_Material.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

bool Asura_Chunk_TextureNames::Process(int fileHandle) const
{
    Asura_Texture_Management::NewConversionList(NumberOfTextures);
    if (Version < 3)
        Asura_Material_System::NewConversionList(NumberOfTextures);
    for (int i = 0; i < NumberOfTextures; i++) {
        int iTextureID;
        const char *szTextureName;
        szTextureName = Asura_FileAccess::ReadString(fileHandle, 0, 0);
        iTextureID = Asura_Texture_Management::AddTexture(szTextureName, i);
        if (Version < 3) {
            int iMaterialID = Asura_Material_System::CreateMaterial(i);
            if (iMaterialID != -1) {
                Asura_Material *pxMaterial = Asura_Material_System::GetMaterial(iMaterialID);
                pxMaterial->m_iTextureID[0] = iTextureID;
            }
        }
        Asura_ChunkLoading_System::YieldBackgroundProcessing();
    }
    return true;
}

bool Asura_Chunk_TextureFlags::Process(int fileHandle) const
{
    for (int i = 0; i < NumberOfTextures; i++) {
        unsigned int flags;
        Asura_FileAccess::ReadData(fileHandle, &flags, 4, false);
        if (flags) {
            int newIndex;
            if (Version == 0) {
                Asura_Material *pxMaterial;
                int iMaterialID;
                iMaterialID = Asura_Material_System::ConvertIndex(i);
                pxMaterial = Asura_Material_System::GetMaterial(iMaterialID);
                if (pxMaterial)
                    pxMaterial->m_uMaterialFlags |= flags & 0x5e87;
                flags &= ~0x5e87;
            }
            newIndex = Asura_Texture_Management::ConvertIndex(i);
            unsigned int uOldFlags;
            if (newIndex == -1)
                uOldFlags = 0;
            else
                uOldFlags = Asura_Texture_Management::TextureFlags[newIndex];
            flags |= uOldFlags;
            if (0 <= newIndex && newIndex < 350)
                Asura_Texture_Management::TextureFlags[newIndex] = flags;
        }
    }
    return true;
}
