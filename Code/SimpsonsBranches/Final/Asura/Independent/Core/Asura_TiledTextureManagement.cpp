// Tiled texture management: up to 128 tiles (named sub-rectangles of loaded textures). A tile's texture is destroyed
// when the last tile using it is released. Reset releases only tiles loaded after the first two reset groups.
// NOTE: GetTileInfo's range test is written constant-first, as the original evaluates it.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_TiledTextureManagement.h"
#include "Asura_Texture_Management.h"
#include "Asura_Hash.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Tile slot: tile description plus in-use flag.
class InternalTiledTextureInfo : public Asura_TiledTextureInfo {
public:
    bool m_bInUse;   // 0x30
};

static InternalTiledTextureInfo g_axTiles[128];

// True if a tile still in use draws from the texture.
static inline bool IsTextureUsedByAnyTile(int iTexID)
{
    for (unsigned int u = 0; u < 128; u++)
    {
        if (g_axTiles[u].m_bInUse && g_axTiles[u].m_iIndexOfTextureUsed == iTexID)
        {
            return true;
        }
    }
    return false;
}

// Releases one tile: marked not in use, its texture destroyed unless another tile still uses it, texture name cleared.
static inline void DeleteTileByIndex(int iIdx)
{
    InternalTiledTextureInfo &xTile = g_axTiles[iIdx];
    xTile.m_bInUse = false;
    if (!IsTextureUsedByAnyTile(xTile.m_iIndexOfTextureUsed))
    {
        Asura_Texture_Management::DestroyTexture(xTile.m_iIndexOfTextureUsed);
    }
    xTile.m_xNameOfTextureUsed.Clear();
}

// Releases every in-use tile whose reset group is >= uFirstResetGroup (Shutdown: all; Reset: groups 2 and up).
static inline void ReleaseTiles(unsigned int uFirstResetGroup)
{
    for (unsigned int u = 0; u < 128; u++)
    {
        if (g_axTiles[u].m_bInUse && g_axTiles[u].m_uResetGroup >= uFirstResetGroup)
        {
            DeleteTileByIndex(u);
        }
    }
}

void Asura_TiledTextureManagement::Initialise()
{
    PlatformProject_Initialise();
}

void Asura_TiledTextureManagement::Shutdown()
{
    ReleaseTiles(0);
}

void Asura_TiledTextureManagement::Reset()
{
    ReleaseTiles(2);
}

// Adds a tile under its name hash in a free slot, returns its handle (-1 if every slot is used). An existing tile of
// that name is returned instead.
int Asura_TiledTextureManagement::AddTile(const unsigned int uHashIDOfTile, const Asura_TiledTextureInfo &xNewTile)
{
    int iFree = -1;

    int iExistingHandle = GetHandleOfTile(uHashIDOfTile);
    if (iExistingHandle != -1)
    {
        return iExistingHandle;
    }

    unsigned int u;

    for (u = 0; u < 128; u++)
    {
        if (!g_axTiles[u].m_bInUse)
        {
            iFree = u;
            break;
        }
    }

    if (iFree != -1)
    {
        g_axTiles[iFree].m_xNameOfTextureUsed = xNewTile.m_xNameOfTextureUsed.Buffer;
        g_axTiles[iFree].m_iIndexOfTextureUsed = xNewTile.m_iIndexOfTextureUsed;
        g_axTiles[iFree].m_fu1 = xNewTile.m_fu1;
        g_axTiles[iFree].m_fv1 = xNewTile.m_fv1;
        g_axTiles[iFree].m_fu2 = xNewTile.m_fu2;
        g_axTiles[iFree].m_fv2 = xNewTile.m_fv2;
        g_axTiles[iFree].m_TiledToWidth = xNewTile.m_TiledToWidth;
        g_axTiles[iFree].m_TiledToHeight = xNewTile.m_TiledToHeight;

        g_axTiles[iFree].m_uTileHashID = uHashIDOfTile;
        g_axTiles[iFree].m_uResetGroup = Asura_Texture_Management::s_uCurResetGroup;
        g_axTiles[iFree].m_bInUse = true;
        g_axTiles[iFree].m_iIndexOfTextureUsed = -1;
    }

    return iFree;
}

// Tile handle from its name hash, or -1.
int Asura_TiledTextureManagement::GetHandleOfTile(unsigned int uHashIDOfTile)
{
    for (unsigned int u = 0; u < 128; u++)
    {
        if (g_axTiles[u].m_bInUse && g_axTiles[u].m_uTileHashID == uHashIDOfTile)
        {
            return u;
        }
    }
    return -1;
}

// Looks each tile's texture index up again from its texture name.
void Asura_TiledTextureManagement::SetTextureHandlesFromNames()
{
    for (unsigned int u = 0; u < 128; u++)
    {
        if (g_axTiles[u].m_bInUse)
        {
            g_axTiles[u].m_iIndexOfTextureUsed = Asura_Texture_Management::GetIndexFromHashID(
                Asura_GetHashID_IgnoreExtension(g_axTiles[u].m_xNameOfTextureUsed.Buffer));
        }
    }
}

Asura_TiledTextureInfo *Asura_TiledTextureManagement::GetTileInfo(int iHandle)
{
    if (0 <= iHandle && iHandle < 128 && g_axTiles[iHandle].m_bInUse)
    {
        return &g_axTiles[iHandle];
    }
    return 0;
}
