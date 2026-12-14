#ifndef ASURA_CHUNK_MODULELINKING_H
#define ASURA_CHUNK_MODULELINKING_H

// The module linking chunk.
#include "Asura_Chunk_Attractors.h"   // Asura_Chunk_Header

class Asura_Chunk_ModuleLinking : public Asura_Chunk_Header {
public:
    bool Process(int fileHandle) const;

    int NumberOfModules;
};

#endif
