#ifndef ASURA_CHUNK_MODULEREVERB_H
#define ASURA_CHUNK_MODULEREVERB_H

// The module reverb chunk.
#include "Asura_Chunk_Attractors.h"   // Asura_Chunk_Header

class Asura_Chunk_ModuleReverb : public Asura_Chunk_Header {
public:
    bool Process(int iFileHandle) const;

    int m_iNumberOfModules;
    int m_iDefaultReverb;
};

#endif
