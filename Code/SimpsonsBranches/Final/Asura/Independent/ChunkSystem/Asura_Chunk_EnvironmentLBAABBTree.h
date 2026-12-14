#ifndef ASURA_CHUNK_ENVIRONMENTLBAABBTREE_H
#define ASURA_CHUNK_ENVIRONMENTLBAABBTREE_H

// The environment LBAABB tree chunk.
#include "Asura_Chunk_Attractors.h"   // Asura_Chunk_Header

class Asura_Chunk_Stream;

class Asura_Chunk_EnvironmentLBAABBTrees : public Asura_Chunk_Header {
public:
    bool Process(Asura_Chunk_Stream &xStream) const;
    bool Process(int fileHandle) const;
};

#endif
