#ifndef ASURA_MEMPOOL_H
#define ASURA_MEMPOOL_H

// Memory pools: resizing pool of fixed-size elements, tracking-handle pool, fixed-size pool.
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Handle.h"   // the tracking pools' handle lists

// Resizing-pool block. Element memory, free list threaded through the free elements, allocated count, next block.
class Asura_ResizingMempool_Node {
    Asura_ResizingMempool_Node()
    {
        m_uNumberOfAllocatedBlocks = 0;
        m_pucMemoryPool = 0;
        m_pxNextNode = 0;
        m_pucNextFreeElement = 0;
    }
public:
    ~Asura_ResizingMempool_Node()
    {
        free(m_pucMemoryPool);
        delete m_pxNextNode;
    }

    // Node of uNumberOfElements elements of uSizeOfElementInBytes each, each linked to the next through its first word.
    // 0 if either allocation fails.
    static Asura_ResizingMempool_Node *Create(unsigned int uNumberOfElements, unsigned int uSizeOfElementInBytes)
    {
        Asura_ResizingMempool_Node *pxNode = new Asura_ResizingMempool_Node;
        if (!pxNode)
            return 0;
        pxNode->m_pucMemoryPool = (unsigned char *)malloc(uNumberOfElements * uSizeOfElementInBytes);
        if (!pxNode->m_pucMemoryPool) {
            delete pxNode;
            return 0;
        }
        pxNode->m_pucNextFreeElement = pxNode->m_pucMemoryPool;
        for (unsigned int i = 0; i < uNumberOfElements - 1; i++)
            *(unsigned char **)(pxNode->m_pucMemoryPool + i * uSizeOfElementInBytes) =
                pxNode->m_pucMemoryPool + (i + 1) * uSizeOfElementInBytes;
        *(unsigned char **)(pxNode->m_pucMemoryPool + (uNumberOfElements - 1) * uSizeOfElementInBytes) = 0;
        return pxNode;
    }

    void *Allocate()
    {
        if (!m_pucNextFreeElement)
            return 0;
        unsigned char *pucElement = m_pucNextFreeElement;
        m_pucNextFreeElement = *(unsigned char **)pucElement;
        m_uNumberOfAllocatedBlocks++;
        return pucElement;
    }

    unsigned char *m_pucMemoryPool;                      // 0x00
    unsigned char *m_pucNextFreeElement;                 // 0x04
    unsigned int m_uNumberOfAllocatedBlocks;             // 0x08
    Asura_ResizingMempool_Node *m_pxNextNode;            // 0x0C
};

// Pool of fixed-size elements that grows by whole blocks. New blocks go on the front; a block is freed when its
// last element comes back.
class Asura_ResizingMempool {
public:
    Asura_ResizingMempool(unsigned int uNumberOfElementsPerPool, unsigned int uSizeOfElementInBytes)
        : m_pxHeadOfPoolList(0), m_uNumberOfElementsPerPool(uNumberOfElementsPerPool),
          m_uSizeOfElementInBytes(uSizeOfElementInBytes)
    {
    }
    ~Asura_ResizingMempool() { delete m_pxHeadOfPoolList; }

    void *Allocate()
    {
        for (Asura_ResizingMempool_Node *pxNode = m_pxHeadOfPoolList; pxNode; pxNode = pxNode->m_pxNextNode) {
            void *pElement = pxNode->Allocate();
            if (pElement)
                return pElement;
        }
        if (AddANewPool())
            return m_pxHeadOfPoolList->Allocate();
        return 0;
    }

