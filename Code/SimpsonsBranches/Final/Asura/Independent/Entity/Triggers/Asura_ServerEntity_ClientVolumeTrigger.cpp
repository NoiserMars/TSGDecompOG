// Server client volume trigger (classification 40). Chunk data = the advanced trigger's + one reserved word (written
// as 0, skipped on load). Activation / deactivation tell the clients with messages 3 / 4 addressed to 2.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ServerEntity_ClientVolumeTrigger.h"
#include "Asura_Message.h"
#include "Asura_Network.h"
#include "Asura_Entity_Classification.h"
#include "Asura_Guid.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_ServerEntity_ClientVolumeTrigger::Asura_ServerEntity_ClientVolumeTrigger(unsigned int uGuid, const char *&pcChunkBuffer)
    : Asura_ServerEntity_AdvancedVolumeTrigger(uGuid, pcChunkBuffer)
{
    Classification = AsuraEntityClass_ClientVolumeTrigger;
    pcChunkBuffer += sizeof(int);
}

void Asura_ServerEntity_ClientVolumeTrigger::OnActivation()
{
    Asura_Message *pxMessage = Asura_Network::CreateMessage(ASURA_MSG_ACTIVATE, 0, 0, 0);
    pxMessage->To = ASURA_GUID_MY_CLIENT_ENTITIES;
    pxMessage->From = Guid;
    Asura_Network::Send(pxMessage, true, true);
}

void Asura_ServerEntity_ClientVolumeTrigger::OnDeactivation()
{
    Asura_Message *pxMessage = Asura_Network::CreateMessage(ASURA_MSG_DEACTIVATE, 0, 0, 0);
    pxMessage->To = ASURA_GUID_MY_CLIENT_ENTITIES;
    pxMessage->From = Guid;
    Asura_Network::Send(pxMessage, true, true);
}

int Asura_ServerEntity_ClientVolumeTrigger::GetChunkBufferSize()
{
    return Asura_ServerEntity_AdvancedVolumeTrigger::GetChunkBufferSize() + sizeof(int);
}

void Asura_ServerEntity_ClientVolumeTrigger::FillInChunkBuffer(char *&pcChunkBuffer)
{
    Asura_ServerEntity_AdvancedVolumeTrigger::FillInChunkBuffer(pcChunkBuffer);
    *(int *)pcChunkBuffer = 0;
    pcChunkBuffer += sizeof(int);
}
