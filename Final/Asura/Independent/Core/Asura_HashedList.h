#ifndef ASURA_HASHEDLIST_H
#define ASURA_HASHEDLIST_H

#include "Asura_Guid.h"

// Hashed lists: objects kept in buckets by their GUID, and the iterators that walk them.
extern "C" void free(void *);

// Hashed-list node: object, next node in the bucket, deleted mark.
template <class T> class Asura_Hashed_Node {
public:
    T *m_pxObject;
    Asura_Hashed_Node *m_pxNext;
    bool m_bDeleted;
};

//-----------------------------------------------------------------------------
// Purpose: Objects hashed by GUID into a power-of-two number of buckets.
//-----------------------------------------------------------------------------
// During an iteration removal only marks a node deleted; the last iteration to finish frees the marked nodes.
// Ctor, dtor and Clear are defined per list in the owning .cpp files.
template <class T> class Asura_Hashed_List {
public:
    bool IsEmpty() const {
        Asura_Hashed_Node<T> **ppxHeadOfList = m_ppxHeadOfList;
        if (!ppxHeadOfList) return true;
        for (unsigned int i = 0; i < m_uHashSize; ++i)
            if (ppxHeadOfList[i]) return false;
        return true;
    }
    inline Asura_Hashed_List(const unsigned int uLog2HashSize = 2);
    inline ~Asura_Hashed_List();
    inline void Clear();
    inline void StartIteration() const;
    inline void FinishIteration() const;
    Asura_Hashed_Node<T> **m_ppxHeadOfList;
    unsigned int m_uHashSize;
    mutable unsigned int m_uNumIterationsInProgress;   // changed by the const iteration members
    // The bucket of a key.
    int GetHashIndex(const unsigned int uHash) const { return uHash & (m_uHashSize - 1); }
    void AddToList(T *object)
    {
        unsigned int index = GetHashIndex(object->GetGuid());
        Asura_Hashed_Node<T> *node = new Asura_Hashed_Node<T>;
        node->m_pxObject = object;
        node->m_pxNext = m_ppxHeadOfList[index];
        node->m_bDeleted = false;
        m_ppxHeadOfList[index] = node;
    }
    // Finds an object by GUID (999 is no object); destroyed objects only when asked, deleted nodes never.
    T *FindObject(const unsigned int uGuid, const bool bIncludeDestroyed) const
    {
        if (uGuid == ASURA_GUID_UNREGISTERED) return 0;
        for (Asura_Hashed_Node<T> *pxNode = m_ppxHeadOfList[GetHashIndex(uGuid)]; pxNode; pxNode = pxNode->m_pxNext) {
            if (uGuid == pxNode->m_pxObject->GetGuid()) {
                if (!bIncludeDestroyed)
                    if (pxNode->m_pxObject->IsDestroyed()) continue;
                if (!pxNode->m_bDeleted) return pxNode->m_pxObject;
            }
        }
        return 0;
    }
    // Same lookup for a guid held elsewhere (read where it's kept).
    T *FindEntity(const unsigned int &uGuid, const bool bIncludeDestroyed) const
    {
        if (uGuid == ASURA_GUID_UNREGISTERED) return 0;
        for (Asura_Hashed_Node<T> *pxNode = m_ppxHeadOfList[GetHashIndex(uGuid)]; pxNode; pxNode = pxNode->m_pxNext) {
            if (uGuid == pxNode->m_pxObject->GetGuid()) {
                if (!bIncludeDestroyed)
                    if (pxNode->m_pxObject->IsDestroyed()) continue;
                if (!pxNode->m_bDeleted) return pxNode->m_pxObject;
            }
        }
        return 0;
    }
    // Unlinks and frees the object's node, or only marks it deleted while an iteration is in progress.
    void RemoveFromList(T *object)
    {
        unsigned int index = GetHashIndex(object->GetGuid());
        Asura_Hashed_Node<T> *previous = 0;
        for (Asura_Hashed_Node<T> *node = m_ppxHeadOfList[index]; node; previous = node, node = node->m_pxNext) {
            if (node->m_pxObject == object) {
                if (m_uNumIterationsInProgress) {
                    node->m_bDeleted = true;
                } else {
                    if (previous)
                        previous->m_pxNext = node->m_pxNext;
                    else
                        m_ppxHeadOfList[index] = node->m_pxNext;
                    delete node;
                }
                return;
            }
        }
    }
};

