#ifndef ASURA_WII_THREAD_TYPES_H
#define ASURA_WII_THREAD_TYPES_H

// Wii OS thread, context and mutex layouts, plus the engine mutex built on them.
#include "Asura_Thread_System.h"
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

extern "C" void OSInitMutex(void *);
// Wii side of a mutex: the OS mutex, set up in the ctor.
class Asura_Platform_MutexData {
public:
    Asura_Platform_MutexData() { OSInitMutex(&m_xMutex); }
    // NOTE: empty dtor as in the original; registers nothing at exit.
    ~Asura_Platform_MutexData() {}
protected:
    OSMutex m_xMutex;   // 0x00
};
// Mutex counting recursive locks by its owning thread.
class Asura_Mutex : public Asura_Platform_MutexData {
public:
    Asura_Mutex() : m_uLockCount(0) { m_xLockOwnerThreadID = Asura_Thread_System::GetInvalidThreadID(); }
    // Owner may lock again; released when the count gets back to zero.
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
    volatile int m_xLockOwnerThreadID;     // 0x18 the invalid thread ID when unlocked
    volatile unsigned int m_uLockCount;    // 0x1C
};
// Layout checks
typedef char WiiOSContextSize[sizeof(OSContext) == 712 ? 1 : -1];
typedef char WiiOSThreadSize[sizeof(OSThread) == 792 ? 1 : -1];
typedef char WiiOSMutexSize[sizeof(OSMutex) == 24 ? 1 : -1];
typedef char WiiAsuraMutexSize[sizeof(Asura_Mutex) == 32 ? 1 : -1];
#define WII_OFFSET_CHECK(type, field, offset) \
    typedef char WiiOffset_##type##_##field[(unsigned int)&((type *)0)->field == offset ? 1 : -1]
WII_OFFSET_CHECK(OSContext, fpr, 144);
WII_OFFSET_CHECK(OSContext, gqr, 420);
WII_OFFSET_CHECK(OSContext, psf, 456);
WII_OFFSET_CHECK(OSThread, state, 712);
WII_OFFSET_CHECK(OSThread, suspend, 716);
WII_OFFSET_CHECK(OSThread, val, 728);
WII_OFFSET_CHECK(OSThread, link, 736);
WII_OFFSET_CHECK(OSThread, queueJoin, 744);
WII_OFFSET_CHECK(OSThread, mutex, 752);
WII_OFFSET_CHECK(OSThread, queueMutex, 756);
WII_OFFSET_CHECK(OSThread, linkActive, 764);
WII_OFFSET_CHECK(OSThread, stackBase, 772);
WII_OFFSET_CHECK(OSThread, stackEnd, 776);
WII_OFFSET_CHECK(OSThread, error, 780);
WII_OFFSET_CHECK(OSThread, specific, 784);
#undef WII_OFFSET_CHECK
#endif