    void Deallocate(void *pElement)
    {
        Asura_ResizingMempool_Node **ppxLink = &m_pxHeadOfPoolList;
        Asura_ResizingMempool_Node *pxNode = m_pxHeadOfPoolList;
        unsigned int uPoolSizeInBytes = m_uSizeOfElementInBytes * m_uNumberOfElementsPerPool;
        for (; pxNode; pxNode = pxNode->m_pxNextNode) {
            if (pElement >= pxNode->m_pucMemoryPool && pElement < pxNode->m_pucMemoryPool + uPoolSizeInBytes) {
                *(unsigned char **)pElement = pxNode->m_pucNextFreeElement;
                pxNode->m_pucNextFreeElement = (unsigned char *)pElement;
                if (--pxNode->m_uNumberOfAllocatedBlocks == 0) {
                    *ppxLink = pxNode->m_pxNextNode;
                    pxNode->m_pxNextNode = 0;
                    delete pxNode;
                }
                return;
            }
            ppxLink = &pxNode->m_pxNextNode;
        }
    }

    // Releases every block.
    void ForceReset()
    {
        if (m_pxHeadOfPoolList) {
            delete m_pxHeadOfPoolList;
            m_pxHeadOfPoolList = 0;
        }
    }
    // Frees the head block if nothing is allocated from it.
    void Reset()
    {
        if (m_pxHeadOfPoolList && m_pxHeadOfPoolList->m_uNumberOfAllocatedBlocks == 0) {
            delete m_pxHeadOfPoolList;
            m_pxHeadOfPoolList = 0;
        }
    }

private:
    bool AddANewPool()
    {
        Asura_ResizingMempool_Node *pxNode =
            Asura_ResizingMempool_Node::Create(m_uNumberOfElementsPerPool, m_uSizeOfElementInBytes);
        if (!pxNode)
            return false;
        pxNode->m_pxNextNode = m_pxHeadOfPoolList;
        m_pxHeadOfPoolList = pxNode;
        return true;
    }

    Asura_ResizingMempool_Node *m_pxHeadOfPoolList;      // 0x00
    unsigned int m_uNumberOfElementsPerPool;             // 0x04
    unsigned int m_uSizeOfElementInBytes;                // 0x08
};

