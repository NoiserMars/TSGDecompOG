#ifndef ASURA_CHUNK_STREAMINGBACKGROUNDSOUND_H
#define ASURA_CHUNK_STREAMINGBACKGROUNDSOUND_H
// The streaming background sound chunks: the level's sounds and their saved state.
#include "Asura_Chunk_Attractors.h"   // Asura_Chunk_Header

class Asura_ProtoSaveBlock;

// Level streaming background sounds: default sound, the sounds, the tree of their volumes.
class Asura_Chunk_StreamingBackgroundSound : public Asura_Chunk_Header {
public:
    bool Process(int iFileHandle) const;

    int m_iNumberOfSounds;                      // 0x10
    unsigned int m_uSBSFlags;                   // 0x14
};
typedef char AsuraChunkStreamingBackgroundSoundSize[sizeof(Asura_Chunk_StreamingBackgroundSound) == 24 ? 1 : -1];

// Saved streaming background sound chunk; chunk header only.
class Asura_Chunk_StreamingBackgroundSound_InGame : public Asura_Chunk_Header {
public:
    bool Process(const char *pcChunkBuffer) const;
    static void Create(Asura_ProtoSaveBlock *pxSaveBlock);
};

#endif
