#ifndef ASURA_CHUNK_FILEINFO_H
#define ASURA_CHUNK_FILEINFO_H

// The file information chunk.
#include "Asura_Chunk_Attractors.h"   // Asura_Chunk_Header

// The chunk header only.
class Asura_Chunk_FileInfo : public Asura_Chunk_Header {
public:
    bool Process(int iFileHandle) const;
};

#endif
