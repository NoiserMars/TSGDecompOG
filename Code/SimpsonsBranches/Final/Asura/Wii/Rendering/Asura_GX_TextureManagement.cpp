// Wii GX texture tables, 350 textures each. A loaded texture may carry an alpha map: its own texture object, or a
// second loaded texture whose chosen colour channel becomes alpha through TEV swap table 1. Setting a texture loads
// both into consecutive texture maps and counts them in Asura_GX::s_cTexturesLoaded.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_GX_Texture_Management.h"
#include "RVL_TPL.h"
#include "Asura_GX.h"
#include "Asura_FileAccess.h"
#include "Asura_Texture_Management.h"
#include "Asura_Render.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

_GXTexObj *Asura_GX_Texture_Management::s_apxTextureStorage[350];
Asura_GX_AlphaMap Asura_GX_Texture_Management::s_axAlphaStorage[350];
TPLPalette *Asura_GX_Texture_Management::s_apxTexturePaletteStorage[350];

static const _GXTevColorChan g_aeColourChannels[3] = { GX_CH_BLUE, GX_CH_GREEN, GX_CH_RED };

static inline void LoadAlphaMap(int iLoadedIndex, int iTexMap)
{
    const Asura_GX_AlphaMap *pxAlphaMap = &Asura_GX_Texture_Management::s_axAlphaStorage[iLoadedIndex];
    GXSetTevSwapModeTable(GX_TEV_SWAP1, GX_CH_RED, GX_CH_RED, GX_CH_RED, GX_CH_ALPHA);
    if (pxAlphaMap->m_pxTextureObject) {
        GXLoadTexObj(pxAlphaMap->m_pxTextureObject, iTexMap);
        Asura_GX::s_cTexturesLoaded++;
    } else if (pxAlphaMap->m_iIndex != -1) {
        _GXTexObj *pxAlphaTexObj = Asura_GX_Texture_Management::s_apxTextureStorage[pxAlphaMap->m_iIndex];
        if (pxAlphaTexObj) {
            GXLoadTexObj(pxAlphaTexObj, iTexMap);
            Asura_GX::s_cTexturesLoaded++;
            GXSetTevSwapModeTable(GX_TEV_SWAP1, GX_CH_RED, GX_CH_RED, GX_CH_RED, g_aeColourChannels[pxAlphaMap->m_eChannel]);
        }
    }
}

static inline bool InitTexObjCIFromPalette(GXTexObj &xTexObj, TPLPalette *pxPalette)
{
    if (!pxPalette)
        return false;
    TPLDescriptor *pxDescriptor = TPLGet(pxPalette, 0);
    if (!pxDescriptor)
        return false;
    GXInitTexObjCI(&xTexObj, pxDescriptor->textureHeader->data, pxDescriptor->textureHeader->width, pxDescriptor->textureHeader->height, GX_TF_C8, pxDescriptor->textureHeader->wrapS, pxDescriptor->textureHeader->wrapT,
                   pxDescriptor->textureHeader->minLOD != pxDescriptor->textureHeader->maxLOD, 0);
    GXInitTexObjLOD(&xTexObj, pxDescriptor->textureHeader->minFilter, pxDescriptor->textureHeader->magFilter, pxDescriptor->textureHeader->minLOD, pxDescriptor->textureHeader->maxLOD,
                    pxDescriptor->textureHeader->LODBias, GX_FALSE, pxDescriptor->textureHeader->edgeLODEnable, GX_ANISO_1);
    return true;
}

static inline bool InitTexObjUnfilteredFromPalette(GXTexObj &xTexObj, TPLPalette *pxPalette)
{
    if (!pxPalette)
        return false;
    TPLDescriptor *pxDescriptor = TPLGet(pxPalette, 0);
    if (!pxDescriptor)
        return false;
    GXInitTexObj(&xTexObj, pxDescriptor->textureHeader->data, pxDescriptor->textureHeader->width, pxDescriptor->textureHeader->height, pxDescriptor->textureHeader->format, pxDescriptor->textureHeader->wrapS,
                 pxDescriptor->textureHeader->wrapT, GX_FALSE);
    GXInitTexObjLOD(&xTexObj, GX_NEAR_MIP_NEAR, GX_NEAR, pxDescriptor->textureHeader->minLOD, pxDescriptor->textureHeader->maxLOD, pxDescriptor->textureHeader->LODBias, GX_FALSE,
                    pxDescriptor->textureHeader->edgeLODEnable, GX_ANISO_1);
    return true;
}

