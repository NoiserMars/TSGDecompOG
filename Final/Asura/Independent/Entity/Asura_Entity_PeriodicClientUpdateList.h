#ifndef ASURA_ENTITY_PERIODICCLIENTUPDATELIST_H
#define ASURA_ENTITY_PERIODICCLIENTUPDATELIST_H

// Spreads the server entities' client updates over several frames.
class Asura_Entity_Server;

// How often an entity sends its client update.
enum Asura_Entity_PeriodicClientUpdateList_UpdateMode {
    ClientUpdateList_UpdateMode_Always = 0,
    ClientUpdateList_UpdateMode_Burst = 1,
    ClientUpdateList_UpdateMode_Heartbeat = 2
};

// Update list node: next due time, update mode, next node in the bucket.
class Asura_Entity_PeriodicClientUpdateList_Node {
public:
    Asura_Entity_PeriodicClientUpdateList_Node(Asura_Entity_Server *pxEntity)
        : m_pxEntity(pxEntity), m_uNextUpdateTime(0), m_eMode(ClientUpdateList_UpdateMode_Always), m_pxNext(0)
    {
    }

    Asura_Entity_Server *m_pxEntity;                            // 0x00
    unsigned int m_uNextUpdateTime;                             // 0x04
    Asura_Entity_PeriodicClientUpdateList_UpdateMode m_eMode;   // 0x08
    Asura_Entity_PeriodicClientUpdateList_Node *m_pxNext;       // 0x0C
};
typedef char AsuraEntityPeriodicClientUpdateListNodeSize[sizeof(Asura_Entity_PeriodicClientUpdateList_Node) == 16 ? 1 : -1];

// Server entities with periodic client updates, in 32 hash buckets by GUID. Each frame does a fixed number of
// updates, resuming where the previous frame stopped.
class Asura_Entity_PeriodicClientUpdateList {
public:
    Asura_Entity_PeriodicClientUpdateList();
    void Reset();
    void SetAlwaysUpdate(Asura_Entity_Server *pxEntity, bool bEnable);
    void UpdateNeeded(Asura_Entity_Server *pxEntity);
    Asura_Entity_PeriodicClientUpdateList_Node *AddToList(Asura_Entity_Server *pxEntity);
    bool RemoveFromList(const Asura_Entity_Server *pxEntity);
    int GetUpdateMode(unsigned int uGuid) const;
    void DoSomeClientUpdates();
    void FinishClientUpdates();
private:
    void DoClientUpdates();

    Asura_Entity_PeriodicClientUpdateList_Node *FindEntry(unsigned int uGuid) const;

    Asura_Entity_PeriodicClientUpdateList_Node *m_apxHashTable[32];     // 0x00
    unsigned int m_uLastHashIndex;                                      // 0x80
    Asura_Entity_PeriodicClientUpdateList_Node *m_pxNextEntry;          // 0x84
    unsigned int m_uNumUpdatesPerFrame;                                 // 0x88
    unsigned int m_uNumNodes;                                           // 0x8C
};
typedef char AsuraEntityPeriodicClientUpdateListSize[sizeof(Asura_Entity_PeriodicClientUpdateList) == 144 ? 1 : -1];

#endif
