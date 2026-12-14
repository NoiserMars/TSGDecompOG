// TSG chunk loaders for the ignored, player-upgrades, player-profile and game-stats chunks of a save.
#include "Asura_MemoryManagement_System.h"
#include "Simp_Chunk_Loaders.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
#if defined(__MWERKS__)
#endif
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
#if defined(__MWERKS__)
#endif

// Each known chunk reads the rest of its header over the caller's header buffer, then parses its body. Returns
// false for a chunk this file doesn't handle.
bool Simp_ChunkLoading_System::ParseChunk(Asura_Chunk_Header *pxChunkHeader, Asura_Chunk_File_Stream &xFileStream)
{
    char *pcChunkData = (char *)pxChunkHeader;

    switch (pxChunkHeader->ID) {
    case SIMP_CHUNK_IGNORED: {
        xFileStream.ReadChunk_GetNextHeader(pcChunkData, sizeof(Asura_Chunk_Header));
        ((Simp_Chunk_Ignored *)pcChunkData)->ReadFromChunkStream(xFileStream);
        return true;
    }
    case SIMP_CHUNK_PLAYERUPGRADES: {
        xFileStream.ReadChunk_GetNextHeader(pcChunkData, sizeof(Asura_Chunk_Header));
        ((Simp_Chunk_PlayerUpgrades *)pcChunkData)->ReadFromChunkStream(xFileStream);
        return true;
    }
    case SIMP_CHUNK_PLAYERPROFILE: {
        xFileStream.ReadChunk_GetNextHeader(pcChunkData, sizeof(Asura_Chunk_Header));
        ((Simp_Chunk_PlayerProfile *)pcChunkData)->ReadFromChunkStream(xFileStream);
        return true;
    }
    case SIMP_CHUNK_GAMESTATS: {
        xFileStream.ReadChunk_GetNextHeader(pcChunkData, sizeof(Asura_Chunk_Header));
        ((Simp_Chunk_GameStats *)pcChunkData)->ReadFromChunkStream(xFileStream);
        return true;
    }
    }
    return false;
}
