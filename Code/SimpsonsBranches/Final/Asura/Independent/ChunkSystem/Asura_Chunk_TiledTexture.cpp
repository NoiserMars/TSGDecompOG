// Tiled texture chunk: one texture name for the whole chunk, then per tile a UV rectangle and tiled size, added under
// the hash of the tile's name.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Chunk_TiledTexture.h"
#include "Asura_FileAccess.h"
#include "Asura_Hash.h"
#include "Asura_TiledTextureManagement.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

bool Asura_Chunk_TiledTexture::Process(int xFileHandle) const
{
    Asura_TiledTextureInfo xTileToAdd;
    const char *szTileName;
    szTileName = Asura_FileAccess::ReadString(xFileHandle, 0, 0);
    xTileToAdd.m_xNameOfTextureUsed = szTileName;
    for (int i = 0; i < m_iNTiles; i++) {
        unsigned int uHashID;
        Asura_FileAccess::ReadData(xFileHandle, &xTileToAdd.m_fu1, 4, false);
        Asura_FileAccess::ReadData(xFileHandle, &xTileToAdd.m_fv1, 4, false);
        Asura_FileAccess::ReadData(xFileHandle, &xTileToAdd.m_fu2, 4, false);
        Asura_FileAccess::ReadData(xFileHandle, &xTileToAdd.m_fv2, 4, false);
        Asura_FileAccess::ReadData(xFileHandle, &xTileToAdd.m_TiledToWidth, 4, false);
        Asura_FileAccess::ReadData(xFileHandle, &xTileToAdd.m_TiledToHeight, 4, false);
        uHashID = Asura_GetHashID(Asura_FileAccess::ReadString(xFileHandle, 0, 0));
        Asura_TiledTextureManagement::AddTile(uHashID, xTileToAdd);
    }
    return true;
}
