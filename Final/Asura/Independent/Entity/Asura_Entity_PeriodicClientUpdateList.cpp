// Periodic client-update list. Server entities are hashed by guid into 32 buckets. Each frame a budget of them sends a
// client update: always-mode entities every time; burst-mode entities a few times, then a 5-second heartbeat (only
// while an external network is active, otherwise they leave the list).
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Entity_PeriodicClientUpdateList.h"
#include "Asura_Entity_Server.h"
#include "Asura_Network.h"
#include "Asura_Timers.h"
#include "Asura_Random.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

inline Asura_Entity_PeriodicClientUpdateList_Node *Asura_Entity_PeriodicClientUpdateList::FindEntry(unsigned int uGuid) const
{
    for (Asura_Entity_PeriodicClientUpdateList_Node *pxEntry = m_apxHashTable[uGuid & 31]; pxEntry; pxEntry = pxEntry->m_pxNext) {
        if (uGuid == pxEntry->m_pxEntity->Guid)
            return pxEntry;
    }
    return 0;
}

Asura_Entity_PeriodicClientUpdateList::Asura_Entity_PeriodicClientUpdateList()
{
    Reset();
}

void Asura_Entity_PeriodicClientUpdateList::Reset()
{
    for (unsigned int u = 0; u < 32; u++)
        m_apxHashTable[u] = 0;
    m_uLastHashIndex = 0;
    m_pxNextEntry = 0;
    m_uNumUpdatesPerFrame = 0;
    m_uNumNodes = 0;
}

void Asura_Entity_PeriodicClientUpdateList::SetAlwaysUpdate(Asura_Entity_Server *pxEntity, bool bEnable)
{
    unsigned int uGuid = pxEntity->GetGuid();

    Asura_Entity_PeriodicClientUpdateList_Node *pxEntry = FindEntry(uGuid);

    if (!pxEntry)
        pxEntry = AddToList(pxEntity);

    if (bEnable) {
        pxEntry->m_eMode = ClientUpdateList_UpdateMode_Always;
        pxEntry->m_uNextUpdateTime = 0;
    } else {
        pxEntry->m_eMode = ClientUpdateList_UpdateMode_Burst;
        pxEntry->m_uNextUpdateTime = Asura_Network::s_bExternalNetworkActive ? 5 : 1;
    }
}

void Asura_Entity_PeriodicClientUpdateList::UpdateNeeded(Asura_Entity_Server *pxEntity)
{
    unsigned int uGuid = pxEntity->GetGuid();

    Asura_Entity_PeriodicClientUpdateList_Node *pxEntry = FindEntry(uGuid);

    bool bUpdate = pxEntry ? pxEntry->m_eMode != ClientUpdateList_UpdateMode_Always : true;
    if (!pxEntry)
        pxEntry = AddToList(pxEntity);

    if (bUpdate) {
        pxEntry->m_eMode = ClientUpdateList_UpdateMode_Burst;
        pxEntry->m_uNextUpdateTime = Asura_Network::s_bExternalNetworkActive ? 5 : 1;
    }
}

Asura_Entity_PeriodicClientUpdateList_Node *Asura_Entity_PeriodicClientUpdateList::AddToList(Asura_Entity_Server *pxEntity)
{
    unsigned int uHashIndex = pxEntity->GetGuid() & 31;
    Asura_Entity_PeriodicClientUpdateList_Node *pxEntry = new Asura_Entity_PeriodicClientUpdateList_Node(pxEntity);
    pxEntry->m_pxNext = m_apxHashTable[uHashIndex];
    m_apxHashTable[uHashIndex] = pxEntry;

    m_uNumNodes++;
    return pxEntry;
}

