#ifndef ASURA_CHUNK_RESOURCEFILELIST_H
#define ASURA_CHUNK_RESOURCEFILELIST_H

// The resource file list chunk.
#include "Asura_Chunk_Attractors.h"   // Asura_Chunk_Header

// The chunk header and the number of entries (20 bytes).
class Asura_Chunk_ResourceFileList : public Asura_Chunk_Header {
public:
    unsigned int uNumEntries;
    bool Process(int fileHandle) const;
};

#endif
