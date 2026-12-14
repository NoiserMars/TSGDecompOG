// Entities. Shared base (GUID, classification, destroyed flag), server entity (chunk data, events, client updates)
// and client entity. Server and client entities are kept in combined lists (by GUID and by classification); those
// that update every frame also in their updateable lists.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Entity.h"
#include "Asura_Entity_Server.h"
#include "Asura_Entity_Renderable.h"
#include "Asura_Entity_System.h"
#include "Asura_Entity_PeriodicClientUpdateList.h"
#include "Asura_CombinedList.h"
#include "Asura_Classified_List.h"
#include "Asura_Message.h"
#include "Asura_Network.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_StaticMessage_System.h"
#include "Asura_Guid.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

template <> inline Asura_Hashed_List<Asura_Entity_Server>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Asura_Entity_Server> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Asura_Entity_Server>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}
template <> inline Asura_Hashed_List<Asura_Entity_Client>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Asura_Entity_Client> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Asura_Entity_Client>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

Asura_Combined_List<Asura_Entity_Server> Asura_Entity_Server::s_xList(5);
Asura_Classified_List<Asura_Entity_Server> Asura_Entity_Server::s_xUpdateableList;
Asura_Combined_List<Asura_Entity_Client> Asura_Entity_Client::s_xList(5);
Asura_Classified_List<Asura_Entity_Client> Asura_Entity_Client::s_xUpdateableList;

// No GUID yet (999), no classification, not destroyed.
Asura_Entity::Asura_Entity()
{
    Classification = 0;
    m_uClassificationAndFlags &= ~0x8000;
    Guid = 999;
}

Asura_Entity::~Asura_Entity()
{
    Asura_Entity_System::RemoveFromDestroyList(this);
}

// Marks the entity destroyed (once) and passes it to the entity system's destroy list.
void Asura_Entity::SetAsDestroyed()
{
    if ((m_uClassificationAndFlags >> 15) & 1)
        return;
    m_uClassificationAndFlags |= 0x8000;
    Asura_Entity_System::AddToDestroyList(this);
}

// Sends a message from this entity; to itself if no recipient is given.
void Asura_Entity::Send(Asura_Message *pxMessage, unsigned int uToGuid) const
{
    if (uToGuid == ASURA_GUID_UNREGISTERED)
        uToGuid = Guid;
    pxMessage->To = uToGuid;
    pxMessage->From = Guid;
    Asura_Network::Send(pxMessage, true, true);
}

// The destruct message destroys the entity.
bool Asura_Entity::HandleMessage(const Asura_Message *pxMessage)
{
    if (pxMessage && pxMessage->m_usMsgID == ASURA_MSG_DESTRUCT) {
        SetAsDestroyed();
        return true;
    }
    return false;
}

void Asura_Entity::Update()
{
}

// Takes the given GUID (or the next free one) and joins the server lists.
Asura_Entity_Server::Asura_Entity_Server(unsigned int uGuid) : m_iNumberOfEvents(0), m_pxEvents(0)
{
    if (uGuid == ASURA_GUID_UNREGISTERED)
        Asura_Entity_System::RegisterServerEntity(this, false);
    else
        Guid = uGuid;
    s_xList.AddToList(this);
    Asura_Entity_System::s_xPeriodicClientUpdateList.AddToList(this);
    s_xUpdateableList.AddToList(this);
}

Asura_Entity_Server::~Asura_Entity_Server()
{
    if (!Asura_Entity_System::s_xPeriodicClientUpdateList.RemoveFromList(this))
        Asura_Entity_System::s_xConstantClientUpdateList.RemoveFromList(this);
    if (m_pxEvents)
        delete[] m_pxEvents;
    s_xUpdateableList.RemoveFromList(this);
    s_xList.RemoveFromList(this);
}

// The destruct message destroys the entity and its clients.
bool Asura_Entity_Server::HandleMessage(const Asura_Message *pxMessage)
{
    if (pxMessage && pxMessage->m_usMsgID == ASURA_MSG_DESTRUCT) {
        SetThisAndClientsAsDestroyed();
        return true;
    }
    return Asura_Entity::HandleMessage(pxMessage);
}

void Asura_Entity_Server::SetAlwaysUpdateClient(bool bEnable)
{
    Asura_Entity_System::s_xPeriodicClientUpdateList.SetAlwaysUpdate(this, bEnable);
}

void Asura_Entity_Server::SetNeverUpdateClient()
{
    Asura_Entity_System::s_xPeriodicClientUpdateList.RemoveFromList(this);
}

void Asura_Entity_Server::RequestClientUpdate()
{
    Asura_Entity_System::s_xPeriodicClientUpdateList.UpdateNeeded(this);
}

int Asura_Entity_Server::GetClientUpdateMode() const
{
    return Asura_Entity_System::s_xPeriodicClientUpdateList.GetUpdateMode(Guid);
}

// Takes the entity out of the updateable list, or puts it back.
void Asura_Entity_Server::SetNeverUpdates(bool bNeverUpdates)
{
    if (bNeverUpdates)
        s_xUpdateableList.RemoveFromList(this);
    else if (!s_xUpdateableList.FindEntity(Guid))
        s_xUpdateableList.AddToList(this);
}

// Destroys this entity and tells the clients to destroy theirs.
void Asura_Entity_Server::SetThisAndClientsAsDestroyed()
{
    SetAsDestroyed();
    Asura_Message *pxMessage = Asura_Network::CreateMessage(ASURA_MSG_DESTRUCT, 0, 0, 0);
    if (pxMessage) {
        pxMessage->To = ASURA_GUID_MY_CLIENT_ENTITIES;
        pxMessage->From = Guid;
        pxMessage->UseGuaranteedDelivery();
        Asura_Network::Send(pxMessage, true, true);
    }
}

