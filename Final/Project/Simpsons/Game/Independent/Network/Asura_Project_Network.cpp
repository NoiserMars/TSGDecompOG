// Project network hooks. No bots, and every message is sent to and handled on every client.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Network.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

bool Asura_Network::Project_IsBotConnected(unsigned int uMachine)
{
    return false;
}

bool Asura_Network::Project_ShouldMessageBeSentToClient(const Asura_Message *pxMessage, unsigned int uClient)
{
    return true;
}

bool Asura_Network::Project_ShouldMessageBeHandledOnClient(const Asura_Message *pxMessage)
{
    return true;
}
