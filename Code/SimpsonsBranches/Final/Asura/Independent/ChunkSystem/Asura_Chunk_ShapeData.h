#ifndef ASURA_CHUNK_SHAPEDATA_H
#define ASURA_CHUNK_SHAPEDATA_H

// The shape data chunk.
#include "Asura_Chunk_Attractors.h"   // Asura_Chunk_Header

// The chunk header only.
class Asura_Chunk_ShapeData : public Asura_Chunk_Header {
public:
    bool Process(int iFileHandle) const;
};

#endif
