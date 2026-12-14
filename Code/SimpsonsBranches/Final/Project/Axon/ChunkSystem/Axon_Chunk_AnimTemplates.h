#ifndef AXON_CHUNK_ANIM_TEMPLATES_H
#define AXON_CHUNK_ANIM_TEMPLATES_H
#include "Asura_Chunk_Attractors.h"
#include "Axon_Gamescene_AnimTemplate_System.h"
class Axon_Chunk_AnimTemplates : public Asura_Chunk_Header {
public:
    bool Process(int file) const;
    bool Process(Asura_Chunk_Stream &xStream) const;
};
#endif
