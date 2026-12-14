#ifndef ASURA_LBAABB_TREE_H
#define ASURA_LBAABB_TREE_H

#include "Asura_Bounding_Box.h"

class Asura_Chunk_Stream;
class Asura_Vector_3;

// Two LBAABB tree nodes, stored as signed-byte offsets of their left and right children's boxes.
class Asura_LBAABB_Tree_Double_Node {
public:
    void ReadFromChunkStream(Asura_Chunk_Stream &xStream);

    union {
        struct {
            char m_cNode1LeftOffsetX;
            char m_cNode1LeftOffsetY;
            char m_cNode1LeftOffsetZ;
            char m_cNode1RightOffsetX;
            char m_cNode1RightOffsetY;
            char m_cNode1RightOffsetZ;
            char m_cNode2LeftOffsetX;
            char m_cNode2LeftOffsetY;
            char m_cNode2LeftOffsetZ;
            char m_cNode2RightOffsetX;
            char m_cNode2RightOffsetY;
            char m_cNode2RightOffsetZ;
        };
        char m_acElements[12];
        char m_aacElements[2][6];
    };
};
typedef char AsuraLBAABBDoubleNodeSize[sizeof(Asura_LBAABB_Tree_Double_Node) == 12 ? 1 : -1];

// AABB tree: root box plus nodes, two per record (N nodes -> (N + 1) / 2 records). Read from chunk streams, tested
// against a box with a callback.
class Asura_LBAABB_Tree {
public:
    Asura_LBAABB_Tree();
    unsigned int m_uNumberOfNodes;                  // 0x00
    Asura_Bounding_Box m_xRootBoundingBox;          // 0x04
    Asura_LBAABB_Tree_Double_Node *m_pxNodes;       // 0x1C
    void ReadHeaderFromChunkStream(Asura_Chunk_Stream &xStream);
    void ReadTreeAndNodesFromChunkStream(Asura_Chunk_Stream &xStream);
    // Each test reports leaves through its callback; uThread selects one of the two traversal stacks.
    void TestTreeWithBB(const Asura_Bounding_Box &xTestBB, void (*pfnOutputCallback)(const unsigned int uIndex),
        const unsigned int uThread) const;
    void TestTreeWithRay(const Asura_Vector_3 &xRayOrigin, const Asura_Vector_3 &xRayDirection, float *pfDistance,
        void (*pfnRayTestCallback)(const unsigned int uIndex), const unsigned int uThread) const;
private:
    void TestTreeWithRay_VertDown(const Asura_Vector_3 &xRayOrigin, float *pfDistance,
        void (*pfnRayTestCallback)(const unsigned int uIndex), const unsigned int uThread) const;
public:
    // Defined in Asura_Module.cpp.
    void DeleteNodes();
};
typedef char AsuraLBAABBTreeSize[sizeof(Asura_LBAABB_Tree) == 32 ? 1 : -1];

// Traversal stack entry: node index and that node's bounding box.
class Asura_LBAABB_Tree_StackElement {
public:
    unsigned int m_uIndex;
    Asura_Bounding_Box m_xBB;
};
typedef char AsuraLBAABBTreeStackElementSize[sizeof(Asura_LBAABB_Tree_StackElement) == 28 ? 1 : -1];

// Starts empty; root box elements set to +1e30 and -1e30.
inline Asura_LBAABB_Tree::Asura_LBAABB_Tree()
{
    m_uNumberOfNodes = 0;
    m_xRootBoundingBox.m_fElement[0] = 1.0e30f;
    m_xRootBoundingBox.m_fElement[2] = 1.0e30f;
    m_xRootBoundingBox.m_fElement[4] = 1.0e30f;
    m_xRootBoundingBox.m_fElement[1] = -1.0e30f;
    m_xRootBoundingBox.m_fElement[3] = -1.0e30f;
    m_xRootBoundingBox.m_fElement[5] = -1.0e30f;
    m_pxNodes = 0;
}

#endif
