#ifndef SIMP_CHUNK_PLAYERPROFILE_H
#define SIMP_CHUNK_PLAYERPROFILE_H

#include "Asura_Chunk_Attractors.h"     // Asura_Chunk_Header, Asura_Chunk_Stream

// Player-profile chunk ID. Four-character code "plpr", stored byte-reversed.
const int SIMP_CHUNK_PLAYERPROFILE = 0x72706c70;

// Save's player-profile chunk. Writes the player profile into a save and reads it back.
class Simp_Chunk_PlayerProfile : public Asura_Chunk_Header {
public:
    void ReadFromChunkStream(Asura_Chunk_Stream &xChunkStream) const;
    static void WriteToChunkStream(Asura_Chunk_Stream &xChunkStream);
};

#endif
