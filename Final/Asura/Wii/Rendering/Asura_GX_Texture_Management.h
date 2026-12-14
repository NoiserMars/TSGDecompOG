#ifndef ASURA_GX_TEXTURE_MANAGEMENT_H
#define ASURA_GX_TEXTURE_MANAGEMENT_H

struct _GXTlutObj;
struct _GXTexObj;
struct TPLPalette;
enum Asura_RGB_Channel { Asura_Channel_Blue = 0, Asura_Channel_Green = 1, Asura_Channel_Red = 2 };

// Alpha map: the texture it uses and the colour channel read as alpha.
class Asura_GX_AlphaMap {
public:
    _GXTexObj *m_pxTextureObject;               // 0x0
    int m_iIndex;                               // 0x4
    Asura_RGB_Channel m_eChannel;               // 0x8
};
typedef char AsuraGXAlphaMapSize[sizeof(Asura_GX_AlphaMap) == 12 ? 1 : -1];

//-----------------------------------------------------------------------------
// Purpose: Wii texture store (static service).
//-----------------------------------------------------------------------------
// Up to 350 texture objects, alpha maps and palettes. Sets a texture up for drawing: filtered, unfiltered or through
// a colour look-up table.
class Asura_GX_Texture_Management {
public:
    static bool InitialiseAlphaMapping(int fileHandle);
    static void SetTextureIndex(int iTextureIndex, int iLoadedIndex);
    static void SetTextureIndexTLUT(int iTextureIndex, int iLoadedIndex, _GXTlutObj &xTlut);
    static void SetTextureIndexUnfiltered(int iTextureIndex, int iLoadedIndex);

    static _GXTexObj *s_apxTextureStorage[350];
    static Asura_GX_AlphaMap s_axAlphaStorage[350];
    static TPLPalette *s_apxTexturePaletteStorage[350];
};

#endif
