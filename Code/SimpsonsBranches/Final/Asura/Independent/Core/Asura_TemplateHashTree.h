#ifndef ASURA_TEMPLATE_HASH_TREE_H
#define ASURA_TEMPLATE_HASH_TREE_H
class Asura_Chunk_Stream;
// Hash tree node: hash, element, lower and higher children.
template <class T> class Asura_TemplateHashTree_Node {
public:
    // Element constructed first, then both children cleared and the hash stored.
    Asura_TemplateHashTree_Node(const unsigned int uHash)
    {
        m_pxLower = 0;
        m_pxHigher = 0;
        m_uHash = uHash;
    }
    Asura_TemplateHashTree_Node(const unsigned int uHash, Asura_Chunk_Stream &xStream) : m_xData(uHash, xStream)
    {
        m_pxLower = 0;
        m_pxHigher = 0;
        m_uHash = uHash;
    }
    Asura_TemplateHashTree_Node(const unsigned int uHash, const T &xData) : m_xData(xData)
    {
        m_pxLower = 0;
        m_pxHigher = 0;
        m_uHash = uHash;
    }
    unsigned int m_uHash;                              // 0x00
    T m_xData;                                         // 0x04
    Asura_TemplateHashTree_Node<T> *m_pxLower;
    Asura_TemplateHashTree_Node<T> *m_pxHigher;
};
// Layout checks
class Simp_Move;
typedef char MoveTreeNodeSize[sizeof(Asura_TemplateHashTree_Node<Simp_Move *>) == 16 ? 1 : -1];
#define MOVE_TREE_NODE_OFFSET(field, offset) \
    typedef char MoveTreeNode_##field[(unsigned)&((Asura_TemplateHashTree_Node<Simp_Move *> *)0)->field == offset ? 1 : -1]
MOVE_TREE_NODE_OFFSET(m_uHash, 0);
MOVE_TREE_NODE_OFFSET(m_xData, 4);
MOVE_TREE_NODE_OFFSET(m_pxLower, 8);
MOVE_TREE_NODE_OFFSET(m_pxHigher, 12);
#undef MOVE_TREE_NODE_OFFSET

