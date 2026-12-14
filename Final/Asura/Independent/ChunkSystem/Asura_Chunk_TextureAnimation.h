#ifndef ASURA_CHUNK_TEXTUREANIMATION_H
#define ASURA_CHUNK_TEXTUREANIMATION_H

// The texture animation chunk.
#include "Asura_Chunk_Attractors.h"   // Asura_Chunk_Header

class Asura_Chunk_TextureAnimation : public Asura_Chunk_Header {
public:
    bool Process(int iFileHandle) const;
};

#endif
