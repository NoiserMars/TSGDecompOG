// Network server engine message handler. 128 is forwarded to every client (10 = forward target, 999 = no guid); no
// other engine message cases. Unhandled platform messages go to the project's server handler.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Network.h"
#include "Asura_Message.h"
#include "Asura_Guid.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

void Asura_Network::ServerMessageHandler(const Asura_Message *pxMessage)
{
    switch (pxMessage->m_usMsgID) {
    case ASURA_MSG_SKIP_CUTSCENES:
        Forward(pxMessage, ASURA_GUID_OTHER_PLAYERS_CLIENTMACHINES, ASURA_GUID_UNREGISTERED, false);
        break;
    default:
        if (!Platform_ServerMessageHandler(pxMessage) && s_pfnProject_ServerMessageHandler)
            s_pfnProject_ServerMessageHandler(pxMessage);
        break;
    }
}
