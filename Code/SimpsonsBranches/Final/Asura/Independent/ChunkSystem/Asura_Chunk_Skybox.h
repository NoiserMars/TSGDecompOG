#ifndef ASURA_CHUNK_SKYBOX_H
#define ASURA_CHUNK_SKYBOX_H

// The skybox chunk: the skybox colour.
#include "Asura_Chunk_Attractors.h"   // Asura_Chunk_Header

// Skybox chunk; skybox colour follows the header.
class Asura_Chunk_SkyBox : public Asura_Chunk_Header {
public:
    bool Process(int iFileHandle);

    float m_fRed;                               // 0x10
    float m_fGreen;                             // 0x14
    float m_fBlue;                              // 0x18
};
typedef char AsuraChunkSkyBoxSize[sizeof(Asura_Chunk_SkyBox) == 28 ? 1 : -1];

#endif
