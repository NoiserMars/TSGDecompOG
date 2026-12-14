#ifndef ASURA_CHUNK_WEATHERSYSTEM_H
#define ASURA_CHUNK_WEATHERSYSTEM_H

// The weather system chunk.
#include "Asura_Chunk_Attractors.h"   // Asura_Chunk_Header

class Asura_Chunk_WeatherSystem : public Asura_Chunk_Header {
public:
    bool Process(int iFileHandle) const;
};

#endif
