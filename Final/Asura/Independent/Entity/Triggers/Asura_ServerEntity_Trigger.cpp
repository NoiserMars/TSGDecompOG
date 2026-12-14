// Server trigger: activatable server entity with five static message blocks (activation, deactivation, trigger,
// destruction, un-trigger; 0xffff = none), sent from its own guid when the matching hook runs. While active, Update
// fires OnTrigger / OnUnTrigger from the derived class's IsTriggered / IsUnTriggered.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ServerEntity_Trigger.h"
#include "Asura_StaticMessage_System.h"
#include "Asura_Chunk_Stream.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_ServerEntity_Trigger::Asura_ServerEntity_Trigger(unsigned int uGuid)
    : Asura_ServerEntity_Activatable(uGuid)
{
    for (int i = 0; i < 5; i++)
        MessageBlock[i] = 0xffff;
    SetNeverUpdateClient();
}

Asura_ServerEntity_Trigger::Asura_ServerEntity_Trigger(unsigned int guid, const char *&pcChunkBuffer)
    : Asura_ServerEntity_Activatable(guid, pcChunkBuffer)
{
    int iVersion = *(const int *)pcChunkBuffer;
    pcChunkBuffer += sizeof(int);
    if (iVersion <= 2) {
        for (int i = 0; i < 4; i++) {
            MessageBlock[i] = *(const unsigned short *)pcChunkBuffer;
            pcChunkBuffer += sizeof(unsigned short);
        }
        MessageBlock[4] = 0xffff;
        if (iVersion == 1) {
            unsigned int uActive = *(const unsigned int *)pcChunkBuffer;
            pcChunkBuffer += sizeof(unsigned int);
            m_bActive = uActive != 0;
            if (uActive)
                SetNeverUpdates(false);
            else
                SetNeverUpdates(true);
        }
    } else {
        for (int i = 0; i < 5; i++) {
            MessageBlock[i] = *(const unsigned short *)pcChunkBuffer;
            pcChunkBuffer += sizeof(unsigned short);
        }
        if (iVersion >= 4)
            pcChunkBuffer += sizeof(unsigned short);
    }
    SetNeverUpdateClient();
}

void Asura_ServerEntity_Trigger::Update()
{
    if (IsDestroyed())
        return;
    if (IsActive()) {
        if (IsTriggered())
            OnTrigger();
        else if (IsUnTriggered())
            OnUnTrigger();
    }
}

void Asura_ServerEntity_Trigger::OnActivation()
{
    Asura_ServerEntity_Activatable::OnActivation();
    if (MessageBlock[0] != 0xffff)
        Asura_StaticMessage_System::s_xHandler.SendMessages(MessageBlock[0], Guid, 0.0f);
    Reset();
}

void Asura_ServerEntity_Trigger::OnDeactivation()
{
    Asura_ServerEntity_Activatable::OnDeactivation();
    if (MessageBlock[1] != 0xffff)
        Asura_StaticMessage_System::s_xHandler.SendMessages(MessageBlock[1], Guid, 0.0f);
}

void Asura_ServerEntity_Trigger::OnTrigger()
{
    if (MessageBlock[2] != 0xffff)
        Asura_StaticMessage_System::s_xHandler.SendMessages(MessageBlock[2], Guid, 0.0f);
}

void Asura_ServerEntity_Trigger::OnDestruction()
{
    if (MessageBlock[3] != 0xffff)
        Asura_StaticMessage_System::s_xHandler.SendMessages(MessageBlock[3], Guid, 0.0f);
    Asura_ServerEntity_Activatable::OnDestruction();
}

void Asura_ServerEntity_Trigger::OnUnTrigger()
{
    if (MessageBlock[4] != 0xffff)
        Asura_StaticMessage_System::s_xHandler.SendMessages(MessageBlock[4], Guid, 0.0f);
}

int Asura_ServerEntity_Trigger::GetChunkBufferSize()
{
    return Asura_ServerEntity_Activatable::GetChunkBufferSize() + 16;
}

void Asura_ServerEntity_Trigger::FillInChunkBuffer(char *&chunkBuffer)
{
    Asura_ServerEntity_Activatable::FillInChunkBuffer(chunkBuffer);
    *(int *)chunkBuffer = 4;
    chunkBuffer += sizeof(int);
    for (int i = 0; i < 5; i++) {
        *(unsigned short *)chunkBuffer = MessageBlock[i];
        chunkBuffer += sizeof(unsigned short);
    }
    *(unsigned short *)chunkBuffer = 0;
    chunkBuffer += sizeof(unsigned short);
}

void Asura_ServerEntity_Trigger::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    Asura_ServerEntity_Activatable::WriteToChunkStream(xStream);
    xStream << 4;
    for (int i = 0; i < 5; i++)
        xStream << MessageBlock[i];
    xStream.WritePadding((4 - xStream.GetChunkSize()) & 3, Asura_Chunk_Stream::s_ucPaddingValue);
}

void Asura_ServerEntity_Trigger::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    Asura_ServerEntity_Activatable::ReadFromChunkStream(xStream);
    int version;
    xStream >> version;
    for (int i = 0; i < 5; i++)
        xStream >> MessageBlock[i];
    xStream.SkipPadding((4 - xStream.GetChunkSize()) & 3);
}
