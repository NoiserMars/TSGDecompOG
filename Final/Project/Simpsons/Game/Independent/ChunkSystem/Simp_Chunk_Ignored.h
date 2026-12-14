#ifndef SIMP_CHUNK_IGNORED_H
#define SIMP_CHUNK_IGNORED_H

#include "Asura_Chunk_Attractors.h"     // Asura_Chunk_Header, Asura_Chunk_Stream

// Chunk the game skips over without using its contents.
class Simp_Chunk_Ignored : public Asura_Chunk_Header {
public:
    void ReadFromChunkStream(Asura_Chunk_Stream &xStream) const;
};
typedef char SimpChunkIgnoredSize[sizeof(Simp_Chunk_Ignored) == 16 ? 1 : -1];

#endif
