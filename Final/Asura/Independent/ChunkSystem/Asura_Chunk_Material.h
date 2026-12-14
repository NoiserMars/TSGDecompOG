#ifndef ASURA_CHUNK_MATERIAL_H
#define ASURA_CHUNK_MATERIAL_H

// The material and material name chunks.
#include "Asura_Chunk_Attractors.h"   // Asura_Chunk_Header

class Asura_Chunk_Material : public Asura_Chunk_Header {
public:
    bool Process(int iFileHandle) const;

    int m_iNumberOfMaterials;
};

class Asura_Chunk_MaterialNames : public Asura_Chunk_Header {
public:
    bool Process(int iFileHandle) const;

    int m_iNumberOfNamedMaterials;
};

#endif
