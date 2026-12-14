#ifndef ASURA_CHUNK_FONT_H
#define ASURA_CHUNK_FONT_H

// The font and font kerning chunks.
#include "Asura_Chunk_Attractors.h"   // Asura_Chunk_Header

class Asura_Chunk_Font : public Asura_Chunk_Header {
public:
    bool Process(int fileHandle) const;
};

class Asura_Chunk_Font_Kerning : public Asura_Chunk_Header {
public:
    bool Process(int fileHandle) const;
};

#endif
