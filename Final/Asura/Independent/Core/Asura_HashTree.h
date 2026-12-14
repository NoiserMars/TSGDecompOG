#ifndef ASURA_HASHTREE_H
#define ASURA_HASHTREE_H

#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Handle.h"

// Hash tree node: hash, the index it maps to, lower / higher children.
class Asura_HashTree_Node {
public:
    Asura_HashTree_Node(unsigned int uHash, int iIndex)
    {
        m_pxLower = 0;
        m_pxHigher = 0;
        m_uHash = uHash;
        m_iIndex = iIndex;
    }
    unsigned int m_uHash;                       // 0x0
    int m_iIndex;                               // 0x4
    Asura_HashTree_Node *m_pxLower;             // 0x8
    Asura_HashTree_Node *m_pxHigher;            // 0xC
};
typedef char AsuraHashTreeNodeSize[sizeof(Asura_HashTree_Node) == 16 ? 1 : -1];

// Binary tree mapping hashes to indices. A new node takes the next index, or a handle from the tree's handle list
// when it has one.
class Asura_HashTree {
public:
    Asura_HashTree()
    {
        m_iNumberOfNodes = 0;
        m_pxFirstRoot = 0;
        m_iMaximumNodes = 0x7fffffff;
        m_puHandleList = 0;
    }
    ~Asura_HashTree()
    {
        if (m_pxFirstRoot) FreeAllRecursive(m_pxFirstRoot);
        if (m_puHandleList) delete m_puHandleList;
    }
    void Reset()
    {
        if (m_pxFirstRoot) FreeAllRecursive(m_pxFirstRoot);
        m_iNumberOfNodes = 0;
        m_pxFirstRoot = 0;
        if (m_puHandleList)
        {
            m_puHandleList->Reset();
        }
    }
    // Found: returns true with the hash's index. Otherwise, if asked, adds a node where the search ended (returning its
    // new index) and returns false.
    bool FindNodeIndexByHash(unsigned int uSearchHash, bool bAddToTreeIfRequired, int &iIndex)
    {
        if (!m_pxFirstRoot)
        {
            if (!bAddToTreeIfRequired) return false;
            m_pxFirstRoot = new Asura_HashTree_Node(uSearchHash, m_iNumberOfNodes++);
            if (m_puHandleList) m_puHandleList->GetNewHandle(m_pxFirstRoot->m_iIndex);
            iIndex = m_pxFirstRoot->m_iIndex;
            return false;
        }
        Asura_HashTree_Node **ppxNode = &m_pxFirstRoot;
        while (*ppxNode) {
            Asura_HashTree_Node *pxNode = *ppxNode;
            if (pxNode->m_uHash == uSearchHash) { iIndex = pxNode->m_iIndex; return true; }
            ppxNode = uSearchHash < pxNode->m_uHash ? &pxNode->m_pxLower : &pxNode->m_pxHigher;
        }
        if (!bAddToTreeIfRequired) return false;
        *ppxNode = new Asura_HashTree_Node(uSearchHash, m_iNumberOfNodes++);
        if (m_puHandleList) m_puHandleList->GetNewHandle((*ppxNode)->m_iIndex);
        iIndex = (*ppxNode)->m_iIndex;
        return false;
    }
    int GetNumberOfNodes() const { return m_iNumberOfNodes; }
private:
    void FreeAllRecursive(Asura_HashTree_Node *pxNode);

    Asura_HashTree_Node *m_pxFirstRoot;         // 0x0
    Asura_Handle_List *m_puHandleList;          // 0x4
    int m_iNumberOfNodes;                       // 0x8
    int m_iMaximumNodes;                        // 0xC
};
typedef char AsuraHashTreeSize[sizeof(Asura_HashTree) == 16 ? 1 : -1];

// Frees a node and everything below it.
inline void Asura_HashTree::FreeAllRecursive(Asura_HashTree_Node *pxNode)
{
    if (pxNode->m_pxLower)
    {
        FreeAllRecursive(pxNode->m_pxLower);
    }
    if (pxNode->m_pxHigher)
    {
        FreeAllRecursive(pxNode->m_pxHigher);
    }
    delete pxNode;
}

#endif
