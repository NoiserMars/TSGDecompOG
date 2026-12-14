#ifndef SIMP_CHUNK_LOADSAVE_HEADER_H
#define SIMP_CHUNK_LOADSAVE_HEADER_H

#include "Asura_Chunk_Attractors.h"     // Asura_Chunk_Header, Asura_Chunk_Stream

// Header chunk at the start of a save file. Written on save, checked on load.
class Simp_Chunk_LoadSave_Header : public Asura_Chunk_Header {
public:
    static void WriteToChunkStream(Asura_Chunk_Stream &xChunkStream);
    void ReadFromChunkStream(Asura_Chunk_Stream &xChunkStream) const;
};

#endif
