// Player entity. Takes a fresh client guid unless one is forced (999 = none), joins the player list; can announce
// itself with a guaranteed network message (96) carrying its guid.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Entity_Player.h"
#include "Asura_Network.h"
#include "Asura_Message.h"
#include "Asura_Guid.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

template <> inline Asura_Hashed_List<Asura_Entity_Player>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Asura_Entity_Player> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Asura_Entity_Player>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

Asura_Hashed_List<Asura_Entity_Player> Asura_Entity_Player::s_xList;

Asura_Entity_Player::Asura_Entity_Player(unsigned int uForcedGUID, bool bShouldSendPlayerConnectedMsg)
{
    if (uForcedGUID == ASURA_GUID_UNREGISTERED)
        uForcedGUID = Asura_Network::GetNewClientGuid(0);
    Guid = uForcedGUID;
    s_xList.AddToList(this);
    if (bShouldSendPlayerConnectedMsg)
        SendPlayerConnectedMsg();
}

void Asura_Entity_Player::SendPlayerConnectedMsg()
{
    Asura_Message *message = Asura_Network::CreateMessage(ASURA_MSG_PLAYERCONNECTED, 4, 0, 0);
    if (message) {
        *(unsigned int *)message->m_pData = Guid;
        message->To = ASURA_GUID_SERVER;
        message->m_bGuaranteed = true;
        Asura_Network::Send(message, true, true);
    }
}

Asura_Entity_Player::~Asura_Entity_Player()
{
    s_xList.RemoveFromList(this);
}
