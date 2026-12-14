#ifndef ASURA_LIST_H
#define ASURA_LIST_H
#include "Axon_NativeSupport.h"

// List node: object, previous and next nodes.
template<class T> class Asura_List_Node {
public: T *m_pxObject; Asura_List_Node *m_pxPrev, *m_pxNext;
};
// Doubly linked list of object pointers with an entry count. Nodes come from the supply hook and go back through
// the return hook; malloc / free when no hook is set.
template<class T> class Asura_List {
public:
    Asura_List() : m_pxHead(0), m_pxTail(0), m_pMemSupplyFuncPtr(0),
        m_pMemReturnFuncPtr(0), m_iNumEntries(0) {}
    ~Asura_List() { ClearList(); }
    bool IsEmpty() const { return m_pxHead == 0; }
    // Adds the object at the head.
    void PushHead(T *pxObject)
    {
        Asura_List_Node<T> *node;
        if (m_pMemSupplyFuncPtr == 0) node = (Asura_List_Node<T> *)malloc(sizeof(Asura_List_Node<T>));
        else node = (Asura_List_Node<T> *)m_pMemSupplyFuncPtr();
        node->m_pxObject = pxObject;
        node->m_pxNext = m_pxHead;
        node->m_pxPrev = 0;
        if (node->m_pxNext) node->m_pxNext->m_pxPrev = node;
        else m_pxTail = node;
        m_pxHead = node;
        m_iNumEntries++;
    }
    // Finds the object's node, unlinks it and gives the node back.
    void RemoveFromList(T *pxObject)
    {
        for (Asura_List_Node<T> *node = m_pxHead; node; node = node->m_pxNext) {
            if (node->m_pxObject == pxObject) {
                if (node->m_pxNext) node->m_pxNext->m_pxPrev = node->m_pxPrev;
                else m_pxTail = node->m_pxPrev;
                if (node->m_pxPrev) node->m_pxPrev->m_pxNext = node->m_pxNext;
                else m_pxHead = node->m_pxNext;
                if (!m_pMemReturnFuncPtr) free(node);
                else m_pMemReturnFuncPtr(node);
                m_iNumEntries--;
                return;
            }
        }
    }
    // Inserts the object in compare-function order (the function is defined by its user).
    void InsertInList(T *pxObject, int (*pfnComparison)(const T &, const T &));
    void ClearList()
    {
        Asura_List_Node<T> *node = m_pxHead;
        while (node) {
            Asura_List_Node<T> *old = node;
            node = node->m_pxNext;
            if (!m_pMemReturnFuncPtr) free(old);
            else m_pMemReturnFuncPtr(old);
        }
        m_pxHead = 0; m_pxTail = 0; m_iNumEntries = 0;
    }
    // Object at an index from the head, null if out of range.
    T *GetEntryByIndex(int iIndex)
    {
        if (iIndex < 0 || iIndex >= m_iNumEntries) return 0;
        Asura_List_Node<T> *node = m_pxHead;
        while (iIndex) { node = node->m_pxNext; --iIndex; }
        return node->m_pxObject;
    }
    const T *GetEntryByIndex(int iIndex) const
    {
        if (iIndex < 0 || iIndex >= m_iNumEntries) return 0;
        Asura_List_Node<T> *node = m_pxHead;
        while (iIndex) { node = node->m_pxNext; --iIndex; }
        return node->m_pxObject;
    }
    // The object's own pointer if the list holds it, else null.
    T *FindObject(T *pxObject)
    {
        for (Asura_List_Node<T> *node = m_pxHead; node; node = node->m_pxNext) {
            if (node->m_pxObject == pxObject) return node->m_pxObject;
        }
        return 0;
    }
    // Head object, null if the list is empty.
    T *GetHeadObject() { return !m_pxHead ? 0 : m_pxHead->m_pxObject; }
    // Pops the head node and returns its object; null if empty.
    T *PopHeadObject()
    {
        Asura_List_Node<T> *node = m_pxHead;
        if (!node) return 0;
        T *pxObject = node->m_pxObject;
        if (node->m_pxNext) {
            node->m_pxNext->m_pxPrev = node->m_pxPrev;
            m_pxHead = node->m_pxNext;
        } else {
            m_pxHead = 0;
            m_pxTail = 0;
        }
        if (!m_pMemReturnFuncPtr) free(node);
        else m_pMemReturnFuncPtr(node);
        m_iNumEntries--;
        return pxObject;
    }
    // Pops the tail node and returns its object; null if empty.
    T *PopTailObject()
    {
        Asura_List_Node<T> *node = m_pxTail;
        if (!node) return 0;
        T *pxObject = node->m_pxObject;
        if (node->m_pxPrev) {
            node->m_pxPrev->m_pxNext = node->m_pxNext;
            m_pxTail = node->m_pxPrev;
        } else {
            m_pxHead = 0;
            m_pxTail = 0;
        }
        if (!m_pMemReturnFuncPtr) free(node);
        else m_pMemReturnFuncPtr(node);
        m_iNumEntries--;
        return pxObject;
    }
    Asura_List_Node<T> *m_pxHead, *m_pxTail;
    void *(*m_pMemSupplyFuncPtr)();
    void (*m_pMemReturnFuncPtr)(void *);
    int m_iNumEntries;
};

// List iterator. Next goes to the following node, or back to the head from no node. DeleteCurrent steps on, then
// removes the old node's object from the list (doesn't free the object).
template<class T> class Asura_List_It {
public:
    Asura_List_It(Asura_List<T> &xList) : m_pxList(&xList), m_pxCurrentNode(0) { Next(); }
    bool Done() const { return m_pxCurrentNode == 0; }
    T *GetCurrent() const { return m_pxCurrentNode->m_pxObject; }
    void Next()
    {
        if (m_pxCurrentNode) m_pxCurrentNode = m_pxCurrentNode->m_pxNext;
        else m_pxCurrentNode = m_pxList->m_pxHead;
    }
    void DeleteCurrent()
    {
        if (m_pxCurrentNode) {
            Asura_List_Node<T> *pxOld = m_pxCurrentNode;
            Next();
            m_pxList->RemoveFromList(pxOld->m_pxObject);
        }
    }
    Asura_List<T> *m_pxList;
    Asura_List_Node<T> *m_pxCurrentNode;
};

// Const list iterator; the ctor and Next's wrap-around both restart from the list's head.
template<class T> class Asura_List_ConstIt {
public:
    Asura_List_ConstIt(const Asura_List<T> &xList) : m_pxList(&xList) { Restart(); }
    const T *GetCurrent() const { return m_pxCurrentNode->m_pxObject; }
    void Next()
    {
        if (m_pxCurrentNode) m_pxCurrentNode = m_pxCurrentNode->m_pxNext;
        else Restart();
    }
    void Restart() { m_pxCurrentNode = m_pxList->m_pxHead; }
    bool Done() const { return m_pxCurrentNode == 0; }
    const Asura_List<T> *m_pxList;
    const Asura_List_Node<T> *m_pxCurrentNode;
};
typedef char AsuraListSize[sizeof(Asura_List<int>)==20?1:-1];
typedef char AsuraListNodeSize[sizeof(Asura_List_Node<int>)==12?1:-1];
#endif
