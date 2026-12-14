#ifndef ASURA_CHUNK_FOG_H
#define ASURA_CHUNK_FOG_H

// The fog chunk.
#include "Asura_Chunk_Attractors.h"   // Asura_Chunk_Header
#include "Asura_RGBA.h"
#include "Asura_Vector_2.h"

// The chunk header only.
class Asura_Chunk_Fog : public Asura_Chunk_Header {
public:
    bool Process(int iFileHandle) const;

    struct ChunkData {
        Asura_RGBA xColour;
        float fNearPlane;
        float fFarPlane;
        float fValueAtFarPlane;
        float fSkyboxValue;
        Asura_Vector_2 xGraphFogExtraPoint;
    };
};

#endif
