#ifndef ASURA_CHUNK_ENV_H
#define ASURA_CHUNK_ENV_H

// The environment module list chunk.
#include "Asura_Chunk_Attractors.h"   // Asura_Chunk_Header

class Asura_Chunk_Environment_ModuleList : public Asura_Chunk_Header {
public:
    bool Process(int fileHandle);

    int NumberOfModules;
};

#endif
