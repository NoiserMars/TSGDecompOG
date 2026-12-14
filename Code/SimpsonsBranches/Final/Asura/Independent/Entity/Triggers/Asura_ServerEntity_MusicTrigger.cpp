// Music trigger: plays its track (message 114 to address 8) with its fade time, looping flag and volume (x128,
// rounded, clamped to a byte). Chunk version 1 adds the flags (default 1, looping), version 2 the volume (default
// 1.0f); the writer always writes version 2.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ServerEntity_MusicTrigger.h"
#include "Asura_Music_System.h"
#include "Asura_Maths.h"
#include "Asura_Message.h"
#include "Asura_Network.h"
#include "Asura_Guid.h"
#include "Asura_Entity_Classification.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Default ctor: half-second fade, full volume. Never used by the game.
Asura_ServerEntity_MusicTrigger::Asura_ServerEntity_MusicTrigger() : Asura_ServerEntity_Activatable(0)
{
    m_fFadeTime = 0.5f;
    m_fVolume = 1.0f;
}

Asura_ServerEntity_MusicTrigger::Asura_ServerEntity_MusicTrigger(unsigned int uGuid, const char *&pcChunkBuffer)
    : Asura_ServerEntity_Activatable(uGuid, pcChunkBuffer)
{
    Classification = AsuraEntityClass_MusicTrigger;
    int iVersion = *(const int *)pcChunkBuffer;
    pcChunkBuffer += sizeof(int);
    m_iMusicTrack = *(const int *)pcChunkBuffer;
    pcChunkBuffer += sizeof(int);
    m_fFadeTime = *(const float *)pcChunkBuffer;
    pcChunkBuffer += sizeof(float);
    if (iVersion >= 1) {
        m_uFlags = *(const unsigned int *)pcChunkBuffer;
        pcChunkBuffer += sizeof(unsigned int);
    } else {
        m_uFlags = ASURA_MUSICTRIGGER_FLAG_LOOPING;
    }
    if (iVersion >= 2) {
        m_fVolume = *(const float *)pcChunkBuffer;
        pcChunkBuffer += sizeof(float);
    } else {
        m_fVolume = 1.0f;
    }
}

void Asura_ServerEntity_MusicTrigger::OnTrigger()
{
    Asura_Message *pxMessage = Asura_Network::CreateMessage(ASURA_MSG_MUSICSYSTEM_PLAY, sizeof(Asura_MsgData_MusicSystem_Play), 0, 0);
    Asura_MsgData_MusicSystem_Play *pxData = (Asura_MsgData_MusicSystem_Play *)pxMessage->m_pData;
    pxData->m_fFadeTime = m_fFadeTime;
    pxData->m_ucMusicTrack = m_iMusicTrack;
    pxData->m_ucLooping = m_uFlags & ASURA_MUSICTRIGGER_FLAG_LOOPING;
    float fVolume = 128.0f * m_fVolume;
    pxData->m_ucVolume = Asura_Maths::ClampToRange((int)(fVolume > 0.0f ? 0.5f + fVolume : fVolume - 0.5f), 0, 255);
    pxMessage->To = ASURA_GUID_ALL_CLIENTMACHINES;
    pxMessage->From = Guid;
    Asura_Network::Send(pxMessage, true, true);
}

int Asura_ServerEntity_MusicTrigger::GetChunkBufferSize()
{
    return Asura_ServerEntity_Activatable::GetChunkBufferSize() + 5 * sizeof(int);
}

void Asura_ServerEntity_MusicTrigger::FillInChunkBuffer(char *&pcChunkBuffer)
{
    Asura_ServerEntity_Activatable::FillInChunkBuffer(pcChunkBuffer);
    *(int *)pcChunkBuffer = 2;
    pcChunkBuffer += sizeof(int);
    *(int *)pcChunkBuffer = m_iMusicTrack;
    pcChunkBuffer += sizeof(int);
    *(float *)pcChunkBuffer = m_fFadeTime;
    pcChunkBuffer += sizeof(float);
    *(unsigned int *)pcChunkBuffer = m_uFlags;
    pcChunkBuffer += sizeof(unsigned int);
    *(float *)pcChunkBuffer = m_fVolume;
    pcChunkBuffer += sizeof(float);
}
