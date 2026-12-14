// Wii texture loading. Loads graphics\<name>.tpl (separators turned to '/', extension forced to tpl) into MEM2; the
// palette is bound in place and turned into a GX texture object. A palette with a second descriptor carries the
// texture's alpha map. Tables hold 350 textures.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Texture_Management.h"
#include "Asura_GX_Texture_Management.h"
#include "Asura_FileAccess.h"
#include "Asura_StringView.h"
#include "Asura_Wii_MEM2.h"
#include "RVL_OS.h"
#include "RVL_DVD.h"
#include "RVL_TPL.h"
#include "MSL_string.h"

#include "Asura_String.h"   // Asura_PrintfToBfr

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Builds the file name and loads the texture unless its slot is already loaded.
void Asura_Texture_Management::Platform_LoadTexture(const Asura_String &xName, int index)
{
    static char szBuffer[256];

    if (index == -1 ? false : Loaded[index] > 0)
        return;

    Loaded[index] = s_uCurResetGroup;
    const char *szInputName = xName.Buffer;
    Asura_PrintfToBfr(szBuffer, "graphics%s%s", 255, true, szInputName[0] == '\\' ? "" : "\\", szInputName);

    char *pcExtension = strrchr(szBuffer, '.');
    int iLength = strlen(szBuffer);
    if (!pcExtension) {
        szBuffer[iLength] = '.';
        pcExtension = szBuffer + iLength;
    }
    for (int i = 0; i < 3; i++)
        pcExtension[i + 1] = "tpl"[i];
    pcExtension[4] = 0;

    for (char *pcChar = szBuffer; *pcChar; pcChar++) {
        if (*pcChar == '\\')
            *pcChar = '/';
    }

    DVDFileInfo xFileInfo;
    if (!DVDOpen(szBuffer, &xFileInfo))
        return;
    unsigned int uFileSize = xFileInfo.length;
    DVDClose(&xFileInfo);

    int iFileHandle = Asura_FileAccess::Open(szBuffer, false);
    if (iFileHandle == -1)
        return;
    Platform_LoadTextureFromResource(iFileHandle, uFileSize, index, 0);
    Asura_FileAccess::Close(iFileHandle, 0);
}

// Reads the TPL file into MEM2 and binds it in place (descriptor, header and data offsets become pointers).
void Asura_Texture_Management::Platform_LoadTextureFromResource(int fileHandle, int fileSize, int index, unsigned int uFlags)
{
    if (!fileSize)
        return;

    TPLPalette *&pTPL = Asura_GX_Texture_Management::s_apxTexturePaletteStorage[index];
    pTPL = (TPLPalette *)Asura_Wii_MEM2::Allocate((fileSize + 31) & ~31, false);
    if (!pTPL)
        return;

    Asura_FileAccess::ReadData(fileHandle, pTPL, fileSize, false);
    DCFlushRange(pTPL, fileSize);

    if (pTPL->versionNumber != 2142000)
        OSPanic("Asura_Platform_TextureManagement.cpp", 89, "invalid version number for texture palette");
    pTPL->descriptorArray = (TPLDescriptor *)((unsigned int)pTPL->descriptorArray + (unsigned int)pTPL);
    for (unsigned int i = 0; i < pTPL->numDescriptors; i++) {
        if (pTPL->descriptorArray[i].textureHeader) {
            pTPL->descriptorArray[i].textureHeader =
                (TPLHeader *)((unsigned int)pTPL->descriptorArray[i].textureHeader + (unsigned int)pTPL);
            if (!pTPL->descriptorArray[i].textureHeader->unpacked) {
                pTPL->descriptorArray[i].textureHeader->data =
                    (char *)((unsigned int)pTPL->descriptorArray[i].textureHeader->data + (unsigned int)pTPL);
                pTPL->descriptorArray[i].textureHeader->unpacked = 1;
            }
        }
        if (pTPL->descriptorArray[i].CLUTHeader) {
            pTPL->descriptorArray[i].CLUTHeader =
                (TPLClutHeader *)((unsigned int)pTPL->descriptorArray[i].CLUTHeader + (unsigned int)pTPL);
            if (!pTPL->descriptorArray[i].CLUTHeader->unpacked) {
                pTPL->descriptorArray[i].CLUTHeader->data =
                    (char *)((unsigned int)pTPL->descriptorArray[i].CLUTHeader->data + (unsigned int)pTPL);
                pTPL->descriptorArray[i].CLUTHeader->unpacked = 1;
            }
        }
    }

    _GXTexObj *&pxTexObj = Asura_GX_Texture_Management::s_apxTextureStorage[index];
    pxTexObj = new GXTexObj;
    TPLGetGXTexObjFromPalette(pTPL, pxTexObj, 0);

    Asura_GX_AlphaMap *pxAlphaMap = &Asura_GX_Texture_Management::s_axAlphaStorage[index];
    pxAlphaMap->m_iIndex = -1;
    if (pTPL->numDescriptors > 1) {
        pxAlphaMap->m_pxTextureObject = new GXTexObj;
        TPLGetGXTexObjFromPalette(pTPL, pxAlphaMap->m_pxTextureObject, 1);
    } else {
        pxAlphaMap->m_pxTextureObject = 0;
    }
}

