// Tile lookup for the special characters.
#include "Asura_MemoryManagement_System.h"
#include "Simp_SpecialChars.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
#if defined(__MWERKS__)
#endif
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
#if defined(__MWERKS__)
#endif

// Looks up each special character's tile from the hash of its file name.
void Simp_SpecialCharSystem::SetupTileHandles()
{
    Asura_TiledTextureManagement::SetTextureHandlesFromNames();
    for (unsigned int i = 0; i < s_uNumSpecialChars; ++i) {
        s_axSpecialChars[i].m_uTileHandle =
            Asura_TiledTextureManagement::GetHandleOfTile(Asura_GetHashID(s_axSpecialChars[i].m_pcTileName));
    }
}
