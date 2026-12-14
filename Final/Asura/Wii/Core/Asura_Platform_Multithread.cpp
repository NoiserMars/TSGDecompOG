// Wii threading. The one worker thread the engine can create (48 KB stack), thread IDs, mutexes, and signal events
// built on OS mutexes + conditions.
// NOTE: the original is compiled with file-level inlining, so later functions can be inlined into earlier ones.
#include "Asura_SyncEvent.h"
#include "Asura_WiiThreadTypes.h"
#include "Asura_MemoryManagement_System.h"

extern "C" void OSLockMutex(void *);
extern "C" void OSUnlockMutex(void *);
extern "C" void OSWaitCond(void *, void *);
extern "C" void OSSignalCond(void *);
extern "C" void OSYieldThread();
extern "C" OSThread *OSGetCurrentThread();
extern "C" int OSCreateThread(OSThread *, void *(*)(void *), void *, void *, unsigned long, long, unsigned short);
extern "C" int OSResumeThread(OSThread *);

// A thread ID is the Wii thread pointer.
#include "Asura_Thread_System.h"
typedef char WiiThreadIDWidth[sizeof(void *) == sizeof(int) ? 1 : -1];

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
static OSThread g_xThread;
static char g_acStack[49152];
static Asura_SyncEvent g_xThreadSyncEvent;

// New thread's start args: function, its data, and the event it signals once it has copied those two.
struct Asura_Wii_ThreadParams {
    Asura_SyncEvent *m_pxSyncEvent;
    void (*m_pfnThreadFunc)(const void *);
    const void *m_pUserData;
};
typedef char WiiThreadParamsSize[sizeof(Asura_Wii_ThreadParams) == 12 ? 1 : -1];

// Thread entry. Copy function + data -> let the creator continue -> run the function -> mark the worker thread free.
static void *Asura_Wii_ThreadStartup(void *data)
{
    Asura_Wii_ThreadParams *pxParams = static_cast<Asura_Wii_ThreadParams *>(data);
    void (*pfnThreadFunc)(const void *) = pxParams->m_pfnThreadFunc;
    const void *pUserData = pxParams->m_pUserData;
    pxParams->m_pxSyncEvent->SetSignal();
    pfnThreadFunc(pUserData);
    g_xThreadSyncEvent.ClearSignal();
    return 0;
}

// Starts the worker thread and waits until it's running. Fails if the worker is already in use.
bool Asura_Thread_System::Platform_CreateThread(const char *, void (*pfnThreadFunc)(const void *), const void *pUserData)
{
    if (g_xThreadSyncEvent.IsSignalled())
        return false;
    g_xThreadSyncEvent.SetSignal();
    Asura_SyncEvent xSyncEvent;
    Asura_Wii_ThreadParams xParams;
    xParams.m_pxSyncEvent = &xSyncEvent;
    xParams.m_pfnThreadFunc = pfnThreadFunc;
    xParams.m_pUserData = pUserData;
    bool bCreatedThread = OSCreateThread(&g_xThread, Asura_Wii_ThreadStartup, &xParams,
        g_acStack + sizeof(g_acStack), sizeof(g_acStack), 16, 1);
    if (bCreatedThread) {
        int iPrevSuspendCount = OSResumeThread(&g_xThread);
        xSyncEvent.WaitForSignal();
        return iPrevSuspendCount <= 1;
    }
    return false;
}

void Asura_Thread_System::Platform_YieldCurrentThread() { OSYieldThread(); }
int Asura_Thread_System::Platform_GetCurrentThreadID() {
    return reinterpret_cast<int>(OSGetCurrentThread());
}
int Asura_Thread_System::Platform_GetInvalidThreadID() { return -1; }

void Asura_Mutex::Platform_Lock() { OSLockMutex(&m_xMutex); }
void Asura_Mutex::Platform_Unlock() { OSUnlockMutex(&m_xMutex); }

void Asura_SyncEvent::Platform_WaitForSignal()
{
    OSLockMutex(m_xMutexStorage);
    while (!m_bSignalledOS)
        OSWaitCond(m_xConditionStorage, m_xMutexStorage);
    OSUnlockMutex(m_xMutexStorage);
}

void Asura_SyncEvent::Platform_SetSignal()
{
    OSLockMutex(m_xMutexStorage);
    m_bSignalledOS = true;
    OSUnlockMutex(m_xMutexStorage);
    OSSignalCond(m_xConditionStorage);
}

void Asura_SyncEvent::Platform_ClearSignal()
{
    OSLockMutex(m_xMutexStorage);
    m_bSignalledOS = false;
    OSUnlockMutex(m_xMutexStorage);
}