// Tracking-handle pool block: elements, handle list over them, lowest handle it serves.
template<class T> class Asura_TrackingHandlePool_Node {
public:
    T *m_pxElementPool;                                  // 0x00
    Asura_Tracking_Handle_List *m_pxHandleList;          // 0x04
    int m_iLowestHandle;                                 // 0x08
    Asura_TrackingHandlePool_Node *m_pxNextNode;         // 0x0C
    Asura_TrackingHandlePool_Node():m_pxElementPool(0),m_pxHandleList(0),m_pxNextNode(0) {}
    static Asura_TrackingHandlePool_Node *Create(unsigned int count,int first) {
        Asura_TrackingHandlePool_Node *p=new Asura_TrackingHandlePool_Node;
        if(!p) return 0;
        p->m_pxElementPool=new T[count]; p->m_pxHandleList=new Asura_Tracking_Handle_List(count);
        if(p->m_pxElementPool) if(p->m_pxHandleList) goto success;
        delete p; return 0;
    success:
        p->m_iLowestHandle=first;
        return p;
    }
    // NOTE: defined in the .cpp files that use it. Defining the template here gives a CodeWarrior internal error when
    // it's instantiated.
    ~Asura_TrackingHandlePool_Node();
    int Allocate() {
        int h; if (m_pxHandleList->GetNewHandle(h)) h+=m_iLowestHandle; return h;
    }
    T *GetPointer(int h) { h-=m_iLowestHandle; return m_pxHandleList->IsActiveHandle(h)? &m_pxElementPool[h]:0; }
    void Deallocate(int h) { m_pxHandleList->ReleaseHandle(h-m_iLowestHandle); }
    void Traverse(void (*function)(T *)) {
        Asura_Tracking_Handle_List *list=m_pxHandleList;
        for(int i=list->Position-1;i>=0;--i) function(&m_pxElementPool[list->List[i]]);
    }
};
// Pool of elements reached through integer handles. Grows by whole blocks; remembers the last element looked up.
template<class T> class Asura_TrackingHandlePool {
public:
    Asura_TrackingHandlePool_Node<T> *m_pxHeadOfPoolList;            // 0x00
    unsigned int m_uNumberOfElementsPerPool;                         // 0x04
    T *m_pxLastUsedElement;                                          // 0x08
    int m_iHandleOfLastUsedElement,m_iStartHandle;                   // 0x0C, 0x10
    Asura_TrackingHandlePool(unsigned int n):m_pxHeadOfPoolList(0),m_uNumberOfElementsPerPool(n),m_iHandleOfLastUsedElement(-1),m_iStartHandle(0) {}
    ~Asura_TrackingHandlePool() { delete m_pxHeadOfPoolList; }
    void Reset() { delete m_pxHeadOfPoolList; m_pxHeadOfPoolList=0; m_iHandleOfLastUsedElement=-1; }
    bool AddANewPool() {
        int h=m_iStartHandle;
        Asura_TrackingHandlePool_Node<T> *p=m_pxHeadOfPoolList;
        while(p) {
            if(p->m_iLowestHandle==h) { p=m_pxHeadOfPoolList; h+=m_uNumberOfElementsPerPool; }
            else p=p->m_pxNextNode;
        }
        p=Asura_TrackingHandlePool_Node<T>::Create(m_uNumberOfElementsPerPool,h);
        if(!p) return false;
        p->m_pxNextNode=m_pxHeadOfPoolList; m_pxHeadOfPoolList=p; return true;
    }
    int Allocate() {
        for(Asura_TrackingHandlePool_Node<T> *p=m_pxHeadOfPoolList;p;p=p->m_pxNextNode) {
            int h=p->Allocate(); if(h!=-1) return h;
        }
        if(AddANewPool()) return m_pxHeadOfPoolList->Allocate();
        return -1;
    }
    Asura_TrackingHandlePool_Node<T> *FindNodeWithHandle(int h) {
        for(Asura_TrackingHandlePool_Node<T> *p=m_pxHeadOfPoolList;p;p=p->m_pxNextNode)
            if(p->m_iLowestHandle<=h) {
                if(h<p->m_iLowestHandle+(int)m_uNumberOfElementsPerPool) return p;
            }
        return 0;
    }

    T *GetPointer(int h) {
        if(h==-1) return 0;
        if(h==m_iHandleOfLastUsedElement) return m_pxLastUsedElement;
        Asura_TrackingHandlePool_Node<T> *p=FindNodeWithHandle(h);
        if(p) {
            T *e=p->GetPointer(h);
            if(e) { m_iHandleOfLastUsedElement=h; m_pxLastUsedElement=e; return e; }
        }
        return 0;
    }
    void Deallocate(int h) {
        if(h!=-1) {
            if(h==m_iHandleOfLastUsedElement) m_iHandleOfLastUsedElement=-1;
            Asura_TrackingHandlePool_Node<T> *p=FindNodeWithHandle(h);
            if(p) p->Deallocate(h);
        }
    }

    void Traverse(void (*function)(T *)) {
        for(Asura_TrackingHandlePool_Node<T> *p=m_pxHeadOfPoolList;p;p=p->m_pxNextNode) p->Traverse(function);
    }
};

