#ifndef ASURA_TILEDTEXTUREMANAGEMENT_H
#define ASURA_TILEDTEXTUREMANAGEMENT_H

#include "Asura_StringView.h"

// Texture tile: the texture it uses, UV rectangle, tiled size, hash ID, reset group.
class Asura_TiledTextureInfo {
public:
    Asura_String m_xNameOfTextureUsed;   // 0x00
    int m_iIndexOfTextureUsed;           // 0x0C
    float m_fu1;                         // 0x10
    float m_fv1;                         // 0x14
    float m_fu2;                         // 0x18
    float m_fv2;                         // 0x1C
    float m_TiledToWidth;                // 0x20
    float m_TiledToHeight;               // 0x24
    unsigned int m_uTileHashID;          // 0x28
    unsigned int m_uResetGroup;          // 0x2C
};
typedef char AsuraTiledTextureInfoSize[sizeof(Asura_TiledTextureInfo) == 48 ? 1 : -1];

// Texture tiles, looked up by hash ID or handle.
class Asura_TiledTextureManagement {
public:
    static void Initialise();
    static void Shutdown();
    static void Reset();
    static int AddTile(const unsigned int uHashIDOfTile, const Asura_TiledTextureInfo &xNewTile);
    static int GetHandleOfTile(unsigned int uHashIDOfTile);
    static Asura_TiledTextureInfo *GetTileInfo(int iHandle);
    static void SetTextureHandlesFromNames();
private:
    static void PlatformProject_Initialise();
};

#endif
