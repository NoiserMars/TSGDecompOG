#ifndef ASURA_CHUNK_HASHEDLOCALISEDTEXT_H
#define ASURA_CHUNK_HASHEDLOCALISEDTEXT_H

// The hashed localised text chunk.
#include "Asura_Chunk_Attractors.h"   // Asura_Chunk_Header

// The chunk header and the number of strings (20 bytes).
class Asura_Chunk_HashedLocalisedText : public Asura_Chunk_Header {
public:
    bool Process(int iFileHandle) const;

    int m_iNumberOfStrings;
};

#endif
