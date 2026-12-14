#ifndef ASURA_RANDTREE_H
#define ASURA_RANDTREE_H

#include "Asura_Random.h"

class Asura_Handle_List;

// Randomised tree node: key, mapped index, lower / higher children, subtree node count (itself included).
template <class T> class Asura_RandTree_Node {
public:
    Asura_RandTree_Node(const T xKey, int iIndex)
    {
        m_xKey = xKey;
        m_iIndex = iIndex;
        m_pxLower = 0;
        m_pxHigher = 0;
        m_uNumberOfNodes = 1;
    }
    ~Asura_RandTree_Node() {}
    unsigned int GetNumberOfNodes() const { return m_uNumberOfNodes; }
    // Recounts the subtree from the children's counts.
    void ReCalcNumberOfNodes()
    {
        unsigned int uLower = m_pxLower ? m_pxLower->m_uNumberOfNodes : 0;
        unsigned int uHigher = m_pxHigher ? m_pxHigher->m_uNumberOfNodes : 0;
        m_uNumberOfNodes = uLower + uHigher + 1;
    }

    T m_xKey;                                           // 0x00
    int m_iIndex;                                       // 0x04
    Asura_RandTree_Node<T> *m_pxLower;                  // 0x08
    Asura_RandTree_Node<T> *m_pxHigher;                 // 0x0C
    unsigned int m_uNumberOfNodes;                      // 0x10
};

// Randomised BST, key -> index. A new key goes in at a subtree's root with probability 1 / (subtree size + 1); a
// join picks either root in proportion to its size. Balanced on average. New node takes the next index, or a
// handle from the tree's handle list if it has one.
template <class T> class Asura_RandTree {
public:
    Asura_RandTree()
    {
        m_iNumberOfNodes = 0;
        m_pxFirstRoot = 0;
        m_iMaximumNodes = 0x7fffffff;
        m_puHandleList = 0;
    }
    ~Asura_RandTree()
    {
        FreeAll();
        if (m_puHandleList)
            delete m_puHandleList;
    }
    // Frees every node and restarts the indices.
    void Reset()
    {
        FreeAll();
        m_iNumberOfNodes = 0;
        m_pxFirstRoot = 0;
        if (m_puHandleList)
            m_puHandleList->Reset();
    }
    // The index of the node with this key, or -1.
    int FindNodeIndexByKey(T xKey) const { return FindNodeIndexByKeyRecursive(m_pxFirstRoot, xKey); }
    // Adds the key, outputs its index; true if it was already there.
    bool InsertKey(T xKey, int &iIndex) { return InsertKeyRecursive(&m_pxFirstRoot, xKey, iIndex); }
    // Removes the key, outputs its old index. The node holding the last index takes that index over.
    bool DeleteNodeByKey(T xKey, int &iIndex)
    {
        if (DeleteNodeByKeyInternal(&m_pxFirstRoot, xKey, iIndex)) {
            if (m_pxFirstRoot) {
                Asura_RandTree_Node<T> *pxNode = FindNodeByIndexRecursive(m_pxFirstRoot, m_iNumberOfNodes);
                if (pxNode)
                    pxNode->m_iIndex = iIndex;
            }
            return true;
        }
        return false;
    }
    int GetNumberOfNodes() const { return m_iNumberOfNodes; }

private:
    void FreeAll()
    {
        if (m_pxFirstRoot)
            FreeAllRecursive(m_pxFirstRoot);
    }
    void FreeAllRecursive(Asura_RandTree_Node<T> *pxNode);
    Asura_RandTree_Node<T> *FindNodeByIndexRecursive(Asura_RandTree_Node<T> *__pxNode, int __iIndex) const;
    int FindNodeIndexByKeyRecursive(Asura_RandTree_Node<T> *pxNode, T xKey) const;
    bool InsertKeyRecursive(Asura_RandTree_Node<T> **ppxNode, T xKey, int &iIndex);
    void AddNode(Asura_RandTree_Node<T> **ppxNode, T xKey, int &iIndex);
    bool InsertNodeAtRoot(Asura_RandTree_Node<T> **ppxNode, T xKey, int &iIndex);
    void RotateRight(Asura_RandTree_Node<T> **ppxNode);
    void RotateLeft(Asura_RandTree_Node<T> **ppxNode);
    bool DeleteNodeByKeyInternal(Asura_RandTree_Node<T> **ppxRootNode, T xKey, int &iOutputIndex);
    Asura_RandTree_Node<T> *JoinNodes(Asura_RandTree_Node<T> **ppxRoot1, Asura_RandTree_Node<T> **ppxRoot2);

    Asura_RandTree_Node<T> *m_pxFirstRoot;              // 0x00
    Asura_Handle_List *m_puHandleList;                  // 0x04
    int m_iNumberOfNodes;                               // 0x08
    int m_iMaximumNodes;                                // 0x0C
};