// Walks a tracking-handle pool's used elements: block by block, each block's used handles from last to first.
template<class T> class Asura_TrackingHandlePool_Iterator {
public:
    Asura_TrackingHandlePool_Iterator(Asura_TrackingHandlePool<T> *pxPool)
        : m_pxObjectToIterate(pxPool), m_pxCurrentNode(0), m_iCurrentHandle(-1), m_pxCurrentPointer(0)
    {
    }
    void Begin()
    {
        m_pxCurrentNode = 0;
        m_pxCurrentPointer = 0;
        if (!m_pxObjectToIterate->m_pxHeadOfPoolList)
            return;
        for (m_pxCurrentNode = m_pxObjectToIterate->m_pxHeadOfPoolList; m_pxCurrentNode;
             m_pxCurrentNode = m_pxCurrentNode->m_pxNextNode) {
            m_xHandleListIterator = Asura_Tracking_Handle_List_Iterator(m_pxCurrentNode->m_pxHandleList);
            m_xHandleListIterator.Begin();
            if (!m_xHandleListIterator.End()) {
                m_iCurrentHandle = m_xHandleListIterator.GetCurrentHandle();
                m_pxCurrentPointer = &m_pxCurrentNode->m_pxElementPool[m_iCurrentHandle];
                return;
            }
        }
    }
    bool End() const { return !m_pxCurrentNode || m_xHandleListIterator.End(); }
    void Next()
    {
        m_xHandleListIterator.Next();
        while (m_xHandleListIterator.End()) {
            m_pxCurrentNode = m_pxCurrentNode->m_pxNextNode;
            if (!m_pxCurrentNode)
                return;
            m_xHandleListIterator = Asura_Tracking_Handle_List_Iterator(m_pxCurrentNode->m_pxHandleList);
            m_xHandleListIterator.Begin();
        }
        m_iCurrentHandle = m_xHandleListIterator.GetCurrentHandle();
        m_pxCurrentPointer = &m_pxCurrentNode->m_pxElementPool[m_iCurrentHandle];
    }
    int GetCurrentHandle() const { return m_iCurrentHandle + m_pxCurrentNode->m_iLowestHandle; }
    T *GetCurrentPointer() { return m_pxCurrentPointer; }

private:
    Asura_TrackingHandlePool<T> *m_pxObjectToIterate;                // 0x00
    Asura_TrackingHandlePool_Node<T> *m_pxCurrentNode;               // 0x04
    Asura_Tracking_Handle_List_Iterator m_xHandleListIterator;       // 0x08
    int m_iCurrentHandle;                                            // 0x10
    T *m_pxCurrentPointer;                                           // 0x14
};

// Fixed-size pool. One block of elements chained through their first word, the last one null.
class Asura_Mempool {
public:
    Asura_Mempool(int iSizeOfElement, int iNumberOfElements)
    {
        Pool = (unsigned char *)malloc(iSizeOfElement * iNumberOfElements);
        SizeOfElement = iSizeOfElement;
        NumberOfElements = iNumberOfElements;
        NextFreeElement = Pool;
        if (Pool) {
            for (int i = 0; i < NumberOfElements - 1; i++)
                *(unsigned char **)(Pool + i * SizeOfElement) = Pool + (i + 1) * SizeOfElement;
            *(unsigned char **)(Pool + (NumberOfElements - 1) * SizeOfElement) = 0;
            m_iNumAllocated = 0;
        }
    }
    ~Asura_Mempool() { free(Pool); }
    // Free pointer is tested, then re-read after the count.
    void *Allocate()
    {
        if (!NextFreeElement)
            return 0;
        m_iNumAllocated++;
        unsigned char *pucElement = NextFreeElement;
        NextFreeElement = *(unsigned char **)pucElement;
        return pucElement;
    }
    bool AllocatedThisMemory(const void *pElement) const
    {
        unsigned char *pucEnd = Pool + SizeOfElement * NumberOfElements;
        return Pool <= pElement && pElement < pucEnd;
    }
    void Deallocate(void *pElement)
    {
        m_iNumAllocated--;
        *(unsigned char **)pElement = NextFreeElement;
        NextFreeElement = (unsigned char *)pElement;
    }
private:
    unsigned char *GetElementAddress(const int iIndex) const { return Pool + iIndex * SizeOfElement; }

    unsigned char *Pool;                         // 0x00
    unsigned char *NextFreeElement;              // 0x04
    int SizeOfElement;                           // 0x08
    int NumberOfElements;                        // 0x0C
    int m_iNumAllocated;                         // 0x10
};
typedef char AsuraMempoolSize[sizeof(Asura_Mempool) == 20 ? 1 : -1];

#endif
