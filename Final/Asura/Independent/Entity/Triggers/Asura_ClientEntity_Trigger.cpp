// Trigger, client half. Joins the updateable list and keeps the five static message blocks (activation, deactivation,
// trigger, destruction, un-trigger; 0xffff = none). Sends them from its own guid only when the derived class's
// SendMessagesOnClient allows it.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ClientEntity_Trigger.h"
#include "Asura_StaticMessage_System.h"
#include "Asura_Chunk_Stream.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_ClientEntity_Trigger::Asura_ClientEntity_Trigger(unsigned int uGuid)
    : Asura_ClientEntity_Activatable(uGuid)
{
    AddToUpdateableList();
    for (int i = 0; i < 5; i++)
        MessageBlock[i] = 0xffff;
}

Asura_ClientEntity_Trigger::Asura_ClientEntity_Trigger(unsigned int uGuid, const char *&pcChunkBuffer)
    : Asura_ClientEntity_Activatable(uGuid, pcChunkBuffer)
{
    AddToUpdateableList();
    pcChunkBuffer += sizeof(int);
    for (int i = 0; i < 5; i++) {
        MessageBlock[i] = *(const unsigned short *)pcChunkBuffer;
        pcChunkBuffer += sizeof(unsigned short);
    }
    pcChunkBuffer += sizeof(unsigned short);
}

void Asura_ClientEntity_Trigger::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    Asura_ClientEntity_Activatable::ReadFromChunkStream(xStream);
    int iVersion;
    xStream >> iVersion;
    for (int i = 0; i < 5; i++)
        xStream >> MessageBlock[i];
    xStream.SkipPadding((4 - xStream.GetChunkSize()) & 3);
}

Asura_ClientEntity_Trigger::~Asura_ClientEntity_Trigger()
{
    RemoveFromUpdateableList(true);
}

void Asura_ClientEntity_Trigger::Update()
{
    if (IsDestroyed())
        return;
    if (m_bActive) {
        if (IsTriggered())
            OnTrigger();
        else if (IsUnTriggered())
            OnUnTrigger();
    }
}

void Asura_ClientEntity_Trigger::OnActivation()
{
    if (SendMessagesOnClient() && MessageBlock[0] != 0xffff)
        Asura_StaticMessage_System::s_xHandler.SendMessages(MessageBlock[0], Guid, 0.0f);
    Reset();
}

void Asura_ClientEntity_Trigger::OnDeactivation()
{
    if (SendMessagesOnClient() && MessageBlock[1] != 0xffff)
        Asura_StaticMessage_System::s_xHandler.SendMessages(MessageBlock[1], Guid, 0.0f);
}

void Asura_ClientEntity_Trigger::OnTrigger()
{
    if (SendMessagesOnClient() && MessageBlock[2] != 0xffff)
        Asura_StaticMessage_System::s_xHandler.SendMessages(MessageBlock[2], Guid, 0.0f);
}

void Asura_ClientEntity_Trigger::OnDestruction()
{
    if (SendMessagesOnClient() && MessageBlock[3] != 0xffff)
        Asura_StaticMessage_System::s_xHandler.SendMessages(MessageBlock[3], Guid, 0.0f);
    Asura_ClientEntity_Activatable::OnDestruction();
}

void Asura_ClientEntity_Trigger::OnUnTrigger()
{
    if (SendMessagesOnClient() && MessageBlock[4] != 0xffff)
        Asura_StaticMessage_System::s_xHandler.SendMessages(MessageBlock[4], Guid, 0.0f);
}