bool Asura_Entity_PeriodicClientUpdateList::RemoveFromList(const Asura_Entity_Server *pxEntity)
{
    unsigned int uGuid = pxEntity->Guid;

    Asura_Entity_PeriodicClientUpdateList_Node *pxEntry = m_apxHashTable[uGuid & 31];
    Asura_Entity_PeriodicClientUpdateList_Node *pxPrevEntry = 0;

    while (pxEntry) {
        if (uGuid == pxEntry->m_pxEntity->Guid) {
            if (m_pxNextEntry == pxEntry)
                m_pxNextEntry = pxEntry->m_pxNext;

            if (pxPrevEntry)
                pxPrevEntry->m_pxNext = pxEntry->m_pxNext;
            else
                m_apxHashTable[uGuid & 31] = pxEntry->m_pxNext;

            delete pxEntry;
            m_uNumNodes--;
            return true;
        }
        pxPrevEntry = pxEntry;
        pxEntry = pxEntry->m_pxNext;
    }
    return false;
}

int Asura_Entity_PeriodicClientUpdateList::GetUpdateMode(unsigned int uGuid) const
{
    Asura_Entity_PeriodicClientUpdateList_Node *pxEntry = FindEntry(uGuid);
    if (pxEntry)
        return pxEntry->m_eMode;

    return -1;
}

void Asura_Entity_PeriodicClientUpdateList::DoSomeClientUpdates()
{
    if (m_uNumUpdatesPerFrame == 0) {
        float fFrames = Asura_Timers::s_fFrameRate;
        fFrames = 0.1f * fFrames;
        float fUpdates = (float)m_uNumNodes / fFrames;
        m_uNumUpdatesPerFrame = (int)(fUpdates > 0.0f ? fUpdates + 0.5f : fUpdates - 0.5f);
    }
    DoClientUpdates();
}

void Asura_Entity_PeriodicClientUpdateList::FinishClientUpdates()
{
    m_uNumUpdatesPerFrame = m_uNumNodes;
    DoClientUpdates();

    m_uNumUpdatesPerFrame = 0;
    m_uLastHashIndex = 0;
    m_pxNextEntry = 0;
}

void Asura_Entity_PeriodicClientUpdateList::DoClientUpdates()
{
    unsigned int uNumRemaining = m_uNumUpdatesPerFrame;
    unsigned int uTime = Asura_Timers::s_uMilliSecondsSinceStart;
    unsigned int uHashIndex;
    Asura_Entity_PeriodicClientUpdateList_Node *pxEntry = 0;

    for (uHashIndex = m_uLastHashIndex; uHashIndex < 32; uHashIndex++) {
        if (m_pxNextEntry) {
            pxEntry = m_pxNextEntry;
            m_pxNextEntry = 0;
        } else {
            pxEntry = m_apxHashTable[uHashIndex];
        }

        while (pxEntry && uNumRemaining) {
            uNumRemaining--;
            bool bRemoveNode = false;
            Asura_Entity_Server *pxEntity = pxEntry->m_pxEntity;

            m_pxNextEntry = pxEntry->m_pxNext;
            if (!pxEntity->IsDestroyed()) {
                if (pxEntry->m_eMode == ClientUpdateList_UpdateMode_Always) {
                    pxEntity->MakeClientUpdateMessage();
                } else if (pxEntry->m_eMode == ClientUpdateList_UpdateMode_Burst) {
                    if (--pxEntry->m_uNextUpdateTime == 0) {
                        if (Asura_Network::s_bExternalNetworkActive) {
                            pxEntry->m_eMode = ClientUpdateList_UpdateMode_Heartbeat;
                            pxEntry->m_uNextUpdateTime =
                                uTime + Asura_Random::GetSeededInt(100, 5000);
                        } else {
                            bRemoveNode = true;
                        }
                    }
                    pxEntity->MakeClientUpdateMessage();
                } else if (uTime >= pxEntry->m_uNextUpdateTime) {
                    pxEntry->m_uNextUpdateTime += 5000;
                    pxEntity->MakeClientUpdateMessage();
                }
            }

            if (bRemoveNode)
                RemoveFromList(pxEntity);
            pxEntry = m_pxNextEntry;
        }

        if (!uNumRemaining) {
            if (pxEntry)
                break;
        }
    }

    m_uLastHashIndex = uHashIndex;
    m_pxNextEntry = pxEntry;
}
