#ifndef ASURA_CHUNK_RENDERSETTINGS_H
#define ASURA_CHUNK_RENDERSETTINGS_H

// The render settings chunk.
#include "Asura_Chunk_Attractors.h"   // Asura_Chunk_Header

class Asura_Chunk_RenderSettings : public Asura_Chunk_Header {
public:
    bool Process(int fileHandle) const;
};

#endif