void Asura_Texture_Management::Platform_DestroyTexture(int iTexID)
{
    _GXTexObj *&pxTexObj = Asura_GX_Texture_Management::s_apxTextureStorage[iTexID];
    Asura_GX_AlphaMap *pxAlphaMap = &Asura_GX_Texture_Management::s_axAlphaStorage[iTexID];
    TPLPalette *&pxTPL = Asura_GX_Texture_Management::s_apxTexturePaletteStorage[iTexID];
    if (pxTexObj) {
        Asura_Wii_MEM2::Free(pxTPL);
        pxTPL = 0;
        delete pxTexObj;
        pxTexObj = 0;
        if (pxAlphaMap->m_pxTextureObject) {
            delete pxAlphaMap->m_pxTextureObject;
            pxAlphaMap->m_pxTextureObject = 0;
        }
    }
    pxAlphaMap->m_iIndex = -1;
    Loaded[iTexID] = 0;
}

// DOES_NOTHING: empty on the Wii.
void Asura_Texture_Management::Platform_Reset()
{
}

void Asura_Texture_Management::Platform_Initialise()
{
    for (int i = 0; i < 350; i++) {
        Asura_GX_Texture_Management::s_apxTextureStorage[i] = 0;
        Asura_GX_Texture_Management::s_axAlphaStorage[i].m_iIndex = -1;
        Asura_GX_Texture_Management::s_axAlphaStorage[i].m_pxTextureObject = 0;
        Asura_GX_Texture_Management::s_apxTexturePaletteStorage[i] = 0;
    }
}

void Asura_Texture_Management::Platform_Shutdown()
{
    for (int index = 0; index < 350; index++) {
        if (Asura_GX_Texture_Management::s_apxTextureStorage[index]) {
            Asura_Wii_MEM2::Free(Asura_GX_Texture_Management::s_apxTexturePaletteStorage[index]);
            Asura_GX_Texture_Management::s_apxTexturePaletteStorage[index] = 0;
            delete Asura_GX_Texture_Management::s_apxTextureStorage[index];
            Asura_GX_Texture_Management::s_apxTextureStorage[index] = 0;
            if (Asura_GX_Texture_Management::s_axAlphaStorage[index].m_pxTextureObject) {
                delete Asura_GX_Texture_Management::s_axAlphaStorage[index].m_pxTextureObject;
                Asura_GX_Texture_Management::s_axAlphaStorage[index].m_pxTextureObject = 0;
            }
        }
        Asura_GX_Texture_Management::s_axAlphaStorage[index].m_iIndex = -1;
        Loaded[index] = 0;
    }
}
