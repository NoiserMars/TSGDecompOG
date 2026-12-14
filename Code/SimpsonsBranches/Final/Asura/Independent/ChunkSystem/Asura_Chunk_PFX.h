#ifndef ASURA_CHUNK_PFX_H
#define ASURA_CHUNK_PFX_H

// The particle effect template chunks: particle, source and effect templates.
#include "Asura_Chunk_Attractors.h"   // Asura_Chunk_Header

class Asura_Chunk_PFX_ParticleTemp : public Asura_Chunk_Header {
public:
    bool Process(int iFileHandle) const;

    unsigned int m_uNameHash;
};

class Asura_Chunk_PFX_SourceTemp : public Asura_Chunk_Header {
public:
    bool Process(int iFileHandle) const;

    unsigned int m_uNameHash;
};

class Asura_Chunk_PFX_EffectTemp : public Asura_Chunk_Header {
public:
    bool Process(int iFileHandle) const;

    unsigned int m_uNameHash;
};

#endif
