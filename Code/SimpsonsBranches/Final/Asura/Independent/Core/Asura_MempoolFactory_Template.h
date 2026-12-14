#ifndef ASURA_MEMPOOLFACTORY_TEMPLATE_H
#define ASURA_MEMPOOLFACTORY_TEMPLATE_H

// Factory of pooled objects reached through integer handles. Owns a tracking-handle pool; hands out, finds and
// releases its elements.
#include "Asura_TrackingHandlePool.h"

template<class T> class Asura_MempoolFactory_Template {
public:
    Asura_MempoolFactory_Template(const unsigned int uNumberOfElementsPerPool)
    {
        m_pxInstancePool = new Asura_TrackingHandlePool<T>(uNumberOfElementsPerPool);
    }
    virtual ~Asura_MempoolFactory_Template()
    {
        Reset();
        delete m_pxInstancePool;
    }
    // Releases every element, then the pool's blocks.
    void Reset()
    {
        Asura_TrackingHandlePool_Iterator<T> xIt(m_pxInstancePool);
        for (xIt.Begin(); !xIt.End(); xIt.Next())
            DestroyInstance(xIt.GetCurrentHandle());
        m_pxInstancePool->Reset();
    }
    int CreateInstance() { return m_pxInstancePool->Allocate(); }
    void DestroyInstance(const int iHandle) { m_pxInstancePool->Deallocate(iHandle); }
    T *GetInstancePointer(const int iHandle) { return m_pxInstancePool->GetPointer(iHandle); }
    Asura_TrackingHandlePool<T> *GetPool() { return m_pxInstancePool; }

protected:
    Asura_TrackingHandlePool<T> *m_pxInstancePool;   // 0x04
};

#endif
