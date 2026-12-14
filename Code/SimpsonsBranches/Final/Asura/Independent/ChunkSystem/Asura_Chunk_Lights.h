#ifndef ASURA_CHUNK_LIGHTS_H
#define ASURA_CHUNK_LIGHTS_H

// The light chunks: the level's light count and ambient colour, and the light visibilities.
#include "Asura_Chunk_Attractors.h"   // Asura_Chunk_Header

// Lights chunk; light count and ambient colour follow the header.
class Asura_Chunk_Lights : public Asura_Chunk_Header {
public:
    bool Process(int fileHandle) const;

    int NumberOfLights;                         // 0x10
    float AmbientR;                             // 0x14
    float AmbientG;                             // 0x18
    float AmbientB;                             // 0x1C
};
typedef char AsuraChunkLightsSize[sizeof(Asura_Chunk_Lights) == 32 ? 1 : -1];

// Light-visibility chunk. Process reads nothing, returns false.
class Asura_Chunk_LightVisibilities : public Asura_Chunk_Header {
public:
    bool Process(int fileHandle) const;

    int NumberOfVolumetricLights;
};

#endif
