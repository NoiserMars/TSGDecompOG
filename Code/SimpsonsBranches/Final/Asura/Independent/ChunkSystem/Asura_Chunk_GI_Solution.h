#ifndef ASURA_CHUNK_GI_SOLUTION_H
#define ASURA_CHUNK_GI_SOLUTION_H

// The global illumination solution chunk.
#include "Asura_Chunk_Attractors.h"   // Asura_Chunk_Header

class Asura_Chunk_GI_Solution : public Asura_Chunk_Header {
public:
    bool Process(int hFile) const;

    unsigned int m_uNumberOfSamples;
    float m_afDecompressCoefficientMinimum[12];
    float m_afDecompressCoefficientScale[12];
};

#endif
