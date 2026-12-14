#ifndef ASURA_CHUNK_FRAGMENT_H
#define ASURA_CHUNK_FRAGMENT_H

// The fragment chunk.
#include "Asura_Chunk_Attractors.h"   // Asura_Chunk_Header

class Asura_Chunk_Stream;

class Asura_Chunk_Fragment : public Asura_Chunk_Header {
public:
    bool Process(Asura_Chunk_Stream &xStream) const;
    bool Process(int fileHandle) const;
};

#endif
