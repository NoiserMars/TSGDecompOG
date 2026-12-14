// Server objective: trigger that never updates; forwards activation and objective messages to its client entity
// (shown on the HUD). Activate/deactivate set the active flag on a change. Complete also sets the top bit of the
// objective flags.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_ServerEntity_Objective.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Network.h"
#include "Asura_Message.h"
#include "Simp_Messages.h"
#include "Asura_Guid.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// List ctor/dtor, same as the other entity lists.
template <> inline Asura_Hashed_List<Simp_ServerEntity_Objective>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ServerEntity_Objective> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ServerEntity_Objective>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

// Every objective.
Asura_Hashed_List<Simp_ServerEntity_Objective> Simp_ServerEntity_Objective::s_xList;

// Removes the objective from the list.
Simp_ServerEntity_Objective::~Simp_ServerEntity_Objective()
{
    s_xList.RemoveFromList(this);
}

// Each handled message updates the objective, gets forwarded to the clients and returns true. Unhandled messages and
// a null message go to the activatable's handler.
bool Simp_ServerEntity_Objective::HandleMessage(const Asura_Message *pxMessage)
{
    if (pxMessage)
    {
        switch (pxMessage->m_usMsgID)
        {
        case ASURA_MSG_ACTIVATE:
            if (!IsActive())
            {
                SetInternalActiveFlag(true);
            }
            Asura_Network::Forward(pxMessage, ASURA_GUID_MY_CLIENT_ENTITIES, Guid, false);
            return true;

        case ASURA_MSG_DEACTIVATE:
            if (IsActive())
            {
                SetInternalActiveFlag(false);
            }
            Asura_Network::Forward(pxMessage, ASURA_GUID_MY_CLIENT_ENTITIES, Guid, false);
            return true;

        case SIMP_MSGID_OBJECTIVE_COMPLETE:
            m_uObjectiveFlags |= 0x80000000;
            Asura_Network::Forward(pxMessage, ASURA_GUID_MY_CLIENT_ENTITIES, Guid, false);
            return true;

        case SIMP_MSGID_OBJECTIVE_FAILED:
            Asura_Network::Forward(pxMessage, ASURA_GUID_MY_CLIENT_ENTITIES, Guid, false);
            return true;
        }
    }

    return Asura_ServerEntity_Activatable::HandleMessage(pxMessage);
}

// Saves chunk version (2), the trigger's record, objective number, text ID and the flags word.
void Simp_ServerEntity_Objective::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 2u;

    Asura_ServerEntity_Trigger::WriteToChunkStream(xStream);

    xStream << m_iObjectiveNumber;
    xStream << m_uTextID;
    xStream << m_uObjectiveFlags;
}

// Creates an objective for the GUID and reads it from the level chunk. Objectives never update, on the server or the
// client.
void Simp_ServerEntity_Objective::CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr)
{
    Simp_ServerEntity_Objective *pxObjective = new Simp_ServerEntity_Objective(uGUID);
    if (pxObjective)
    {
        Asura_Chunk_ChunkBuffer_Stream xStream(pcChunkBfr);
        pxObjective->ReadFromChunkStream(xStream);

        pxObjective->SetNeverUpdates(true);
        pxObjective->SetNeverUpdateClient();
    }
}

// Reads the version word, the trigger's record and the objective number, then the text ID (version 1 on) and the
// flags word (version 2 on).
void Simp_ServerEntity_Objective::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    unsigned int uVersion;

    xStream >> uVersion;

    Asura_ServerEntity_Trigger::ReadFromChunkStream(xStream);

    xStream >> m_iObjectiveNumber;

    if (uVersion >= 1)
    {
        xStream >> m_uTextID;
    }
    if (uVersion >= 2)
    {
        xStream >> m_uObjectiveFlags;
    }
}
