#ifndef ASURA_CHUNK_BLUEPRINTS_H
#define ASURA_CHUNK_BLUEPRINTS_H

// The blueprint chunk.
#include "Asura_Chunk_Attractors.h"   // Asura_Chunk_Header

class Asura_Chunk_Blueprints : public Asura_Chunk_Header {
public:
    bool Process(int fileHandle) const;
};

#endif
