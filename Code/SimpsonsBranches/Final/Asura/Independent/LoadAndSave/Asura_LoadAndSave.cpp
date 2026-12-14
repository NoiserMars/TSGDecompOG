// Load / save. SaveToBuffer: project header, in-game static messages, one entity chunk per live server entity (walks
// the server list's classified half), then in-game music, streaming-sound, dialogue and attractor state, project data,
// terminator. LoadFromBuffer checks the "Asura" tag, optionally resets the in-game systems, dispatches each chunk by
// its four-character code (each word read byte-reversed: 'ENTI', 'MMUG', 'SBIG', 'SMGM', 'DLIG', 'ATIG') and hands
// the rest to the project loader.
#include "Asura_MemoryManagement_System.h"
#include "Asura_LoadAndSave.h"
#include "Asura_ProtoSaveBlock.h"
#include "Asura_CombinedList.h"
#include "Asura_Chunk_Entity.h"
#include "Asura_Chunk_StaticMessages.h"
#include "Asura_Chunk_MetaMusic.h"
#include "Asura_Chunk_StreamingBackgroundSound.h"
#include "Asura_Chunk_Dialogue.h"
#include "Asura_Chunk_Attractors.h"
#include "Asura_Chunk_Loaders.h"
#include "Asura_Entity_System.h"
#include "Asura_StaticMessage_System.h"
#include "Asura_Decal_System.h"
#include "Asura_PFX_Effect.h"
#include "Asura_Dialogue.h"
#include "Asura_Dialogue_System.h"
#include "Asura_Dynamics_System.h"
#include "MSL_string.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

bool Asura_LoadAndSave::SaveToBuffer(Asura_ProtoSaveBlock &xSaveBlock)
{
    Project_AddHeader(xSaveBlock);
    Asura_Chunk_StaticMessages_InGame::Create(xSaveBlock);
    for (Asura_Classified_List_It<Asura_Entity_Server> xIterator(&Asura_Entity_Server::s_xList.m_xClassifiedList);
         !xIterator.Done(); xIterator.Next()) {
        Asura_Entity_Server *pxEntity = xIterator.GetCurrent();
        if (!pxEntity->IsDestroyed())
            Asura_Chunk_Entity::Create(pxEntity, xSaveBlock);
    }
    Asura_Chunk_MetaMusic_Ingame_State::Create(xSaveBlock);
    Asura_Chunk_StreamingBackgroundSound_InGame::Create(&xSaveBlock);
    Asura_Chunk_Dialogue_InGame::Create(&xSaveBlock);
    Asura_Chunk_Attractors_InGame::Create(&xSaveBlock);
    if (!Project_SaveToBuffer(xSaveBlock))
        return false;
    xSaveBlock.AddAsuraTerminator();
    return true;
}

static inline void ResetBeforeLoad()
{
    Asura_Entity_System::Reset();
    Asura_StaticMessage_System::ResetDelayedMessages();
    Asura_Decal_System::Reset();
    Asura_PFX_System::ClearAllEffects();
    Asura_Dialogue_Storage::s_xHandler.ResetInGameState();
    Asura_Dialogue_System::StopAll();
    Asura_Dynamics_System::Reset();
    Asura_LoadAndSave::Project_ResetBeforeLoad();
}

template <class T> static inline void ProcessChunk(const Asura_Chunk_Header *pxChunk, const char *&pcChunkBuffer)
{
    pcChunkBuffer += sizeof(T) - sizeof(int);
    static_cast<const T *>(pxChunk)->Process(pcChunkBuffer);
    pcChunkBuffer += pxChunk->Size - sizeof(T);
}

bool Asura_LoadAndSave::LoadFromBuffer(const Asura_ProtoSaveBlock &xSaveBlock, bool bResetBeforeLoad)
{
    const char *pcChunkBuffer = xSaveBlock.m_pcStart;
    if (strnicmp(pcChunkBuffer, "Asura   ", 5))
        return false;
    pcChunkBuffer += 8;
    if (bResetBeforeLoad)
        ResetBeforeLoad();
    const Asura_Chunk_Header *pxChunk = (const Asura_Chunk_Header *)pcChunkBuffer;
    pcChunkBuffer += sizeof(int);
    while (pxChunk->ID) {
        switch (pxChunk->ID) {
        case ASURA_CHUNK_ENTITY:
            ProcessChunk<Asura_Chunk_Entity>(pxChunk, pcChunkBuffer);
            break;
        case ASURA_CHUNK_METAMUSIC_INGAME:
            ProcessChunk<Asura_Chunk_MetaMusic_Ingame_State>(pxChunk, pcChunkBuffer);
            break;
        case ASURA_CHUNK_STREAMINGBACKGROUNDSOUND_INGAME:
            ProcessChunk<Asura_Chunk_StreamingBackgroundSound_InGame>(pxChunk, pcChunkBuffer);
            break;
        case ASURA_CHUNK_STATICMESSAGES_INGAME:
            ProcessChunk<Asura_Chunk_StaticMessages_InGame>(pxChunk, pcChunkBuffer);
            break;
        case ASURA_CHUNK_DIALOGUE_INGAME:
            ProcessChunk<Asura_Chunk_Dialogue_InGame>(pxChunk, pcChunkBuffer);
            break;
        case ASURA_CHUNK_ATTRACTORS_INGAME:
            ProcessChunk<Asura_Chunk_Attractors_InGame>(pxChunk, pcChunkBuffer);
            break;
        default:
            if (!Project_LoadFromBuffer(pxChunk, pcChunkBuffer))
                return false;
            break;
        }
        pxChunk = (const Asura_Chunk_Header *)pcChunkBuffer;
        pcChunkBuffer += sizeof(int);
    }
    return true;
}
