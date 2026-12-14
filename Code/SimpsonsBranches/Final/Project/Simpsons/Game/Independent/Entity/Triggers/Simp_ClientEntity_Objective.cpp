// Client level objective. Trigger holding number, state and text from the server chunk. In a Guid-keyed list and
// a list sorted by objective number (walked by the menus' objective screens). While active, goes to COMPLETE or
// FAILED on the server's messages. Activation and completion show the HUD notice + play a sound.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"

// The file's memory-management static.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Simp_Platform_HUD_IDs.h"
#include "Simp_ClientEntity_Objective.h"
#include "Simp_Player_HUD.h"
#include "Asura_Sound_Event_System.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Message.h"
#include "Simp_Entity_Classification.h"
#include "Simp_Messages.h"

template <> inline Asura_Hashed_List<Simp_ClientEntity_Objective>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ClientEntity_Objective> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ClientEntity_Objective>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}
// The list keys on Guid.
template <> inline void Asura_Hashed_List<Simp_ClientEntity_Objective>::AddToList(Simp_ClientEntity_Objective *object)
{
    unsigned int index = object->Guid & (m_uHashSize - 1);
    Asura_Hashed_Node<Simp_ClientEntity_Objective> *node = new Asura_Hashed_Node<Simp_ClientEntity_Objective>;
    node->m_pxObject = object;
    node->m_pxNext = m_ppxHeadOfList[index];
    node->m_bDeleted = false;
    m_ppxHeadOfList[index] = node;
}
// While the list is being iterated, the node is only marked deleted.
template <> inline void Asura_Hashed_List<Simp_ClientEntity_Objective>::RemoveFromList(Simp_ClientEntity_Objective *object)
{
    unsigned int index = object->Guid & (m_uHashSize - 1);
    Asura_Hashed_Node<Simp_ClientEntity_Objective> *previous = 0;
    for (Asura_Hashed_Node<Simp_ClientEntity_Objective> *node = m_ppxHeadOfList[index]; node;
         previous = node, node = node->m_pxNext) {
        if (node->m_pxObject == object) {
            if (m_uNumIterationsInProgress) {
                node->m_bDeleted = true;
            } else {
                if (previous)
                    previous->m_pxNext = node->m_pxNext;
                else
                    m_ppxHeadOfList[index] = node->m_pxNext;
                delete node;
            }
            return;
        }
    }
}

// Every client objective by Guid (four buckets), plus the objectives ordered by number.
Asura_Hashed_List<Simp_ClientEntity_Objective> Simp_ClientEntity_Objective::s_xList(2);
Asura_List<Simp_ClientEntity_Objective> Simp_ClientEntity_Objective::s_xSortedList;

// Inserts the object before the first node it doesn't compare greater than, or after the last one. An empty list
// takes the new node as head and tail.
template <class T> inline void Asura_List<T>::InsertInList(T *pxObject, int (*pfnComparison)(const T &, const T &))
{
    m_iNumEntries++;

    Asura_List_Node<T> *pxNewNode;
    if (m_pMemSupplyFuncPtr == 0) {
        pxNewNode = (Asura_List_Node<T> *)malloc(sizeof(Asura_List_Node<T>));
    } else {
        pxNewNode = (Asura_List_Node<T> *)m_pMemSupplyFuncPtr();
    }
    pxNewNode->m_pxObject = pxObject;
    pxNewNode->m_pxNext = 0;
    pxNewNode->m_pxPrev = 0;

    Asura_List_Node<T> *pxNode = m_pxHead;
    while (pxNode) {
        if (pfnComparison(*pxNewNode->m_pxObject, *pxNode->m_pxObject) <= 0) {
            pxNewNode->m_pxPrev = pxNode->m_pxPrev;
            pxNewNode->m_pxNext = pxNode;
            if (pxNode->m_pxPrev) pxNode->m_pxPrev->m_pxNext = pxNewNode;
            pxNode->m_pxPrev = pxNewNode;
            if (pxNode == m_pxHead) m_pxHead = pxNewNode;
            return;
        }
        if (!pxNode->m_pxNext || pfnComparison(*pxNewNode->m_pxObject, *pxNode->m_pxNext->m_pxObject) <= 0) {
            pxNewNode->m_pxPrev = pxNode;
            pxNewNode->m_pxNext = pxNode->m_pxNext;
            if (pxNode->m_pxNext) pxNode->m_pxNext->m_pxPrev = pxNewNode;
            else m_pxTail = pxNewNode;
            pxNode->m_pxNext = pxNewNode;
            return;
        }
        pxNode = pxNode->m_pxNext;
    }

    m_pxHead = pxNewNode;
    m_pxTail = pxNewNode;
}

