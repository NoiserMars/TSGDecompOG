// Project save data: the player-upgrade and game-stats chunks ("plug" and "stat", four-character codes stored
// byte-reversed). No header of its own. The 12 bytes skipped before each loaded chunk's stream are the saved
// chunk's header words.
#include "Asura_MemoryManagement_System.h"
#include "Asura_LoadAndSave.h"
#include "Asura_Chunk_Stream.h"
#include "Simp_Chunk_Loaders.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

bool Asura_LoadAndSave::Project_AddHeader(Asura_ProtoSaveBlock &xBlock)
{
    return true;
}

bool Asura_LoadAndSave::Project_SaveToBuffer(Asura_ProtoSaveBlock &xBlock)
{
    {
        Asura_Chunk_SaveBlock_Stream xChunkSaveBlockStream(&xBlock);
        Simp_Chunk_PlayerUpgrades::WriteToChunkStream(xChunkSaveBlockStream);
        Simp_Chunk_GameStats::WriteToChunkStream(xChunkSaveBlockStream);
    }
    return true;
}

bool Asura_LoadAndSave::Project_LoadFromBuffer(const Asura_Chunk_Header *pxHeader, const char *&pcData)
{
    switch (pxHeader->ID) {
    case 0x67756c70: {
        pcData += 12;
        Asura_Chunk_ChunkBuffer_Stream xStream(pcData);
        static_cast<const Simp_Chunk_PlayerUpgrades *>(pxHeader)->ReadFromChunkStream(xStream);
        break;
    }
    case 0x74617473: {
        pcData += 12;
        Asura_Chunk_ChunkBuffer_Stream xStream(pcData);
        static_cast<const Simp_Chunk_GameStats *>(pxHeader)->ReadFromChunkStream(xStream);
        break;
    }
    default:
        return false;
    }
    return true;
}

void Asura_LoadAndSave::Project_ResetBeforeLoad()
{
}
