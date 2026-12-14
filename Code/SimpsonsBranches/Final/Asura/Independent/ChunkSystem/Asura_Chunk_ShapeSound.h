#ifndef ASURA_CHUNK_SHAPESOUND_H
#define ASURA_CHUNK_SHAPESOUND_H

// The shape sound chunk.
#include "Asura_Chunk_Attractors.h"   // Asura_Chunk_Header

class Asura_Chunk_ShapeSound : public Asura_Chunk_Header {
public:
    bool Process(int iFileHandle) const;

    int m_iNumberOfShapeSounds;
};

#endif
