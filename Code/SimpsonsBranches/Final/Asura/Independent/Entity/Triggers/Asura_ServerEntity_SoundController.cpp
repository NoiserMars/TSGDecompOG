// Server sound controller (classification 14). Relays a phonon's activation, deactivation and triggering to its clients
// as messages 3 / 4 / 5.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ServerEntity_SoundController.h"
#include "Asura_Network.h"
#include "Asura_Message.h"
#include "Asura_Entity_Classification.h"
#include "Asura_Guid.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

template <> inline Asura_Hashed_List<Asura_ServerEntity_SoundController>::Asura_Hashed_List(
    const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Asura_ServerEntity_SoundController> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Asura_ServerEntity_SoundController>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

Asura_Hashed_List<Asura_ServerEntity_SoundController> Asura_ServerEntity_SoundController::s_xList;

Asura_ServerEntity_SoundController::Asura_ServerEntity_SoundController(unsigned int uGuid, const char *&pcChunkBuffer)
    : Asura_ServerEntity_Activatable(uGuid, pcChunkBuffer)
{
    Classification = AsuraEntityClass_SoundController;
    pcChunkBuffer += sizeof(int);
    m_uPhononGuid = *(const unsigned int *)pcChunkBuffer;
    pcChunkBuffer += sizeof(unsigned int);
    s_xList.AddToList(this);
}

Asura_ServerEntity_SoundController::~Asura_ServerEntity_SoundController()
{
    s_xList.RemoveFromList(this);
}

int Asura_ServerEntity_SoundController::GetChunkBufferSize()
{
    int iChunkSize = Asura_ServerEntity_Activatable::GetChunkBufferSize();
    iChunkSize += 8;
    return iChunkSize;
}

void Asura_ServerEntity_SoundController::FillInChunkBuffer(char *&pcChunkBuffer)
{
    Asura_ServerEntity_Activatable::FillInChunkBuffer(pcChunkBuffer);
    *(int *)pcChunkBuffer = 0;
    pcChunkBuffer += sizeof(int);
    *(unsigned int *)pcChunkBuffer = m_uPhononGuid;
    pcChunkBuffer += sizeof(unsigned int);
}

bool Asura_ServerEntity_SoundController::HandleMessage(const Asura_Message *pxMessage)
{
    if (IsDestroyed())
        return true;
    if (pxMessage) {
        switch (pxMessage->m_usMsgID) {
        default:
            return Asura_ServerEntity_Activatable::HandleMessage(pxMessage);
        case ASURA_MSG_TRIGGER:
            if (!IsActive()) {
                m_bActive = true;
                SetNeverUpdates(false);
            }
            OnTrigger();
            return true;
        }
    }
    return false;
}

void Asura_ServerEntity_SoundController::OnActivation()
{
    Asura_Message *pxMessage = Asura_Network::CreateMessage(ASURA_MSG_ACTIVATE, 0, 0, 0);
    Send(pxMessage, ASURA_GUID_MY_CLIENT_ENTITIES);
}

void Asura_ServerEntity_SoundController::OnDeactivation()
{
    Asura_Message *pxMessage = Asura_Network::CreateMessage(ASURA_MSG_DEACTIVATE, 0, 0, 0);
    Send(pxMessage, ASURA_GUID_MY_CLIENT_ENTITIES);
}

void Asura_ServerEntity_SoundController::OnTrigger()
{
    Asura_Message *pxMessage = Asura_Network::CreateMessage(ASURA_MSG_TRIGGER, 0, 0, 0);
    Send(pxMessage, ASURA_GUID_MY_CLIENT_ENTITIES);
}
