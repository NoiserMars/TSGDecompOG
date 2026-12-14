#ifndef ASURA_CHUNK_PHONONS_H
#define ASURA_CHUNK_PHONONS_H

// The phonon chunk.
#include "Asura_Chunk_Attractors.h"   // Asura_Chunk_Header

class Asura_Chunk_Phonons : public Asura_Chunk_Header {
public:
    bool Process(int fileHandle) const;

    int NumberOfPhonons;
};

#endif