template <class T> inline void Asura_RandTree<T>::FreeAllRecursive(Asura_RandTree_Node<T> *pxNode)
{
    if (pxNode->m_pxLower)
        FreeAllRecursive(pxNode->m_pxLower);
    if (pxNode->m_pxHigher)
        FreeAllRecursive(pxNode->m_pxHigher);
    delete pxNode;
}

template <class T>
inline Asura_RandTree_Node<T> *Asura_RandTree<T>::FindNodeByIndexRecursive(Asura_RandTree_Node<T> *__pxNode, int __iIndex) const
{
    if (__pxNode->m_iIndex == __iIndex)
        return __pxNode;
    Asura_RandTree_Node<T> *pxRetVal = 0;
    if (__pxNode->m_pxLower)
        pxRetVal = FindNodeByIndexRecursive(__pxNode->m_pxLower, __iIndex);
    if (!pxRetVal && __pxNode->m_pxHigher)
        pxRetVal = FindNodeByIndexRecursive(__pxNode->m_pxHigher, __iIndex);
    return pxRetVal;
}

template <class T> inline int Asura_RandTree<T>::FindNodeIndexByKeyRecursive(Asura_RandTree_Node<T> *pxNode, T xKey) const
{
    if (!pxNode)
        return -1;
    if (pxNode->m_xKey == xKey)
        return pxNode->m_iIndex;
    return FindNodeIndexByKeyRecursive(xKey < pxNode->m_xKey ? pxNode->m_pxLower : pxNode->m_pxHigher, xKey);
}

template <class T> inline bool Asura_RandTree<T>::InsertKeyRecursive(Asura_RandTree_Node<T> **ppxNode, T xKey, int &iIndex)
{
    if (!*ppxNode) {
        AddNode(ppxNode, xKey, iIndex);
        return false;
    }
    if ((*ppxNode)->m_xKey == xKey) {
        iIndex = (*ppxNode)->m_iIndex;
        return true;
    }
    float fRootInsertProbability = 1.0f / (float)((*ppxNode)->m_uNumberOfNodes + 1);
    if (Asura_Random::GetFloat() < fRootInsertProbability)
        return InsertNodeAtRoot(ppxNode, xKey, iIndex);
    if (xKey < (*ppxNode)->m_xKey) {
        if (!InsertKeyRecursive(&(*ppxNode)->m_pxLower, xKey, iIndex)) {
            (*ppxNode)->m_uNumberOfNodes++;
            return false;
        }
        return true;
    }
    if (!InsertKeyRecursive(&(*ppxNode)->m_pxHigher, xKey, iIndex)) {
        (*ppxNode)->m_uNumberOfNodes++;
        return false;
    }
    return true;
}

template <class T> inline void Asura_RandTree<T>::AddNode(Asura_RandTree_Node<T> **ppxNode, T xKey, int &iIndex)
{
    *ppxNode = new Asura_RandTree_Node<T>(xKey, m_iNumberOfNodes++);
    if (m_puHandleList)
        m_puHandleList->GetNewHandle((*ppxNode)->m_iIndex);
    iIndex = (*ppxNode)->m_iIndex;
}

template <class T> inline bool Asura_RandTree<T>::InsertNodeAtRoot(Asura_RandTree_Node<T> **ppxNode, T xKey, int &iIndex)
{
    if (!*ppxNode) {
        AddNode(ppxNode, xKey, iIndex);
        return false;
    }
    if (xKey == (*ppxNode)->m_xKey) {
        iIndex = (*ppxNode)->m_iIndex;
        return true;
    }
    if (xKey < (*ppxNode)->m_xKey) {
        if (!InsertNodeAtRoot(&(*ppxNode)->m_pxLower, xKey, iIndex)) {
            RotateRight(ppxNode);
            return false;
        }
        return true;
    }
    if (!InsertNodeAtRoot(&(*ppxNode)->m_pxHigher, xKey, iIndex)) {
        RotateLeft(ppxNode);
        return false;
    }
    return true;
}