//-----------------------------------------------------------------------------
// Purpose: Binary tree of elements keyed by hash, with an optional parent tree searched after it. No node is added
//          during a traversal or when the hash is already present.
//-----------------------------------------------------------------------------
template <class T> class Asura_TemplateHashTree {
public:
    Asura_TemplateHashTree()
    {
        m_iNumberOfNodes = 0;
        m_pxFirstRoot = 0;
        m_bTraversalInProgress = false;
        m_pxDeletionHashList = 0;
        m_uNumberOfNodesToDelete = 0;
        m_pxParentTree = 0;
    }
    ~Asura_TemplateHashTree()
    {
        FreeAll();
        delete[] m_pxDeletionHashList;
        m_pxDeletionHashList = 0;
        m_uNumberOfNodesToDelete = 0;
    }
    void Reset()
    {
        FreeAll();
        delete[] m_pxDeletionHashList;
        m_pxDeletionHashList = 0;
        m_uNumberOfNodesToDelete = 0;
        m_iNumberOfNodes = 0;
        m_pxFirstRoot = 0;
    }
    T *AddNode(unsigned int uHash);
    T *AddNode(unsigned int uHash, Asura_Chunk_Stream &xStream);
    T *AddNode(unsigned int uHash, const T &xData);
    void FreeAll()
    {
        if (m_pxFirstRoot) FreeAllRecursive(m_pxFirstRoot);
    }
    // Removes the nodes deleted during a traversal and frees their list.
    void FreeDeletedNodesList()
    {
        if (m_pxDeletionHashList) {
            for (unsigned int i = 0; i < m_uNumberOfNodesToDelete; i++)
                delete UnlinkNodeByHash(m_pxDeletionHashList[i]);
            delete[] m_pxDeletionHashList;
            m_pxDeletionHashList = 0;
            m_uNumberOfNodesToDelete = 0;
        }
    }
    void FreeAllRecursive(Asura_TemplateHashTree_Node<T> *pxNode);
    void TraverseRecursive(Asura_TemplateHashTree_Node<T> *pxNode, void (*pfnFunc)(unsigned int, T *));
    // Left subtree, right subtree, then each node; nodes deleted during the traversal are removed afterwards.
    void Traverse(void (*pfnFunc)(unsigned int, T *))
    {
        m_bTraversalInProgress = true;
        if (m_pxFirstRoot)
            TraverseRecursive(m_pxFirstRoot, pfnFunc);
        FreeDeletedNodesList();
        m_bTraversalInProgress = false;
    }
    // Left subtree, right subtree, then the node; stops when the callback returns false. Nodes deleted during the
    // traversal are removed afterwards.
    void Traverse(bool (*pfnFunc)(unsigned int, T *, void *), void *pUserData)
    {
        m_bTraversalInProgress = true;
        if (m_pxFirstRoot)
            TraverseRecursive(m_pxFirstRoot, pfnFunc, pUserData);
        FreeDeletedNodesList();
        m_bTraversalInProgress = false;
    }
    bool TraverseRecursive(Asura_TemplateHashTree_Node<T> *pxNode, bool (*pfnFunc)(unsigned int, T *, void *),
                           void *pUserData);
    // Const traversals mark the tree as traversed but remove no nodes afterwards.
    void TraverseRecursive(Asura_TemplateHashTree_Node<T> *pxNode, void (*pfnFunc)(unsigned int, const T *)) const;
    void Traverse(void (*pfnFunc)(unsigned int, const T *)) const
    {
        const_cast<Asura_TemplateHashTree<T> *>(this)->m_bTraversalInProgress = true;
        if (m_pxFirstRoot)
            TraverseRecursive(m_pxFirstRoot, pfnFunc);
        const_cast<Asura_TemplateHashTree<T> *>(this)->m_bTraversalInProgress = false;
    }
    bool TraverseRecursive(Asura_TemplateHashTree_Node<T> *pxNode, bool (*pfnFunc)(unsigned int, const T *, void *),
                           void *pUserData) const;
    void Traverse(bool (*pfnFunc)(unsigned int, const T *, void *), void *pUserData) const
    {
        const_cast<Asura_TemplateHashTree<T> *>(this)->m_bTraversalInProgress = true;
        if (m_pxFirstRoot)
            TraverseRecursive(m_pxFirstRoot, pfnFunc, pUserData);
        const_cast<Asura_TemplateHashTree<T> *>(this)->m_bTraversalInProgress = false;
    }
    T *GetDataByHash(unsigned int, bool) const;
    // Deletes the node with this hash. During a traversal the hash is queued for Traverse to remove afterwards.
    bool DeleteNodeByHash(unsigned int uHash)
    {
        if (m_bTraversalInProgress) {
            if (!m_pxDeletionHashList)
                m_pxDeletionHashList = new unsigned int[m_iNumberOfNodes];
            m_pxDeletionHashList[m_uNumberOfNodesToDelete++] = uHash;
            return true;
        }
        Asura_TemplateHashTree_Node<T> *pxNode = UnlinkNodeByHash(uHash);
        if (pxNode) {
            delete pxNode;
            return true;
        }
        return false;
    }
    Asura_TemplateHashTree_Node<T> *UnlinkNodeByHash(unsigned int uHash);
    Asura_TemplateHashTree_Node<T> *m_pxFirstRoot;      // 0x00
    int m_iNumberOfNodes;                               // 0x04
    bool m_bTraversalInProgress;                        // 0x08
    unsigned int *m_pxDeletionHashList;                 // 0x0C
    unsigned int m_uNumberOfNodesToDelete;              // 0x10
    Asura_TemplateHashTree<T> *m_pxParentTree;          // 0x14
};

// Element by hash: binary walk, then the parent tree if there is one and bSearchParent is set.
// NOTE: explicitly inline, so each file's copy lands right after its first caller, as in the original.
template <class T> inline T *Asura_TemplateHashTree<T>::GetDataByHash(unsigned int uHash, bool bSearchParent) const
{
    Asura_TemplateHashTree_Node<T> *const *ppxNode = &m_pxFirstRoot;
    while (*ppxNode) {
        Asura_TemplateHashTree_Node<T> *node = *ppxNode;
        if (node->m_uHash == uHash) return &node->m_xData;
        ppxNode = uHash < node->m_uHash ? &node->m_pxLower : &node->m_pxHigher;
    }
    if (m_pxParentTree)
        if (bSearchParent) return m_pxParentTree->GetDataByHash(uHash, true);
    return 0;
}

