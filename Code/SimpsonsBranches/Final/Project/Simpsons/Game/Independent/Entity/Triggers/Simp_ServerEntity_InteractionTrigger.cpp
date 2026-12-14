// Interaction trigger. Latches when the game reports its interaction while the trigger is active. IsTriggered
// returns the latch and clears it. ClientTrigger sends the interaction out as a message. Chunk record: a version
// word (0), the trigger's record and the interaction.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_ServerEntity_InteractionTrigger.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Network.h"
#include "Asura_Message.h"
#include "Simp_Messages.h"
#include "Asura_Guid.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// List ctor/dtor, same as the engine logic trigger's.
template <> inline Asura_Hashed_List<Simp_ServerEntity_InteractionTrigger>::Asura_Hashed_List(
    const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ServerEntity_InteractionTrigger> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ServerEntity_InteractionTrigger>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

// Every interaction trigger.
Asura_Hashed_List<Simp_ServerEntity_InteractionTrigger> Simp_ServerEntity_InteractionTrigger::s_xList;

// Removes the trigger from the list.
Simp_ServerEntity_InteractionTrigger::~Simp_ServerEntity_InteractionTrigger()
{
    s_xList.RemoveFromList(this);
}

// Saves version (0), the trigger's record, then the interaction as an unsigned word.
void Simp_ServerEntity_InteractionTrigger::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 0;

    Asura_ServerEntity_Trigger::WriteToChunkStream(xStream);

    xStream << (unsigned int)m_eInteraction;
}

// Creates a trigger for the GUID and reads it from the level chunk.
void Simp_ServerEntity_InteractionTrigger::CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr)
{
    Simp_ServerEntity_InteractionTrigger *pxTrigger = new Simp_ServerEntity_InteractionTrigger(uGUID);
    if (pxTrigger)
    {
        Asura_Chunk_ChunkBuffer_Stream xStream(pcChunkBfr);
        pxTrigger->ReadFromChunkStream(xStream);
    }
}

// Reads the version word (not tested), the trigger's record and the interaction.
void Simp_ServerEntity_InteractionTrigger::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    unsigned int uVersion;

    xStream >> uVersion;

    Asura_ServerEntity_Trigger::ReadFromChunkStream(xStream);

    unsigned int uInteraction;

    xStream >> uInteraction;
    m_eInteraction = (SIMP_INTERACTION)uInteraction;
}

// Every active trigger waiting for this interaction latches.
void Simp_ServerEntity_InteractionTrigger::Trigger(SIMP_INTERACTION eInteraction)
{
    for (Asura_Hashed_List_It<Simp_ServerEntity_InteractionTrigger> xIt(&s_xList); !xIt.Done(); xIt.Next())
    {
        Simp_ServerEntity_InteractionTrigger *pxTrigger = xIt.GetCurrent();
        if (pxTrigger && pxTrigger->IsActive() && eInteraction == pxTrigger->m_eInteraction)
        {
            pxTrigger->m_bTriggered = true;
        }
    }
}

// Sends the interaction as a message (to entity 0, from 999).
void Simp_ServerEntity_InteractionTrigger::ClientTrigger(SIMP_INTERACTION eInteraction)
{
    Asura_Message *pxMessage = Asura_Network::CreateMessage(SIMP_MSGID_INTERACTION, sizeof(SIMP_INTERACTION), 0, 0);
    if (pxMessage)
    {
        SIMP_INTERACTION *peInteraction = (SIMP_INTERACTION *)pxMessage->m_pData;
        if (peInteraction)
        {
            *peInteraction = eInteraction;
        }
        pxMessage->To = ASURA_GUID_SERVER;
        pxMessage->From = ASURA_GUID_UNREGISTERED;
        Asura_Network::Send(pxMessage, true, true);
    }
}

// Returns the latch and clears it.
bool Simp_ServerEntity_InteractionTrigger::IsTriggered()
{
    bool bReturnVal = m_bTriggered;
    m_bTriggered = false;
    return bReturnVal;
}