// New objective: no number yet (-1), incomplete, no text.
inline Simp_ClientEntity_Objective::Simp_ClientEntity_Objective(unsigned int uGuid)
    : Asura_ClientEntity_Trigger(uGuid), m_iObjectiveNumber(-1), m_eState(INCOMPLETE), m_uTextID(0), m_uObjectiveFlags(0)
{
    Classification = SIMP_ENTITYCLASS_OBJECTIVE;

    s_xList.AddToList(this);
}

Simp_ClientEntity_Objective::~Simp_ClientEntity_Objective()
{
    s_xSortedList.RemoveFromList(this);

    s_xList.RemoveFromList(this);
}

// Activation shows the new-objective notice and plays its sound. The server's complete and fail messages change the
// state of an active, incomplete objective. Other messages aren't handled.
bool Simp_ClientEntity_Objective::HandleMessage(const Asura_Message *pxMessage)
{
    if (pxMessage)
    {
        switch (pxMessage->m_usMsgID)
        {
        case ASURA_MSG_ACTIVATE:
            if (!m_bActive)
            {
                OnActivation();
                m_bActive = true;
                Simp_Player_HUD::NotifyOfNewObjective();
                // The hud_objective_add sound.
                const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x16320753u, false);   // "hud_objective_add"
                if (pxEvent) Asura_Sound_Event_System::PlayEvent(pxEvent, 0, 0, 1.0f);
            }
            return true;

        case ASURA_MSG_DEACTIVATE:
            if (m_bActive)
            {
                OnDeactivation();
                m_bActive = false;
            }
            return true;

        case SIMP_MSGID_OBJECTIVE_COMPLETE:
            if (m_bActive && m_eState == INCOMPLETE)
            {
                m_eState = COMPLETE;
                Simp_Player_HUD::NotifyOfObjectiveComplete();
                // The hud_objective_remove sound.
                const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x04f89492u, false);   // "hud_objective_remove"
                if (pxEvent) Asura_Sound_Event_System::PlayEvent(pxEvent, 0, 0, 1.0f);
            }
            return true;

        case SIMP_MSGID_OBJECTIVE_FAILED:
            if (m_bActive && m_eState == INCOMPLETE)
            {
                m_eState = FAILED;
            }
            return true;
        }
    }

    return false;
}

// Localised text page holding the objectives' text (the "Goals" page).
unsigned int Simp_ClientEntity_Objective::GetObjectiveLocalisedPageID() const
{
    return 0x05df63c0u;   // "Goals"
}

// Orders the objectives by number.
inline int Simp_ClientEntity_Objective::Compare(const Simp_ClientEntity_Objective &xOne, const Simp_ClientEntity_Objective &xTwo)
{
    return xOne.m_iObjectiveNumber < xTwo.m_iObjectiveNumber;
}

void Simp_ClientEntity_Objective::CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr)
{
    Simp_ClientEntity_Objective *pxObjective = new Simp_ClientEntity_Objective(uGUID);
    if (pxObjective)
    {
        Asura_Chunk_ChunkBuffer_Stream xStream(pcChunkBfr);
        pxObjective->ReadFromChunkStream(xStream);

        s_xSortedList.InsertInList(pxObjective, Compare);
    }
}

// Trigger's record, objective number, then the text from version 1 and the flags from version 2.
void Simp_ClientEntity_Objective::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    unsigned int uVersion;

    xStream >> uVersion;

    Asura_ClientEntity_Trigger::ReadFromChunkStream(xStream);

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

// An incomplete objective becomes complete once its server completion flag (the top bit) is set.
void Simp_ClientEntity_Objective::Update()
{
    Asura_ClientEntity_Trigger::Update();

    if ((m_uObjectiveFlags >> 31) && m_eState == INCOMPLETE)
    {
        m_eState = COMPLETE;
    }
}
