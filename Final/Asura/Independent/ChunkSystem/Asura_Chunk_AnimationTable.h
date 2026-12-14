#ifndef ASURA_CHUNK_ANIMATIONTABLE_H
#define ASURA_CHUNK_ANIMATIONTABLE_H

// The animation table and exported animation table chunks.
#include "Asura_Chunk_Attractors.h"   // Asura_Chunk_Header

class Asura_Chunk_Stream;

// Animation table chunk: header + primary and secondary state counts (24 bytes).
class Asura_Chunk_AnimationTable : public Asura_Chunk_Header {
public:
    bool Process(int fileHandle);

    int NumberOfPrimaryStates;
    int NumberOfSecondaryStates;
};

// Exported animation table chunk; header only.
class Asura_Chunk_ExportedAnimationTable : public Asura_Chunk_Header {
public:
    bool Process(Asura_Chunk_Stream &xStream) const;
    bool Process(int fileHandle) const;
};

#endif
