#ifndef ASURA_CHUNK_STARTPOSITION_H
#define ASURA_CHUNK_STARTPOSITION_H

// The start position chunk: the level start orientation and position.
#include "Asura_Chunk_Attractors.h"   // Asura_Chunk_Header
#include "Asura_Vector_3.h"
#include "Asura_Matrix_3x3.h"

class Asura_Chunk_StartPosition : public Asura_Chunk_Header {
public:
    bool Process(int fileHandle) const;

    Asura_Matrix_3x3 Orientation;
    Asura_Vector_3 Position;
};

#endif