template <class T> inline void Asura_TemplateHashTree<T>::TraverseRecursive(Asura_TemplateHashTree_Node<T> *pxNode,
                                                                    void (*pfnFunc)(unsigned int, T *))
{
    if (pxNode->m_pxLower)
        TraverseRecursive(pxNode->m_pxLower, pfnFunc);
    if (pxNode->m_pxHigher)
        TraverseRecursive(pxNode->m_pxHigher, pfnFunc);
    pfnFunc(pxNode->m_uHash, &pxNode->m_xData);
}

template <class T> inline bool Asura_TemplateHashTree<T>::TraverseRecursive(Asura_TemplateHashTree_Node<T> *pxNode,
                                                                    bool (*pfnFunc)(unsigned int, T *, void *),
                                                                    void *pUserData)
{
    if (pxNode->m_pxLower && !TraverseRecursive(pxNode->m_pxLower, pfnFunc, pUserData))
        return false;
    if (pxNode->m_pxHigher && !TraverseRecursive(pxNode->m_pxHigher, pfnFunc, pUserData))
        return false;
    return pfnFunc(pxNode->m_uHash, &pxNode->m_xData, pUserData);
}

template <class T> inline void Asura_TemplateHashTree<T>::TraverseRecursive(Asura_TemplateHashTree_Node<T> *pxNode,
                                                                    void (*pfnFunc)(unsigned int, const T *)) const
{
    if (pxNode->m_pxLower)
        TraverseRecursive(pxNode->m_pxLower, pfnFunc);
    if (pxNode->m_pxHigher)
        TraverseRecursive(pxNode->m_pxHigher, pfnFunc);
    pfnFunc(pxNode->m_uHash, &pxNode->m_xData);
}

template <class T> inline bool Asura_TemplateHashTree<T>::TraverseRecursive(Asura_TemplateHashTree_Node<T> *pxNode,
                                                                    bool (*pfnFunc)(unsigned int, const T *, void *),
                                                                    void *pUserData) const
{
    if (pxNode->m_pxLower && !TraverseRecursive(pxNode->m_pxLower, pfnFunc, pUserData))
        return false;
    if (pxNode->m_pxHigher && !TraverseRecursive(pxNode->m_pxHigher, pfnFunc, pUserData))
        return false;
    return pfnFunc(pxNode->m_uHash, &pxNode->m_xData, pUserData);
}

// Unlinks the node with this hash and returns it, or 0. With both children, the lower or higher subtree takes its
// place by the node count's parity and the other is re-hung below it.
template <class T> inline Asura_TemplateHashTree_Node<T> *Asura_TemplateHashTree<T>::UnlinkNodeByHash(unsigned int uHash)
{
    if (!m_pxFirstRoot)
        return 0;
    Asura_TemplateHashTree_Node<T> **ppxNode = &m_pxFirstRoot;
    while (*ppxNode) {
        if ((*ppxNode)->m_uHash == uHash)
            break;
        ppxNode = uHash < (*ppxNode)->m_uHash ? &(*ppxNode)->m_pxLower : &(*ppxNode)->m_pxHigher;
    }
    Asura_TemplateHashTree_Node<T> *pxNode = *ppxNode;
    if (!pxNode)
        return 0;
    if (pxNode->m_pxLower && pxNode->m_pxHigher) {
        Asura_TemplateHashTree_Node<T> *pxOrphan;
        if (m_iNumberOfNodes % 2) {
            *ppxNode = pxNode->m_pxLower;
            pxOrphan = pxNode->m_pxHigher;
        } else {
            *ppxNode = pxNode->m_pxHigher;
            pxOrphan = pxNode->m_pxLower;
        }
        Asura_TemplateHashTree_Node<T> *pxAt = *ppxNode;
        for (;;) {
            if (pxAt->m_uHash < pxOrphan->m_uHash) {
                if (pxAt->m_pxHigher) {
                    pxAt = pxAt->m_pxHigher;
                } else {
                    pxAt->m_pxHigher = pxOrphan;
                    break;
                }
            } else {
                if (pxAt->m_pxLower) {
                    pxAt = pxAt->m_pxLower;
                } else {
                    pxAt->m_pxLower = pxOrphan;
                    break;
                }
            }
        }
    } else if (pxNode->m_pxLower) {
        *ppxNode = pxNode->m_pxLower;
    } else {
        *ppxNode = pxNode->m_pxHigher;
    }
    pxNode->m_pxLower = 0;
    pxNode->m_pxHigher = 0;
    m_iNumberOfNodes--;
    return pxNode;
}