void Asura_Entity_Server::MakeClientUpdateMessage()
{
}

// Gets the next free client GUID and joins the client list.
Asura_Entity_Client::Asura_Entity_Client()
{
    Asura_Entity_System::RegisterClientEntity(this);
    s_xList.AddToList(this);
}

Asura_Entity_Client::Asura_Entity_Client(unsigned int uGuid)
{
    Guid = uGuid;
    s_xList.AddToList(this);
}

Asura_Entity_Client::~Asura_Entity_Client()
{
    s_xList.RemoveFromList(this);
}

void Asura_Entity_Client::SetAsDestroyed()
{
    Asura_Entity::SetAsDestroyed();
}

bool Asura_Entity_Client::HasRecentlyBeenDestroyed(unsigned int uGuid)
{
    return false;
}

void Asura_Entity_Client::AddToUpdateableList()
{
    s_xUpdateableList.AddToList(this);
}

void Asura_Entity_Client::RemoveFromUpdateableList(const bool bRemoveFromList)
{
    s_xUpdateableList.RemoveFromList(this);
}

// Chunk record: version word, event count, events.
int Asura_Entity_Server::GetChunkBufferSize()
{
    return m_iNumberOfEvents * sizeof(Asura_EventAndMessage) + 8;
}

void Asura_Entity_Server::InitialiseFromChunkBuffer(const char *&pcChunkBuffer)
{
    pcChunkBuffer += 4;
    ReadEventsFromChunkBuffer(pcChunkBuffer);
}

// Reads the event count and the events.
void Asura_Entity_Server::ReadEventsFromChunkBuffer(const char *&pcChunkBuffer)
{
    m_iNumberOfEvents = *(const int *)pcChunkBuffer;
    pcChunkBuffer += 4;
    if (m_iNumberOfEvents) {
        if (m_pxEvents)
            delete[] m_pxEvents;
        m_pxEvents = new Asura_EventAndMessage[m_iNumberOfEvents];
        for (int i = 0; i < m_iNumberOfEvents; i++) {
            m_pxEvents[i] = *(const Asura_EventAndMessage *)pcChunkBuffer;
            pcChunkBuffer += sizeof(Asura_EventAndMessage);
        }
    }
}

void Asura_Entity_Server::SkipDataInChunkBuffer(const char *&pcChunkBuffer)
{
    pcChunkBuffer += 4;
    int iNumberOfEvents = *(const int *)pcChunkBuffer;
    pcChunkBuffer += 4;
    pcChunkBuffer += iNumberOfEvents * sizeof(Asura_EventAndMessage);
}

void Asura_Entity_Server::SkipDataInChunkStream(Asura_Chunk_Stream &xStream)
{
    int iVersion;
    xStream >> iVersion;
    int iNumberOfEvents;
    xStream >> iNumberOfEvents;
    xStream.Skip(iNumberOfEvents * sizeof(Asura_EventAndMessage));
}

void Asura_Entity_Server::FillInChunkBuffer(char *&pcChunkBuffer)
{
    *(int *)pcChunkBuffer = 0;
    pcChunkBuffer += 4;
    *(int *)pcChunkBuffer = m_iNumberOfEvents;
    pcChunkBuffer += 4;
    if (!m_iNumberOfEvents)
        return;
    for (int i = 0; i < m_iNumberOfEvents; i++) {
        Asura_EventAndMessage xEvent;
        xEvent.m_usEventID = m_pxEvents[i].m_usEventID;
        xEvent.m_usMessageBlockID = m_pxEvents[i].m_usMessageBlockID;
        *(Asura_EventAndMessage *)pcChunkBuffer = xEvent;
        pcChunkBuffer += sizeof(Asura_EventAndMessage);
    }
}

void Asura_Entity_Server::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    int iVersion;
    xStream >> iVersion;
    xStream >> m_iNumberOfEvents;
    if (m_iNumberOfEvents) {
        if (m_pxEvents)
            delete[] m_pxEvents;
        m_pxEvents = new Asura_EventAndMessage[m_iNumberOfEvents];
        for (int i = 0; i < m_iNumberOfEvents; i++) {
            xStream >> m_pxEvents[i].m_usEventID;
            xStream >> m_pxEvents[i].m_usMessageBlockID;
        }
    }
}

void Asura_Entity_Server::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 0;
    xStream << m_iNumberOfEvents;
    for (int i = 0; i < m_iNumberOfEvents; i++) {
        xStream << m_pxEvents[i].m_usEventID;
        xStream << m_pxEvents[i].m_usMessageBlockID;
    }
}

// Sends the message blocks of every event with this ID (65535 = none).
void Asura_Entity_Server::SendMessagesForEvent(int iEventID)
{
    for (int i = 0; i < m_iNumberOfEvents; i++) {
        if (iEventID == m_pxEvents[i].m_usEventID && m_pxEvents[i].m_usMessageBlockID != 65535)
            Asura_StaticMessage_System::s_xHandler.SendMessages(m_pxEvents[i].m_usMessageBlockID, Guid, 0.0f);
    }
}

inline bool Asura_Entity_Server::IsDestroyedOnQuickload() const
{
    return true;
}

inline bool Asura_Entity_Server::GetCanBeQuicksaved() const
{
    return true;
}

inline void Asura_Entity_Server::PostLoadInitialise()
{
}
