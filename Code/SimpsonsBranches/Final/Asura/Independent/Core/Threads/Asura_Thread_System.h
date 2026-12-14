#ifndef ASURA_THREAD_SYSTEM_H
#define ASURA_THREAD_SYSTEM_H

//-----------------------------------------------------------------------------
// Purpose: Thread creation, yielding and thread IDs over the platform's threads.
//-----------------------------------------------------------------------------
class Asura_Thread_System {
public:
    static bool Platform_CreateThread(const char *pcName, void (*pfnThread)(const void *), const void *pData);
    static void Platform_YieldCurrentThread();
    // Public wrappers over the platform calls.
    static int GetCurrentThreadID() { return Platform_GetCurrentThreadID(); }
    static int GetInvalidThreadID() { return Platform_GetInvalidThreadID(); }
private:
    static int Platform_GetCurrentThreadID();
    static int Platform_GetInvalidThreadID();
};

#endif
