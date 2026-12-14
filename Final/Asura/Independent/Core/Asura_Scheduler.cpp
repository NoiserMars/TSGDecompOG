// Scheduler. Each registered callback runs at most once per max update period; the queue is ordered by next due time.
// An update runs the due callbacks until the frame's time budget would be exceeded, keeping a running average of each
// one's execution time. Callbacks registered / unregistered during an update are queued until it ends. Queue entries,
// their list nodes and the callback copies come from three resizing pools.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Scheduler.h"
#include "Asura_mempool.h"
#include "Asura_Callback.h"
#include "Asura_Timers.h"
#include "Asura_Random.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// One scheduled callback: handle, callback copy, max update period, when it last ran and is next due, and average
// execution time.
class QueueEntry {
public:
    // Orders entries by when they are next due.
    static int Compare(const QueueEntry &xA, const QueueEntry &xB)
    {
        return xA.m_fNextExecutionTime < xB.m_fNextExecutionTime ? -1 : 1;
    }

    int m_iHandle;                                  // 0x00
    Asura_Callback_Base *m_pxCallback;              // 0x04
    float m_fMaxUpdatePeriod;                       // 0x08
    float m_fLastExecutionTime;                     // 0x0C
    float m_fNextExecutionTime;                     // 0x10
    float m_fAvExecutionTime;                       // 0x14
};
typedef char QueueEntrySize[sizeof(QueueEntry) == 24 ? 1 : -1];

// Inserts the object before the first node it doesn't compare greater than, else after the last. An empty list takes
// the new node as head and tail.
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

Asura_ResizingMempool Asura_Scheduler::s_xQueueListNodeMempool(16, 12);
Asura_ResizingMempool Asura_Scheduler::s_xQueueEntryMempool(16, sizeof(QueueEntry));
Asura_ResizingMempool Asura_Scheduler::s_xCallbackMempool(16, 20);

static inline float Min(float fA, float fB)
{
    return fA < fB ? fA : fB;
}

Asura_Scheduler::Asura_Scheduler() : m_fMaxPerFrameTime(0.0075f), m_iNextHandle(0), m_bMidUpdate(false)
{
    m_xQueue.m_pMemSupplyFuncPtr = AllocateFromQueueListNodeMempool;
    m_xQueue.m_pMemReturnFuncPtr = DeallocateToQueueListNodeMempool;
}

inline void *Asura_Scheduler::AllocateFromQueueListNodeMempool()
{
    return s_xQueueListNodeMempool.Allocate();
}

inline void Asura_Scheduler::DeallocateToQueueListNodeMempool(void *pMemory)
{
    s_xQueueListNodeMempool.Deallocate(pMemory);
}

// Returns every entry and callback copy to their pools; frees the pending unregistrations.
Asura_Scheduler::~Asura_Scheduler()
{
    Asura_List_It<QueueEntry> xQueueIt(m_xQueue);
    while (!xQueueIt.Done()) {
        QueueEntry *pxEntry = xQueueIt.GetCurrent();
        xQueueIt.DeleteCurrent();
        s_xCallbackMempool.Deallocate(pxEntry->m_pxCallback);
        s_xQueueEntryMempool.Deallocate(pxEntry);
    }
    Asura_List_It<QueueEntry> xRegisterIt(m_xToBeRegistered);
    while (!xRegisterIt.Done()) {
        QueueEntry *pxEntry = xRegisterIt.GetCurrent();
        xRegisterIt.DeleteCurrent();
        s_xCallbackMempool.Deallocate(pxEntry->m_pxCallback);
        s_xQueueEntryMempool.Deallocate(pxEntry);
    }
    Asura_List_It<int> xUnregisterIt(m_xToBeUnregistered);
    while (!xUnregisterIt.Done()) {
        int *piHandle = xUnregisterIt.GetCurrent();
        xUnregisterIt.DeleteCurrent();
        delete piHandle;
    }
}

