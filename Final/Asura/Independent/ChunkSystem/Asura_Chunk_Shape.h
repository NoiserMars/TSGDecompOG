#ifndef ASURA_CHUNK_SHAPE_H
#define ASURA_CHUNK_SHAPE_H

// The shape chunk.
#include "Asura_Chunk_Attractors.h"   // Asura_Chunk_Header

// The chunk header only.
class Asura_Chunk_Shape : public Asura_Chunk_Header {
public:
    bool Process(int iFileHandle) const;
};

#endif
