#ifndef SIMP_CHUNK_PLAYERUPGRADES_H
#define SIMP_CHUNK_PLAYERUPGRADES_H

#include "Asura_Chunk_Attractors.h"     // Asura_Chunk_Header, Asura_Chunk_Stream
#include "Simp_PlayerUpgrades.h"

// Player-upgrades chunk ID. Four-character code "plug", stored byte-reversed.
const int SIMP_CHUNK_PLAYERUPGRADES = 0x67756c70;

// Save's player-upgrades chunk. Writes the players' upgrades into a save and reads them back.
class Simp_Chunk_PlayerUpgrades : public Asura_Chunk_Header {
public:
    static void WriteToChunkStream(Asura_Chunk_Stream &xChunkStream);
    void ReadFromChunkStream(Asura_Chunk_Stream &xChunkStream) const;
};

#endif