// Runs due callbacks, earliest first, until the next one's average time would push the frame past its budget. Each
// one run gets the time since it last ran and is queued again one period on.
void Asura_Scheduler::Update()
{
    m_bMidUpdate = true;
    float fInitialTimeInFrame = Asura_Timers::GetTimeInFrame();
    float fCurrentScaledTime = Asura_Timers::GetLocalScaledTime();
    QueueEntry *pxCurrentEntry = !m_xQueue.m_pxHead ? 0 : m_xQueue.m_pxHead->m_pxObject;
    while (pxCurrentEntry && pxCurrentEntry->m_fNextExecutionTime < fCurrentScaledTime) {
        bool bAlreadyExecutedThisFrame = pxCurrentEntry->m_fLastExecutionTime == fCurrentScaledTime;
        if (!bAlreadyExecutedThisFrame) {
            float fStartTime = Asura_Timers::GetTimeInFrame();
            pxCurrentEntry->m_pxCallback->Execute(fCurrentScaledTime - pxCurrentEntry->m_fLastExecutionTime);
            float fEndTime = Asura_Timers::GetTimeInFrame();
            float fExecutionTime = fEndTime - fStartTime;
            float fTimeSinceLast = fCurrentScaledTime - pxCurrentEntry->m_fLastExecutionTime;
            if (fExecutionTime > m_fMaxPerFrameTime)
                fExecutionTime = m_fMaxPerFrameTime;
            pxCurrentEntry->m_fAvExecutionTime =
                pxCurrentEntry->m_fAvExecutionTime + ((fEndTime - fStartTime) - pxCurrentEntry->m_fAvExecutionTime) *
                Min(0.1f + fTimeSinceLast, 0.9f);
            pxCurrentEntry->m_fLastExecutionTime = fCurrentScaledTime;
        }
        m_xQueue.RemoveFromList(pxCurrentEntry);
        pxCurrentEntry->m_fNextExecutionTime =
            pxCurrentEntry->m_fMaxUpdatePeriod + (fCurrentScaledTime + Asura_Timers::GetTimeInFrame());
        m_xQueue.InsertInList(pxCurrentEntry, QueueEntry::Compare);
        pxCurrentEntry = !m_xQueue.m_pxHead ? 0 : m_xQueue.m_pxHead->m_pxObject;
        if (pxCurrentEntry->m_fAvExecutionTime + (Asura_Timers::GetTimeInFrame() - fInitialTimeInFrame) > m_fMaxPerFrameTime)
            break;
    }
    m_bMidUpdate = false;

    if (m_xToBeRegistered.m_iNumEntries) {
        Asura_List_It<QueueEntry> xIt(m_xToBeRegistered);
        while (!xIt.Done()) {
            QueueEntry *pxEntry = xIt.GetCurrent();
            xIt.DeleteCurrent();
            m_xQueue.InsertInList(pxEntry, QueueEntry::Compare);
        }
    }
    if (m_xToBeUnregistered.m_iNumEntries) {
        Asura_List_It<int> xIt(m_xToBeUnregistered);
        while (!xIt.Done()) {
            int *piHandle = xIt.GetCurrent();
            xIt.DeleteCurrent();
            UnregisterCallback(*piHandle);
            delete piHandle;
        }
    }
}

// Copies the callback into the pool and queues it, first due at a random point within its period. During an update
// it waits until the update ends.
int Asura_Scheduler::RegisterCallback(const float fMaxUpdatePeriod, const Asura_Callback_Base *pxCallback)
{
    QueueEntry *pxEntry = (QueueEntry *)s_xQueueEntryMempool.Allocate();
    if (!pxEntry)
        return -1;
    pxEntry->m_iHandle = m_iNextHandle++;
    pxEntry->m_pxCallback = pxCallback->Clone(s_xCallbackMempool.Allocate());
    pxEntry->m_fMaxUpdatePeriod = fMaxUpdatePeriod;
    pxEntry->m_fNextExecutionTime = Asura_Timers::GetLocalScaledTime() + Asura_Random::GetFloat(0.0f, fMaxUpdatePeriod);
    pxEntry->m_fLastExecutionTime = pxEntry->m_fNextExecutionTime - fMaxUpdatePeriod;
    pxEntry->m_fAvExecutionTime = fMaxUpdatePeriod;
    if (m_bMidUpdate)
        m_xToBeRegistered.PushHead(pxEntry);
    else
        m_xQueue.InsertInList(pxEntry, QueueEntry::Compare);
    return pxEntry->m_iHandle;
}

// Removes the callback with this handle, returning its entry and callback copy. During an update the handle waits
// until the update ends.
#pragma auto_inline off
void Asura_Scheduler::UnregisterCallback(const int iHandle)
{
    if (m_bMidUpdate) {
        m_xToBeUnregistered.PushHead(new int(iHandle));
        return;
    }
    Asura_List_It<QueueEntry> xIt(m_xQueue);
    while (!xIt.Done()) {
        QueueEntry *pxEntry = xIt.GetCurrent();
        if (pxEntry->m_iHandle == iHandle) {
            xIt.DeleteCurrent();
            s_xCallbackMempool.Deallocate(pxEntry->m_pxCallback);
            s_xQueueEntryMempool.Deallocate(pxEntry);
            return;
        }
        xIt.Next();
    }
}
#pragma auto_inline reset
