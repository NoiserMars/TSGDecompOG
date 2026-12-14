// Wii network platform layer. No network on Wii: every hook is empty, the server always starts, latency is zero, and
// the platform handles no messages.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Network.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

void Asura_Network::PlatformInitialise()
{
}

void Asura_Network::PlatformShutdown()
{
}

void Asura_Network::PlatformUpdate()
{
}

void Asura_Network::PlatformStartClient(const char *szIPAddressToConnectTo)
{
}

void Asura_Network::PlatformStopClient()
{
}

bool Asura_Network::PlatformStartServer()
{
    return true;
}

void Asura_Network::PlatformStopServer()
{
}

void Asura_Network::Platform_SendMessageToServer(const Asura_Message *pxMessage)
{
}

void Asura_Network::Platform_SendMessageToClientMachine(const Asura_Message *pxMessage, int iMachine)
{
}

void Asura_Network::Platform_LockMessageQueue()
{
}

void Asura_Network::Platform_UnlockMessageQueue()
{
}

float Asura_Network::Platform_GetLatency()
{
    return 0.0f;
}

void Asura_Network::Platform_EndOfFrame()
{
}

void Asura_Network::Platform_StartGame()
{
}

bool Asura_Network::Platform_ClientMessageHandler(const Asura_Message *pxMessage)
{
    return false;
}

bool Asura_Network::Platform_ServerMessageHandler(const Asura_Message *pxMessage)
{
    return false;
}
