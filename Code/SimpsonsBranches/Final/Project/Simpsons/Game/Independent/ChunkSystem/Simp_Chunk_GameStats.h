#ifndef SIMP_CHUNK_GAMESTATS_H
#define SIMP_CHUNK_GAMESTATS_H

#include "Asura_Chunk_Attractors.h"     // Asura_Chunk_Header, Asura_Chunk_Stream

// Game-stats chunk ID. Four-character code "stat", stored byte-reversed.
const int SIMP_CHUNK_GAMESTATS = 0x74617473;

// Save file game-stats chunk. Writes the game's stats into a save and reads them back.
class Simp_Chunk_GameStats : public Asura_Chunk_Header {
public:
    void ReadFromChunkStream(Asura_Chunk_Stream &xChunkStream) const;
    static void WriteToChunkStream(Asura_Chunk_Stream &xChunkStream);
};

#endif
