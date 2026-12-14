#ifndef ASURA_CHUNK_ENTITY_H
#define ASURA_CHUNK_ENTITY_H
// Entity chunk: one level entity's GUID and classification, then its server and client data.
#include "Asura_Chunk_Attractors.h"   // Asura_Chunk_Header

class Asura_Entity_Server;
class Asura_ProtoSaveBlock;

// Per-entity chunk header. Flags mark a client-only or server-only chunk; Process skips the part that doesn't apply.
class Asura_Chunk_Entity : public Asura_Chunk_Header {
public:
    enum ChunkFlags {
        ChunkFlag_ClientOnly = 1,
        ChunkFlag_ServerOnly = 2
    };
    enum {
        CURRENT_CHUNK_VERSION = 0
    };

    bool Process(const char *pcChunkBuffer) const;
    bool Process(int iFileHandle) const;
    // The project's own readers.
    bool Project_Process(const char *pcChunkBfr) const;
    bool Project_ProcessClientEntities(const char *pcChunkBfr) const;
    static void Create(Asura_Entity_Server *entity, Asura_ProtoSaveBlock &saveBlock);
    unsigned int Guid;             // 0x10
    unsigned short Classification; // 0x14
};
typedef char AsuraChunkEntitySize[sizeof(Asura_Chunk_Entity) == 24 ? 1 : -1];

// Editor-only entity data (GUID and position); the game never reads it.
class Asura_Chunk_Entity_ToolsData : public Asura_Chunk_Header {
public:
    bool Process(int) const;
    unsigned int Guid;                          // 0x10
    Asura_Vector_3 Position;                    // 0x14
};
typedef char AsuraChunkEntityToolsDataSize[sizeof(Asura_Chunk_Entity_ToolsData) == 32 ? 1 : -1];

#endif
