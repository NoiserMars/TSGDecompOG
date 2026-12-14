#ifndef ASURA_WII_THREAD_TYPES_H
#define ASURA_WII_THREAD_TYPES_H

// Prototype Asura_WiiThreadTypes.h: retail declarations unchanged, plus Asura_Mutex's inline members.
// NOTE: uses the retail header's include guard, so a file never sees both.
#include "Asura_Thread_System_Prototype.h"
extern "C" void OSInitMutex(struct OSMutex *pxMutex);

// Wii OS thread, context and mutex layouts.
struct OSThread;
struct OSMutex;
struct OSThreadQueue { OSThread *head, *tail; };
struct OSThreadLink { OSThread *next, *prev; };
struct OSMutexQueue { OSMutex *head, *tail; };
struct OSMutexLink { OSMutex *next, *prev; };
struct OSMutex {
    OSThreadQueue queue;
    OSThread *thread;
    long count;
    OSMutexLink link;
};
struct OSContext {
    unsigned long gpr[32];
    unsigned long cr, lr, ctr, xer;
    double fpr[32];
    unsigned long fpscr_pad, fpscr, srr0, srr1;
    unsigned short mode, state;
    unsigned long gqr[8];
    unsigned long psf_pad;
    double psf[32];
};
struct OSThread {
    OSContext context;
    unsigned short state, attr;
    long suspend, priority, base;
    void *val;
    OSThreadQueue *queue;
    OSThreadLink link;
    OSThreadQueue queueJoin;
    OSMutex *mutex;
    OSMutexQueue queueMutex;
    OSThreadLink linkActive;
    unsigned char *stackBase;
    unsigned long *stackEnd;
    long error;
    void *specific[2];
};

// Wii part of a mutex: the OS mutex, set up in the ctor.
class Asura_Platform_MutexData {
protected:
    // OS mutex set up before the derived members.
    Asura_Platform_MutexData() { OSInitMutex(&m_xMutex); }
    // NOTE: empty dtor, as in the original.
    ~Asura_Platform_MutexData() {}
    OSMutex m_xMutex;                               // 0x00 the OS mutex
};
// Re-entrant mutex. The owning thread may lock it again; released when the count gets back to zero.
class Asura_Mutex : public Asura_Platform_MutexData {
public:
    // New mutex: no owner, zero count.
    Asura_Mutex() : m_uLockCount(0) { m_xLockOwnerThreadID = Asura_Thread_System::GetInvalidThreadID(); }
    ~Asura_Mutex() {}
    void Lock()
    {
        int iThreadID = Asura_Thread_System::GetCurrentThreadID();
        if (m_xLockOwnerThreadID == iThreadID) {
            m_uLockCount++;
        } else {
            Platform_Lock();
            m_xLockOwnerThreadID = iThreadID;
            m_uLockCount++;
        }
    }
    void Unlock()
    {
        if (m_uLockCount) {
            m_uLockCount--;
            if (m_uLockCount == 0) {
                m_xLockOwnerThreadID = Asura_Thread_System::GetInvalidThreadID();
                Platform_Unlock();
            }
        }
    }

private:
    void Platform_Lock();
    void Platform_Unlock();
    volatile int m_xLockOwnerThreadID;              // 0x18 owning thread, or the invalid thread ID
    volatile unsigned int m_uLockCount;             // 0x1C lock count
};

#endif
