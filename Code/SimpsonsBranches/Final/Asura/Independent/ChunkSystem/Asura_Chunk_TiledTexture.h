#ifndef ASURA_CHUNK_TILEDTEXTURE_H
#define ASURA_CHUNK_TILEDTEXTURE_H

// The tiled texture chunk.
#include "Asura_Chunk_Attractors.h"   // Asura_Chunk_Header

class Asura_Chunk_TiledTexture : public Asura_Chunk_Header {
public:
    bool Process(int xFileHandle) const;

    int m_iNTiles;
};

#endif
