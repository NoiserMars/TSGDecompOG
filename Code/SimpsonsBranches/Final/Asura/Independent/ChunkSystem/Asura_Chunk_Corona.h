#ifndef ASURA_CHUNK_CORONA_H
#define ASURA_CHUNK_CORONA_H

// The corona chunk.
#include "Asura_Chunk_Attractors.h"   // Asura_Chunk_Header

class Asura_Chunk_Corona : public Asura_Chunk_Header {
public:
    bool Process(int iFileHandle) const;

    int m_iNumberOfCoronas;
};

#endif
