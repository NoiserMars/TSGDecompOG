#ifndef ASURA_SYNC_EVENT_H
#define ASURA_SYNC_EVENT_H

extern "C" void OSInitCond(void *);
extern "C" void OSInitMutex(void *);
// Wii side of a sync event: OS condition variable + mutex.
class Asura_Platform_SyncEvent {
public:
    Asura_Platform_SyncEvent() {
        OSInitCond(m_xConditionStorage);
        OSInitMutex(m_xMutexStorage);
        m_bSignalledOS = false;
    }
protected:
    unsigned int m_xConditionStorage[2];   // 0x00
    unsigned int m_xMutexStorage[6];       // 0x08
    bool m_bSignalledOS;                   // 0x20
};
// Event signalled by one thread and waited on by another.
class Asura_SyncEvent : public Asura_Platform_SyncEvent {
public:
    Asura_SyncEvent() : m_bSignalled(false) {}
    bool IsSignalled() const { return m_bSignalled; }
    void SetSignal() { m_bSignalled = true; Platform_SetSignal(); }
private:
    void Platform_SetSignal();
public:
    void WaitForSignal() { Platform_WaitForSignal(); }
    void ClearSignal() { Platform_ClearSignal(); m_bSignalled = false; }
private:
    void Platform_WaitForSignal();
    void Platform_ClearSignal();
    // NOTE: CodeWarrior puts this in the base class's tail padding.
    bool m_bSignalled;   // 0x21
};
typedef char SyncEventSize[sizeof(Asura_SyncEvent) == 36 ? 1 : -1];
#endif
