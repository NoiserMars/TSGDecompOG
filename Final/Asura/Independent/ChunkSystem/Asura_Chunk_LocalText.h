#ifndef ASURA_CHUNK_LOCALTEXT_H
#define ASURA_CHUNK_LOCALTEXT_H

// The local text and local text page chunks.
#include "Asura_Chunk_Attractors.h"   // Asura_Chunk_Header

// The chunk header and the number of entries (20 bytes).
class Asura_Chunk_LocalText : public Asura_Chunk_Header {
public:
    bool Process(int fileHandle) const;

    int NumEntries;
};

class Asura_Chunk_LocalText_Page : public Asura_Chunk_Header {
public:
    bool Process(int iFileHandle) const;

    unsigned int m_uHashID;
    unsigned int m_uNumEntries;
};

#endif