// Frees the children, then the node (which destroys its element).
// NOTE: explicitly inline, so each file's copy lands where it's first needed, as in the original.
template <class T> inline void Asura_TemplateHashTree<T>::FreeAllRecursive(Asura_TemplateHashTree_Node<T> *pxNode)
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

// Adds a node for a new hash and returns its element; 0 during a traversal or when the hash is present.
template <class T> inline T *Asura_TemplateHashTree<T>::AddNode(unsigned int uHash)
{
    if (m_bTraversalInProgress) return 0;
    Asura_TemplateHashTree_Node<T> **ppxNode = &m_pxFirstRoot;
    while (*ppxNode) {
        Asura_TemplateHashTree_Node<T> *node = *ppxNode;
        if (node->m_uHash == uHash) return 0;
        ppxNode = uHash < node->m_uHash ? &node->m_pxLower : &node->m_pxHigher;
    }
    *ppxNode = new Asura_TemplateHashTree_Node<T>(uHash);
    m_iNumberOfNodes++;
    return &(*ppxNode)->m_xData;
}

template <class T> inline T *Asura_TemplateHashTree<T>::AddNode(unsigned int uHash, Asura_Chunk_Stream &xStream)
{
    if (m_bTraversalInProgress) return 0;
    Asura_TemplateHashTree_Node<T> **ppxNode = &m_pxFirstRoot;
    while (*ppxNode) {
        Asura_TemplateHashTree_Node<T> *node = *ppxNode;
        if (node->m_uHash == uHash) return 0;
        ppxNode = uHash < node->m_uHash ? &node->m_pxLower : &node->m_pxHigher;
    }
    *ppxNode = new Asura_TemplateHashTree_Node<T>(uHash, xStream);
    m_iNumberOfNodes++;
    return &(*ppxNode)->m_xData;
}

template <class T> inline T *Asura_TemplateHashTree<T>::AddNode(unsigned int uHash, const T &xData)
{
    if (m_bTraversalInProgress) return 0;
    Asura_TemplateHashTree_Node<T> **ppxNode = &m_pxFirstRoot;
    while (*ppxNode) {
        Asura_TemplateHashTree_Node<T> *node = *ppxNode;
        if (node->m_uHash == uHash) return 0;
        ppxNode = uHash < node->m_uHash ? &node->m_pxLower : &node->m_pxHigher;
    }
    *ppxNode = new Asura_TemplateHashTree_Node<T>(uHash, xData);
    m_iNumberOfNodes++;
    return &(*ppxNode)->m_xData;
}
typedef char AsuraTemplateHashTreeSize[sizeof(Asura_TemplateHashTree<int>) == 24 ? 1 : -1];
#define MOVE_TREE_OFFSET(field, offset) \
    typedef char MoveTreeOffset_##field[(unsigned)&((Asura_TemplateHashTree<int> *)0)->field == offset ? 1 : -1]
MOVE_TREE_OFFSET(m_pxFirstRoot, 0);
MOVE_TREE_OFFSET(m_iNumberOfNodes, 4);
MOVE_TREE_OFFSET(m_bTraversalInProgress, 8);
MOVE_TREE_OFFSET(m_pxDeletionHashList, 12);
MOVE_TREE_OFFSET(m_uNumberOfNodesToDelete, 16);
MOVE_TREE_OFFSET(m_pxParentTree, 20);
#undef MOVE_TREE_OFFSET

#endif
