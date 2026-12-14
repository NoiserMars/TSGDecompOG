#ifndef ASURA_AABB_TREE_H
#define ASURA_AABB_TREE_H

// Static AABB tree, built once from a set of objects, then queried with a box or a ray. Only the members its users
// need are declared.
#include "Asura_Bounding_Box.h"

class Asura_Chunk_Stream;
class Asura_Vector_3;

// Tree node. Child boxes as byte fractions of the node's box, the two child indices, and flags for which child owns
// each face and whether each child is a leaf.
struct Asura_AABB_Tree_Node {
    void ReadFromChunkStream(Asura_Chunk_Stream &xStream);

    unsigned char uChildMinX;                           // 0x00
    unsigned char uChildMinY;                           // 0x01
    unsigned char uChildMinZ;                           // 0x02
    unsigned char uChildMaxX;                           // 0x03
    unsigned char uChildMaxY;                           // 0x04
    unsigned char uChildMaxZ;                           // 0x05
    unsigned short LeftIndex;                           // 0x06
    unsigned short RightIndex;                          // 0x08
    union {
        unsigned char m_ucFlags;                        // 0x0A
        struct {
            unsigned char MinXBelongsToLeft : 1;
            unsigned char MinYBelongsToLeft : 1;
            unsigned char MinZBelongsToLeft : 1;
            unsigned char MaxXBelongsToLeft : 1;
            unsigned char MaxYBelongsToLeft : 1;
            unsigned char MaxZBelongsToLeft : 1;
            unsigned char LeftIsLeaf : 1;
            unsigned char RightIsLeaf : 1;
        };
    };
};
typedef char AsuraAABBTreeNodeSize[sizeof(Asura_AABB_Tree_Node) == 12 ? 1 : -1];

//-----------------------------------------------------------------------------
// Purpose: Bounding-box tree over a fixed object set; box and ray tests report each hit through a callback.
//-----------------------------------------------------------------------------
class Asura_AABB_Tree {
public:
    Asura_AABB_Tree();
    ~Asura_AABB_Tree();
    // Calls the output callback with the index of every object whose box overlaps xBB.
    void TestTree(const Asura_Bounding_Box &xBB, bool (*pfnOutputCallback)(unsigned short));

private:
    // Tests a node's two child boxes (derived from the node's box) against the test box. Overlapping leaf -> output;
    // child wholly inside -> output whole; any other overlapping child -> tested in turn. Returns false when the
    // callback stopped the test.
    bool TestNode(int nodeIndex, const Asura_Bounding_Box &xParentBB) const;
    // Outputs every object below a node.
    bool OutputAll(int iNode) const;

public:

    Asura_AABB_Tree_Node *Nodes;                        // 0x00 the node array
    Asura_Bounding_Box RootBoundingBox;                 // 0x04 the box around every object
private:
    bool (*OutputCallback)(unsigned short usIdx);       // 0x1C the box test's callback
    Asura_Bounding_Box *TestBB;                         // 0x20 the box being tested
    float *m_pfMaxDistance;                             // 0x24 the ray test's maximum distance
    Asura_Vector_3 *m_pxRayOrigin;                      // 0x28 the ray test's origin
    Asura_Vector_3 *m_pxRayDirection;                   // 0x2C the ray test's direction
    bool (*m_pfnRayTestCallback)(unsigned int uIndex);  // 0x30 the ray test's callback
};
typedef char AsuraAABBTreeSize[sizeof(Asura_AABB_Tree) == 52 ? 1 : -1];

// Asura_AABB_Tree builder; the callback fills in each object's bounding box and centre.
class Asura_AABB_Tree_Creator {
public:
    static Asura_AABB_Tree *Create(int iNumObjs, bool (*pfnPopulateArraysCallback)(unsigned int, Asura_Bounding_Box *, Asura_Vector_3 *));

protected:
    // Splits objects start..end-1 of the current node along the best-scoring axis and builds the node's children,
    // recursing for any child with more than one object.
    static void SortObjectsIntoNodes(int start, int end, const Asura_Bounding_Box &xParentBB,
                                     const Asura_Bounding_Box &xEstimatedBB);

    static unsigned short *OldObjectSet;        // the objects in node order
    static unsigned short *NewObjectSet;        // the objects being sorted into left and right
    static unsigned char *ToRightBitfield;      // per object and axis: whether it lies right of the midpoint
    static const Asura_Vector_3 *LeafCentre;    // each object's centre
    static const Asura_Bounding_Box *LeafAABB;  // each object's box
    static Asura_AABB_Tree *Tree;               // the tree being built
    static unsigned short NodeIndex;            // the last node used
};

#endif