template <class T> inline void Asura_RandTree<T>::RotateRight(Asura_RandTree_Node<T> **ppxNode)
{
    if (*ppxNode) {
        Asura_RandTree_Node<T> *pxRoot = *ppxNode;
        Asura_RandTree_Node<T> *pxNewRoot = pxRoot->m_pxLower;
        Asura_RandTree_Node<T> *pxMiddle = pxNewRoot->m_pxHigher;
        *ppxNode = pxNewRoot;
        pxNewRoot->m_pxHigher = pxRoot;
        pxRoot->m_pxLower = pxMiddle;
        pxNewRoot->m_pxHigher->ReCalcNumberOfNodes();
        pxNewRoot->ReCalcNumberOfNodes();
    }
}

template <class T> inline void Asura_RandTree<T>::RotateLeft(Asura_RandTree_Node<T> **ppxNode)
{
    if (*ppxNode) {
        Asura_RandTree_Node<T> *pxRoot = *ppxNode;
        Asura_RandTree_Node<T> *pxNewRoot = pxRoot->m_pxHigher;
        Asura_RandTree_Node<T> *pxMiddle = pxNewRoot->m_pxLower;
        *ppxNode = pxNewRoot;
        pxNewRoot->m_pxLower = pxRoot;
        pxRoot->m_pxHigher = pxMiddle;
        pxNewRoot->m_pxLower->ReCalcNumberOfNodes();
        pxNewRoot->ReCalcNumberOfNodes();
    }
}

template <class T>
inline bool Asura_RandTree<T>::DeleteNodeByKeyInternal(Asura_RandTree_Node<T> **ppxRootNode, T xKey, int &iOutputIndex)
{
    if (!*ppxRootNode)
        return false;
    if ((*ppxRootNode)->m_xKey == xKey) {
        iOutputIndex = (*ppxRootNode)->m_iIndex;
        Asura_RandTree_Node<T> *pxNewRoot = JoinNodes(&(*ppxRootNode)->m_pxLower, &(*ppxRootNode)->m_pxHigher);
        delete *ppxRootNode;
        m_iNumberOfNodes--;
        *ppxRootNode = pxNewRoot;
        if (pxNewRoot)
            pxNewRoot->ReCalcNumberOfNodes();
        return true;
    }
    if (xKey < (*ppxRootNode)->m_xKey) {
        if (DeleteNodeByKeyInternal(&(*ppxRootNode)->m_pxLower, xKey, iOutputIndex)) {
            (*ppxRootNode)->ReCalcNumberOfNodes();
            return true;
        }
        return false;
    }
    if (DeleteNodeByKeyInternal(&(*ppxRootNode)->m_pxHigher, xKey, iOutputIndex)) {
        (*ppxRootNode)->ReCalcNumberOfNodes();
        return true;
    }
    return false;
}

template <class T>
inline Asura_RandTree_Node<T> *Asura_RandTree<T>::JoinNodes(Asura_RandTree_Node<T> **ppxRoot1, Asura_RandTree_Node<T> **ppxRoot2)
{
    if (!*ppxRoot1)
        return *ppxRoot2;
    if (!*ppxRoot2)
        return *ppxRoot1;
    float fProbabilityForRoot1 = (float)(*ppxRoot1)->m_uNumberOfNodes /
                                 (float)((*ppxRoot1)->m_uNumberOfNodes + (*ppxRoot2)->m_uNumberOfNodes);
    if (Asura_Random::GetFloat() < fProbabilityForRoot1) {
        (*ppxRoot1)->m_pxHigher = JoinNodes(&(*ppxRoot1)->m_pxHigher, ppxRoot2);
        (*ppxRoot1)->ReCalcNumberOfNodes();
        return *ppxRoot1;
    }
    (*ppxRoot2)->m_pxLower = JoinNodes(ppxRoot1, &(*ppxRoot2)->m_pxLower);
    (*ppxRoot2)->ReCalcNumberOfNodes();
    return *ppxRoot2;
}

typedef char AsuraRandTreeSize[sizeof(Asura_RandTree<unsigned int>) == 16 ? 1 : -1];
typedef char AsuraRandTreeNodeSize[sizeof(Asura_RandTree_Node<unsigned int>) == 20 ? 1 : -1];

#endif
