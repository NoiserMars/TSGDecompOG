#ifndef ASURA_CORE_H
#define ASURA_CORE_H

// Engine core: init, reset and shutdown of the engine's systems.
//-----------------------------------------------------------------------------
// Purpose: Static engine core with platform and project hooks.
//-----------------------------------------------------------------------------
class Asura_Core {
public:
    static void EarlyInitialise();
    static void LateInitialise();
    static void Shutdown();
    static void Reset();
    // True when the caller is on the main thread.
    static bool IsMainThread() { return Platform_IsMainThread(); }
private:
    static void PlatformInitialise();
    static void PlatformShutdown();
    static void PlatformReset();
    static void PlatformProject_EarlyInitialise();
    static void PlatformProject_LateInitialise();
    static bool Platform_IsMainThread();
};

#endif
