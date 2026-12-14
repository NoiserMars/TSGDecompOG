#ifndef ASURA_SCHEDULER_H
#define ASURA_SCHEDULER_H
#include "Asura_List.h"
class QueueEntry;
class Asura_Callback_Base;
class Asura_ResizingMempool;
//-----------------------------------------------------------------------------
// Purpose: Scheduler. Runs registered callbacks within a per-frame time budget.
//-----------------------------------------------------------------------------
// Each callback has a max update period. Ones registered / unregistered mid-update wait in their own lists.
class Asura_Scheduler {
public:
    Asura_Scheduler();
    ~Asura_Scheduler();
    void Update();
    // Returns the callback's handle.
    int RegisterCallback(const float fMaxUpdatePeriod, const Asura_Callback_Base *pxCallback);
    void UnregisterCallback(const int iHandle);
    float m_fMaxPerFrameTime;
    int m_iNextHandle;
    bool m_bMidUpdate;
    Asura_List<QueueEntry> m_xQueue, m_xToBeRegistered;
    Asura_List<int> m_xToBeUnregistered;
    // Queue list nodes come from their own pool.
    static void *AllocateFromQueueListNodeMempool();
    static void DeallocateToQueueListNodeMempool(void *pMemory);
    static Asura_ResizingMempool s_xQueueListNodeMempool;
    static Asura_ResizingMempool s_xQueueEntryMempool;
    static Asura_ResizingMempool s_xCallbackMempool;
};
typedef char AsuraSchedulerSize[sizeof(Asura_Scheduler)==72?1:-1];
#endif
