#ifndef ASURA_CHUNK_RAGDOLLDESCRIPTION_H
#define ASURA_CHUNK_RAGDOLLDESCRIPTION_H

// The ragdoll description chunk.
#include "Asura_Chunk_Attractors.h"   // Asura_Chunk_Header

class Asura_Chunk_RagdollDescription : public Asura_Chunk_Header {
public:
    bool Process(int iFileHandle) const;
};

#endif
