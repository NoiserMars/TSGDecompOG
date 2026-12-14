// Activatable client entity. Activate / deactivate switch it on and off, trigger / un-trigger only reach it while
// active, destruct destroys it. Chunk versions 3+ carry server-entity data the client skips.
// NOTE: the file also defines Asura_ClientEntity_ActivatableWithPosition, which the game never uses; only its
// SetAsDestroyed entry survives, because Asura_ClientEntity_StartPoint's vtable shares it.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ClientEntity_Activatable.h"
#include "Asura_Entity_Server.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Message.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// The four activation hooks are empty in the base class.
inline void Asura_ClientEntity_Activatable::OnActivation() {}
inline void Asura_ClientEntity_Activatable::OnDeactivation() {}
inline void Asura_ClientEntity_Activatable::OnTrigger() {}
inline void Asura_ClientEntity_Activatable::OnUnTrigger() {}

Asura_ClientEntity_Activatable::Asura_ClientEntity_Activatable(unsigned int uGuid, const char *&pcChunkBuffer)
    : Asura_Entity_Client(uGuid)
{
    int iVersion = *(const int *)pcChunkBuffer;
    pcChunkBuffer += sizeof(int);
    if (iVersion >= 3)
        Asura_Entity_Server::SkipDataInChunkBuffer(pcChunkBuffer);
    unsigned int uActive = *(const unsigned int *)pcChunkBuffer;
    pcChunkBuffer += sizeof(unsigned int);
    m_bActive = uActive != 0;
}

Asura_ClientEntity_Activatable::Asura_ClientEntity_Activatable(unsigned int uGuid)
    : Asura_Entity_Client(uGuid)
{
    m_bActive = false;
}

void Asura_ClientEntity_Activatable::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    int iVersion;
    xStream >> iVersion;
    if (iVersion >= 3)
        Asura_Entity_Server::SkipDataInChunkStream(xStream);
    unsigned int uActive;
    xStream >> uActive;
    m_bActive = uActive != 0;
}

bool Asura_ClientEntity_Activatable::HandleMessage(const Asura_Message *pxMessage)
{
    if (IsDestroyed())
        return true;
    if (pxMessage) {
        switch (pxMessage->m_usMsgID) {
        case ASURA_MSG_DESTRUCT:
            OnDestruction();
            m_bActive = false;
            return true;
        case ASURA_MSG_ACTIVATE:
            if (!m_bActive) {
                OnActivation();
                m_bActive = true;
            }
            return true;
        case ASURA_MSG_DEACTIVATE:
            if (m_bActive) {
                OnDeactivation();
                m_bActive = false;
            }
            return true;
        case ASURA_MSG_TRIGGER:
            if (m_bActive)
                OnTrigger();
            return true;
        case ASURA_MSG_UNTRIGGER:
            if (m_bActive)
                OnUnTrigger();
            return true;
        }
    }
    return false;
}

void Asura_ClientEntity_Activatable::OnDestruction()
{
    SetAsDestroyed();
}

// Asura_ClientEntity_ActivatableWithPosition's destructor and position setter.
Asura_ClientEntity_ActivatableWithPosition::~Asura_ClientEntity_ActivatableWithPosition()
{
}

void Asura_ClientEntity_ActivatableWithPosition::SetPositionAndOrientation(const Asura_Vector_3 &xPosition,
                                                                           const Asura_Matrix_3x3 &xOrientation)
{
    m_xPosition = xPosition;
    m_xOrientation = xOrientation;
}