bool Asura_GX_Texture_Management::InitialiseAlphaMapping(int fileHandle)
{
    unsigned int uNumAlphaMappings;
    Asura_FileAccess::ReadData(fileHandle, &uNumAlphaMappings, sizeof(uNumAlphaMappings), false);

    for (unsigned int u = 0; u < uNumAlphaMappings; u++) {
        bool bWasNew;
        int iTexture = Asura_Texture_Management::AddTextureWithResetGroup(Asura_FileAccess::ReadString(fileHandle, 0, 0) + 9,
                                                                          Asura_Texture_Management::s_uCurResetGroup, &bWasNew);
        int iAlphaTexture = Asura_Texture_Management::AddTextureWithResetGroup(
            Asura_FileAccess::ReadString(fileHandle, 0, 0) + 9, Asura_Texture_Management::s_uCurResetGroup, &bWasNew);

        Asura_GX_AlphaMap *pxAlphaMap = &s_axAlphaStorage[iTexture];
        if (pxAlphaMap->m_iIndex == -1) {
            pxAlphaMap->m_iIndex = iAlphaTexture;
            Asura_FileAccess::ReadData(fileHandle, &pxAlphaMap->m_eChannel, sizeof(pxAlphaMap->m_eChannel), false);
        } else {
            Asura_RGB_Channel eChannel;
            Asura_FileAccess::ReadData(fileHandle, &eChannel, sizeof(eChannel), false);
        }
    }

    return true;
}

void Asura_GX_Texture_Management::SetTextureIndex(int iTextureIndex, int iLoadedIndex)
{
    Asura_GX::s_cTexturesLoaded = 0;
    if (iLoadedIndex == -1)
        return;

    _GXTexObj *pxTexObj = s_apxTextureStorage[iLoadedIndex];
    if (pxTexObj) {
        GXLoadTexObj(pxTexObj, iTextureIndex);
        Asura_GX::s_cTexturesLoaded++;
        LoadAlphaMap(iLoadedIndex, iTextureIndex + 1);
    }
}

void Asura_GX_Texture_Management::SetTextureIndexTLUT(int iTextureIndex, int iLoadedIndex, _GXTlutObj &xTlut)
{
    Asura_GX::s_cTexturesLoaded = 0;
    if (iLoadedIndex == -1)
        return;

    Asura_Render::CurrentStates.RequestTextureIndex(iTextureIndex, -1);

    GXTexObj xTexObj;
    if (InitTexObjCIFromPalette(xTexObj, s_apxTexturePaletteStorage[iLoadedIndex])) {
        GXLoadTexObj(&xTexObj, iTextureIndex);
        GXLoadTlut(&xTlut, 0);
        Asura_GX::s_cTexturesLoaded++;
        LoadAlphaMap(iLoadedIndex, iTextureIndex + 1);
    }
}

void Asura_GX_Texture_Management::SetTextureIndexUnfiltered(int iTextureIndex, int iLoadedIndex)
{
    Asura_GX::s_cTexturesLoaded = 0;
    if (iLoadedIndex == -1)
        return;

    Asura_Render::CurrentStates.RequestTextureIndex(iTextureIndex, -1);

    GXTexObj xTexObj;
    if (InitTexObjUnfilteredFromPalette(xTexObj, s_apxTexturePaletteStorage[iLoadedIndex])) {
        GXLoadTexObj(&xTexObj, iTextureIndex);
        Asura_GX::s_cTexturesLoaded++;
        LoadAlphaMap(iLoadedIndex, iTextureIndex + 1);
    }
}
