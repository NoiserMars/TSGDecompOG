#ifndef ASURA_NAMETREE_H
#define ASURA_NAMETREE_H

// Name tree: binary tree of names, each with an index. Used to look skins' bones up by name.
#include "Asura_String.h"
#include "Asura_Handle.h"

// Name tree node: name, index, and the names sorting below and above it.
class Asura_NameTree_Node {
public:
    Asura_NameTree_Node(const char *pcName, int iIndex);
    ~Asura_NameTree_Node()
    {
    }

    Asura_String Name;                                      // 0x0
    int Index;                                              // 0xC
    Asura_NameTree_Node *Lower;                             // 0x10
    Asura_NameTree_Node *Higher;                            // 0x14
};
typedef char AsuraNameTreeNodeSize[sizeof(Asura_NameTree_Node) == 0x18 ? 1 : -1];

// Tree of names sorted for lookup; optional handle list hands out the indices. Dtor frees every node.
class Asura_NameTree {
public:
    Asura_NameTree()
    {
        NumberOfNodes = 0;
        FirstRoot = 0;
        MaximumNodes = 0x7fffffff;
        m_bIgnoreExtensions = true;
        HandleList = 0;
    }
    Asura_NameTree(int iMaximumNodes);
    virtual ~Asura_NameTree()
    {
        if (FirstRoot)
            FreeAllRecursive(FirstRoot);

        if (HandleList)
            delete HandleList;
    }
    void Reset();
    bool FindNodeIndexByName(const char *pcName, bool bIgnoreCase, int &iIndex);
    bool InsertNode(const char *pcName, int iIndex);
    int GetNumberOfNodes() const { return NumberOfNodes; }

private:
    void FreeAll();
    inline void FreeAllRecursive(Asura_NameTree_Node *nodePtr);

    Asura_NameTree_Node *FirstRoot;                         // 0x4
    Asura_Handle_List *HandleList;                          // 0x8
    int NumberOfNodes;                                      // 0xC
    int MaximumNodes;                                       // 0x10
protected:
    bool m_bIgnoreExtensions;                               // 0x14
};
typedef char AsuraNameTreeSize[sizeof(Asura_NameTree) == 0x18 ? 1 : -1];

// Frees a node and every node below it.
inline void Asura_NameTree::FreeAllRecursive(Asura_NameTree_Node *nodePtr)
{
    if (nodePtr->Lower != 0)
    {
        FreeAllRecursive(nodePtr->Lower);
    }
    if (nodePtr->Higher != 0)
    {
        FreeAllRecursive(nodePtr->Higher);
    }

    delete nodePtr;
}

#endif
