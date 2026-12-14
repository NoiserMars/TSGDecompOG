#ifndef ASURA_THREAD_SYSTEM_H
#define ASURA_THREAD_SYSTEM_H

// Prototype Asura_Thread_System: public thread-ID wrappers over the private platform calls.
// NOTE: uses the retail header's include guard, so a file never sees both.

// Thread creation, yielding and thread IDs on the platform.
class Asura_Thread_System {
public:
    static int GetCurrentThreadID() { return Platform_GetCurrentThreadID(); }
    static int GetInvalidThreadID() { return Platform_GetInvalidThreadID(); }
    static bool Platform_CreateThread(const char *pcName, void (*pfnThread)(const void *), const void *pData);
    static void Platform_YieldCurrentThread();
private:
    static int Platform_GetCurrentThreadID();
    static int Platform_GetInvalidThreadID();
};

#endif
