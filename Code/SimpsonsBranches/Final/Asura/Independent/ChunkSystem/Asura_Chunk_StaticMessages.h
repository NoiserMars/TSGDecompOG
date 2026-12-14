#ifndef ASURA_CHUNK_STATICMESSAGES_H
#define ASURA_CHUNK_STATICMESSAGES_H

// The static message chunks: the level's static messages and their in-game saved state.
#include "Asura_Chunk_Attractors.h"   // Asura_Chunk_Header

class Asura_StaticMessage;

// Static message chunk. Message block count follows the header; the flag says whether each message carries tools
// data.
class Asura_Chunk_StaticMessages : public Asura_Chunk_Header {
public:
    enum ChunkFlags {
        ChunkFlag_HasToolsData = 1
    };

    bool Process(int iFileHandle);
    static void ReadSingleMessageFromChunkStream(int iVersion, Asura_Chunk_Stream &xStream,
                                                 Asura_StaticMessage *pxMessage, bool bHasToolsData);

    int NumberOfMessageBlocks; // 0x10
};
typedef char AsuraChunkStaticMessagesSize[sizeof(Asura_Chunk_StaticMessages) == 20 ? 1 : -1];

// In-game static message chunk, written / read by the save and load code. Chunk header only.
class Asura_ProtoSaveBlock;
class Asura_Chunk_StaticMessages_InGame : public Asura_Chunk_Header {
public:
    bool Process(const char *pcChunkBuffer) const;
    bool Process(Asura_Chunk_Stream &xStream) const;
    static void Create(Asura_Chunk_Stream &xStream);
    static void Create(Asura_ProtoSaveBlock &xSaveBlock);
};

#endif
