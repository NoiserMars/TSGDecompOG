// Server TSG lift: TSG physical object over the engine lift, own 32-bucket hashed list. Shape alpha is saved with the
// level (chunk version 1) and sent with each client update, followed by the engine lift's start/stop sound messages.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Chunk_Stream.h"
#include "Simp_ServerEntity_Lift.h"
#include "Simp_ClientEntity_Lift.h"   // Simp_MsgData_Lift_ClientUpdate (the client update's payload)
#include "Asura_Network.h"
#include "Asura_Message.h"
#include "Asura_Guid.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// List ctor/dtor, same as the client lift.
template <> inline Asura_Hashed_List<Simp_ServerEntity_Lift>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ServerEntity_Lift> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ServerEntity_Lift>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

// Every server lift, in 32 buckets.
Asura_Hashed_List<Simp_ServerEntity_Lift> Simp_ServerEntity_Lift::s_xList(5);

// The most-derived ctor builds the virtual bases: the server entity with the GUID, the physical object with no
// bounding-box index (-1), and the engine lift. Alpha starts fully opaque.
Simp_ServerEntity_Lift::Simp_ServerEntity_Lift(unsigned int uGUID)
    : Asura_Entity_Server(uGUID), Asura_ServerEntity_PhysicalObject(-1)
{
    m_fAlpha = 1.0f;

    s_xList.AddToList(this);
}

// Removes the lift from the list.
Simp_ServerEntity_Lift::~Simp_ServerEntity_Lift()
{
    s_xList.RemoveFromList(this);
}

// Message goes to the engine lift first, then to the TSG physical object.
bool Simp_ServerEntity_Lift::HandleMessage(const Asura_Message *pxMsg)
{
    return Asura_ServerEntity_Lift::HandleMessage(pxMsg) || Simp_ServerEntity_PhysicalObject::HandleMessage(pxMsg);
}

// Updates the engine lift, then the TSG physical object.
void Simp_ServerEntity_Lift::Update()
{
    Asura_ServerEntity_Lift::Update();
    Simp_ServerEntity_PhysicalObject::Update();
}

// Saves the chunk version (1), both bases' records, then the alpha.
void Simp_ServerEntity_Lift::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 1u;

    Asura_ServerEntity_Lift::WriteToChunkStream(xStream);
    Simp_ServerEntity_PhysicalObject::WriteToChunkStream(xStream);

    xStream << m_fAlpha;
}

// Reads the chunk version, both bases' records and, from version 1 on, the alpha.
void Simp_ServerEntity_Lift::InitialiseFromChunkBuffer(const char *&pcChunkBfr)
{
    Asura_Chunk_ChunkBuffer_Stream xStream(pcChunkBfr);
    unsigned int uVersion = 0;

    xStream >> uVersion;

    Asura_ServerEntity_Lift::InitialiseFromChunkBuffer(pcChunkBfr);
    Simp_ServerEntity_PhysicalObject::InitialiseFromChunkBuffer(pcChunkBfr);

    if (uVersion >= 1)
    {
        xStream >> m_fAlpha;
    }
}

// Creates a lift for the GUID and fills it from the level chunk.
void Simp_ServerEntity_Lift::CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr)
{
    Simp_ServerEntity_Lift *pxLift = new Simp_ServerEntity_Lift(uGUID);
    if (pxLift)
    {
        pxLift->InitialiseFromChunkBuffer(pcChunkBfr);
    }
}

// Sends the client update (physical object state and alpha), then the engine lift's pending start sound (only if it
// has an event hash) and stop sound as sound-event messages, clearing each pending flag.
void Simp_ServerEntity_Lift::MakeClientUpdateMessage()
{
    // NOTE: the payload pointer is declared before the message on purpose. The build needs this order.
    Simp_MsgData_Lift_ClientUpdate *pxData;
    Asura_Message *pxMsg = Asura_Network::CreateMessage(ASURA_MSG_CLIENTUPDATE, sizeof(Simp_MsgData_Lift_ClientUpdate), GetClassification(), 0);
    if (!pxMsg)
        return;

    pxData = (Simp_MsgData_Lift_ClientUpdate *)pxMsg->m_pData;
    pxData->FillIn_PhysicalObject(this);
    pxData->m_fAlpha = m_fAlpha;
    Send(pxMsg, ASURA_GUID_MY_CLIENT_ENTITIES);

    if (ShouldSendStartSound())
    {
        if (GetStartSoundEventHash())
        {
            Asura_Message *pxSoundMsg = Asura_Network::CreateMessage(ASURA_MSG_PLAYSOUNDEVENT, sizeof(unsigned int), 0, 0);
            if (pxSoundMsg)
            {
                *(unsigned int *)pxSoundMsg->m_pData = GetStartSoundEventHash();
                Send(pxSoundMsg, ASURA_GUID_MY_CLIENT_ENTITIES);
            }
        }
        SendStartSound(false);
    }

    if (ShouldSendStopSound())
    {
        Asura_Message *pxSoundMsg = Asura_Network::CreateMessage(ASURA_MSG_PLAYSOUNDEVENT, sizeof(unsigned int), 0, 0);
        if (pxSoundMsg)
        {
            *(unsigned int *)pxSoundMsg->m_pData = GetStopSoundEventHash();
            Send(pxSoundMsg, ASURA_GUID_MY_CLIENT_ENTITIES);
        }
        SendStopSound(false);
    }
}