// Even a const traversal bumps the list's iteration count; the last iteration to finish frees the nodes
// RemoveFromList only marked deleted.
template <class T> inline void Asura_Hashed_List<T>::StartIteration() const
{
    ++m_uNumIterationsInProgress;
}
template <class T> inline void Asura_Hashed_List<T>::FinishIteration() const
{
    if (!--m_uNumIterationsInProgress) {
        Asura_Hashed_Node<T> *previous;
        for (unsigned int i = 0; i < m_uHashSize; ++i) {
            Asura_Hashed_Node<T> *node = m_ppxHeadOfList[i];
            previous = 0;
            while (node) {
                if (node->m_bDeleted) {
                    if (previous) previous->m_pxNext = node->m_pxNext;
                    else m_ppxHeadOfList[i] = node->m_pxNext;
                    Asura_Hashed_Node<T> *removed = node;
                    node = node->m_pxNext;
                    free(removed);
                } else {
                    previous = node;
                    node = node->m_pxNext;
                }
            }
        }
    }
}

// Plain hashed-list walk for the force fields and the vision sense. Compared with Asura_Hashed_List_It: leaves the
// iteration count alone, doesn't skip deleted nodes or destroyed objects, no dtor. The ctor moves to the first node.
template <class T> class Asura_Hashed_List_UncountedIt {
public:
    Asura_Hashed_List_UncountedIt(Asura_Hashed_List<T> *pxList)
    {
        m_pxList = pxList;
        m_uHashIndex = 0;
        m_pxCurrentNode = 0;
        Next();
    }
    void Next()
    {
        if (m_pxCurrentNode)
            goto advance;
        for (; m_uHashIndex < m_pxList->m_uHashSize; ++m_uHashIndex) {
            m_pxCurrentNode = m_pxList->m_ppxHeadOfList[m_uHashIndex];
            while (m_pxCurrentNode) {
                return;
advance:
                m_pxCurrentNode = m_pxCurrentNode->m_pxNext;
            }
        }
    }
    T *GetCurrent() const { return m_pxCurrentNode->m_pxObject; }
    // Moves on, then takes the object it was at out of the list.
    void DeleteCurrent()
    {
        Asura_Hashed_Node<T> *pxNode = m_pxCurrentNode;
        Next();
        m_pxList->RemoveFromList(pxNode->m_pxObject);
    }
    bool Done() const { return m_pxCurrentNode == 0; }

    Asura_Hashed_List<T> *m_pxList;
    unsigned int m_uHashIndex;
    Asura_Hashed_Node<T> *m_pxCurrentNode;
};

// Hashed-list iterator. Counts as an iteration in progress from ctor to dtor; skips deleted nodes and, when asked,
// destroyed objects.
template <class T> class Asura_Hashed_List_It {
public:
    Asura_Hashed_List_It(const Asura_Hashed_List<T> *list, const bool includeDestroyed = true)
    {
        m_pxList = list;
        m_pxList->StartIteration();
        m_uHashIndex = 0;
        m_pxCurrentNode = 0;
        Next(includeDestroyed);
    }
    ~Asura_Hashed_List_It() { m_pxList->FinishIteration(); }
    T *GetCurrent() const { return m_pxCurrentNode->m_pxObject; }
    // Always skips deleted nodes; skips destroyed objects only when asked.
    void Next(const bool includeDestroyed = true)
    {
        if (m_pxCurrentNode) goto advance;
        for (; m_uHashIndex < m_pxList->m_uHashSize; ++m_uHashIndex) {
            m_pxCurrentNode = m_pxList->m_ppxHeadOfList[m_uHashIndex];
            while (m_pxCurrentNode) {
                if (!includeDestroyed)
                    if (m_pxCurrentNode->m_pxObject->IsDestroyed()) goto advance;
                if (!m_pxCurrentNode->m_bDeleted) return;
advance:
                m_pxCurrentNode = m_pxCurrentNode->m_pxNext;
            }
        }
    }
    bool Done() const { return m_pxCurrentNode == 0; }
protected:
    const Asura_Hashed_List<T> *m_pxList;
    unsigned int m_uHashIndex;
    Asura_Hashed_Node<T> *m_pxCurrentNode;
};

// Hashed-list iterator, const access to the objects.
template <class T> class Asura_Hashed_List_ConstIt : public Asura_Hashed_List_It<T> {
public:
    explicit Asura_Hashed_List_ConstIt(const Asura_Hashed_List<T> *list) : Asura_Hashed_List_It<T>(list) {}
    const T *GetCurrent() const { return this->m_pxCurrentNode->m_pxObject; }
};

// Shared entity lookup. GUID 999 -> no entity; otherwise the entity in the GUID's bucket with that GUID, not
// destroyed, node not deleted.
template <class T> inline T *FindAttractorParent(const Asura_Hashed_List<T> &list,
                                               unsigned int guid)
{
    if (guid == 999) return 0;
    Asura_Hashed_Node<T> *node = list.m_ppxHeadOfList[guid & (list.m_uHashSize - 1)];
    while (node) {
        if (guid == node->m_pxObject->Guid)
            if (!((node->m_pxObject->m_uClassificationAndFlags >> 15) & 1))
                if (!node->m_bDeleted) return node->m_pxObject;
        node = node->m_pxNext;
    }
    return 0;
}

#endif
