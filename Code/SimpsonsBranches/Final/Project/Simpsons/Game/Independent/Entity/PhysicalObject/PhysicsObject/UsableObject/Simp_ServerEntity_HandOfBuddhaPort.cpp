// Hand of Buddha port: interactive object Lisa uses to get into the Hand of Buddha. Use records the last port
// user, and keeps the Guid if it's Lisa. Destruct message stops Lisa's Hand of Buddha if she's still using it, then
// destroys the port and its clients.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_ServerEntity_HandOfBuddhaPort.h"
#include "Simp_ServerEntity_HandOfBuddha.h"
#include "Simp_ServerEntity_Lisa.h"
#include "Asura_Message.h"
#include "Simp_Entity_Classification.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Virtual bases get the Guid, bounding-box index -1 and an allocated dynamics block. The interactive base gets the
// invalid Guid (999). No Lisa using the port yet.
Simp_ServerEntity_HandOfBuddhaPort::Simp_ServerEntity_HandOfBuddhaPort(unsigned int uGuid)
    : Asura_Entity_Server(uGuid), Asura_ServerEntity_PhysicalObject(-1), Asura_ServerEntity_PhysicsObject(true),
      Simp_ServerEntity_Interactive(999), m_uLisaUser(999)
{
    Classification = SIMP_ENTITYCLASS_HANDOFBUDDHAPORT;
}

Simp_ServerEntity_HandOfBuddhaPort::~Simp_ServerEntity_HandOfBuddhaPort()
{
}

// Records the user as the last port user and uses the port. If the user is Lisa, keeps her Guid.
void Simp_ServerEntity_HandOfBuddhaPort::Use(Simp_ServerEntity_Actor *pxUser)
{
    Simp_ServerEntity_HandOfBuddha::s_uPlayerLastUsedAPortGuid = pxUser->Guid;
    Simp_ServerEntity_Interactive::Use(pxUser);
    Simp_ServerEntity_Lisa *pxLisa = Simp_ServerEntity_Lisa::FindEntity(m_uUser);
    if (pxLisa)
    {
        m_uLisaUser = m_uUser;
    }
}

// Creates a port for the GUID and fills it from the level chunk.
void Simp_ServerEntity_HandOfBuddhaPort::CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr)
{
    Simp_ServerEntity_HandOfBuddhaPort *pxPort = new Simp_ServerEntity_HandOfBuddhaPort(uGUID);
    if (pxPort)
    {
        pxPort->InitialiseFromChunkBuffer(pcChunkBfr);
    }
}

// Destruct stops Lisa's Hand of Buddha if she's still on the port, then destroys the port and its clients. Every
// other message goes to the interactive object.
bool Simp_ServerEntity_HandOfBuddhaPort::HandleMessage(const Asura_Message *pxMessage)
{
    if ((int)pxMessage->m_usMsgID == ASURA_MSG_DESTRUCT)
    {
        Simp_ServerEntity_Lisa *pxLisa = Simp_ServerEntity_Lisa::FindEntity(m_uLisaUser);
        if (pxLisa)
        {
            pxLisa->StopUsingHandOfBuddha();
            m_uLisaUser = 999;
        }
        SetThisAndClientsAsDestroyed();
        MakeDeadByMessage(0);
        return true;
    }

    return Simp_ServerEntity_Interactive::HandleMessage(pxMessage);
}
