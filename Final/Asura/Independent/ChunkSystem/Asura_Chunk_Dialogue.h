#ifndef ASURA_CHUNK_DIALOGUE_H
#define ASURA_CHUNK_DIALOGUE_H
// The in-game dialogue chunk: the dialogue system's saved state.
#include "Asura_Chunk_Attractors.h"   // Asura_Chunk_Header

class Asura_ProtoSaveBlock;
class Asura_Chunk_Stream;

// Saved dialogue state chunk; nothing beyond the chunk header.
class Asura_Dialogue_Event;
class Asura_Chunk_Dialogue_InGame : public Asura_Chunk_Header {
public:
    bool Process(const char *pcChunkBuffer) const;
    static void Create(Asura_ProtoSaveBlock *pxSaveBlock);
    static void Create(Asura_Chunk_Stream &xStream);
private:
    static bool CountEventsToSaveCallback(unsigned int uHash, Asura_Dialogue_Event **ppxEvent, void *pCount);
    static bool SaveEventCallback(unsigned int uHash, Asura_Dialogue_Event **ppxEvent, void *pStream);
};

// Dialogue event, line and line template chunks, each just the chunk header.
class Asura_Chunk_Dialogue_Event : public Asura_Chunk_Header {
public:
    bool Process(Asura_Chunk_Stream &xStream) const;
    bool Process(int iFileHandle) const;
};

class Asura_Chunk_Dialogue_Line : public Asura_Chunk_Header {
public:
    bool Process(Asura_Chunk_Stream &xStream) const;
    bool Process(int iFileHandle) const;
};

class Asura_Chunk_Dialogue_Line_Template : public Asura_Chunk_Header {
public:
    bool Process(Asura_Chunk_Stream &xStream) const;
    bool Process(int iFileHandle) const;
};

#endif
