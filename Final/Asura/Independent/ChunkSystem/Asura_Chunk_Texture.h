#ifndef ASURA_CHUNK_TEXTURE_H
#define ASURA_CHUNK_TEXTURE_H

// The texture name and texture flag chunks.
#include "Asura_Chunk_Attractors.h"   // Asura_Chunk_Header

class Asura_Chunk_TextureNames : public Asura_Chunk_Header {
public:
    bool Process(int fileHandle) const;

    int NumberOfTextures;
};

class Asura_Chunk_TextureFlags : public Asura_Chunk_Header {
public:
    bool Process(int fileHandle) const;

    int NumberOfTextures;
};

#endif
