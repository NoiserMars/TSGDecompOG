#ifndef SIMP_CHUNK_LOADERS_H
#define SIMP_CHUNK_LOADERS_H

#include "Simp_Chunk_Ignored.h"
#include "Simp_Chunk_PlayerUpgrades.h"
#include "Simp_Chunk_GameStats.h"
#include "Simp_Chunk_PlayerProfile.h"

// Ignored chunk ID. Four-character code "ignr", stored byte-reversed. The other TSG chunk IDs live in their own
// chunk headers.
const int SIMP_CHUNK_IGNORED = 0x726e6769;

// Hands each TSG-specific chunk in a chunk file to the class that reads it.
class Simp_ChunkLoading_System {
public:
    static bool ParseChunk(Asura_Chunk_Header *pxChunkHeader, Asura_Chunk_File_Stream &xFileStream);
};

#endif
