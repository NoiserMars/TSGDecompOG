// FMV trigger (classification 28): plays its FMV when triggered. Chunk: version word (0, unread), platform flags, FMV
// name (string padded to whole words, or the word 0x00ffff00 if none). GetChunkBufferSize first turns an empty name
// into "" so it gets stored as a string.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ServerEntity_FMVTrigger.h"
#include "Asura_Entity_Classification.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Writes a string padded to whole words (or the 0x00ffff00 marker if none); returns the advanced pointer.
static inline char *WriteChunkString(char *pcBuffer, const Asura_String &xString)
{
    if (xString.Buffer) {
        int iWords = xString.MemoryAllocatedInBytes == 0 ? 1 : (xString.MemoryAllocatedInBytes + 3) / 4;
        for (int i = 0; i < iWords; i++)
            ((int *)pcBuffer)[i] = 0;
        strcpy(pcBuffer, xString.Buffer);
        return pcBuffer + iWords * 4;
    }
    *(unsigned int *)pcBuffer = 0x00ffff00;
    return pcBuffer + sizeof(unsigned int);
}

Asura_ServerEntity_FMVTrigger::Asura_ServerEntity_FMVTrigger(unsigned int uGuid, const char *&pcChunkBuffer)
    : Asura_ServerEntity_Trigger(uGuid, pcChunkBuffer)
{
    Classification = AsuraEntityClass_FMVTrigger;
    pcChunkBuffer += sizeof(int);
    m_uFlags = *(const unsigned int *)pcChunkBuffer;
    pcChunkBuffer += sizeof(unsigned int);
    if (*(const unsigned int *)pcChunkBuffer == 0x00ffff00)
        m_xFMVName.Clear();
    else
        m_xFMVName = pcChunkBuffer;
    pcChunkBuffer += (m_xFMVName.MemoryAllocatedInBytes == 0 ? 1 : (m_xFMVName.MemoryAllocatedInBytes + 3) / 4) * 4;
}

void Asura_ServerEntity_FMVTrigger::OnTrigger()
{
    PlatformProject_PlayFMV();
    Asura_ServerEntity_Trigger::OnTrigger();
}

int Asura_ServerEntity_FMVTrigger::GetChunkBufferSize()
{
    if (m_xFMVName.Buffer ? *m_xFMVName.Buffer == 0 : true)
        m_xFMVName = "";
    int iChunkSize = Asura_ServerEntity_Trigger::GetChunkBufferSize() + 8;
    iChunkSize += (m_xFMVName.MemoryAllocatedInBytes == 0 ? 1 : (m_xFMVName.MemoryAllocatedInBytes + 3) / 4) * 4;
    return iChunkSize;
}

void Asura_ServerEntity_FMVTrigger::FillInChunkBuffer(char *&pcChunkBuffer)
{
    Asura_ServerEntity_Trigger::FillInChunkBuffer(pcChunkBuffer);
    *(int *)pcChunkBuffer = 0;
    pcChunkBuffer += sizeof(int);
    *(unsigned int *)pcChunkBuffer = m_uFlags;
    pcChunkBuffer += sizeof(unsigned int);
    pcChunkBuffer = WriteChunkString(pcChunkBuffer, m_xFMVName);
}
