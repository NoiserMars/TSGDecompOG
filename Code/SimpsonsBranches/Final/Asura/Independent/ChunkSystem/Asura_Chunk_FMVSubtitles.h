#ifndef ASURA_CHUNK_FMVSUBTITLES_H
#define ASURA_CHUNK_FMVSUBTITLES_H

// The FMV subtitle chunk.
#include "Asura_Chunk_Attractors.h"   // Asura_Chunk_Header

// The chunk header only.
class Asura_Chunk_FMVSubtitles : public Asura_Chunk_Header {
public:
    bool Process(int iFileHandle) const;
};

#endif
