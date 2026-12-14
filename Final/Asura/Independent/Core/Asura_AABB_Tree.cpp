// Axis-aligned bounding-box tree: construction (objects sorted into nodes along the best axis) and the box test that
// walks it.
#include "Asura_AABB_Tree.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ResourceAllocator.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_AABB_Tree::Asura_AABB_Tree()
{
    Nodes = 0;
}

Asura_AABB_Tree::~Asura_AABB_Tree()
{
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_AABB_TREE);
    if (Nodes) {
        delete[] Nodes;
        Nodes = 0;
    }
    Asura_ResourceAllocator::PopResource();
}

void Asura_AABB_Tree::TestTree(const Asura_Bounding_Box &xBB, bool (*pfnOutputCallback)(unsigned short))
{
    OutputCallback = pfnOutputCallback;
    TestBB = (Asura_Bounding_Box *)&xBB;
    if (!Nodes) {
        if (xBB.Intersects(RootBoundingBox))
            OutputCallback(0);
        return;
    }
    TestNode(0, RootBoundingBox);
}

// Node's two child boxes from its own box. Each child face is either the parent's face, or that face moved in by the
// node's byte fraction of the parent's size.
static inline void SetBoundingBoxes(const Asura_AABB_Tree_Node &node, const Asura_Bounding_Box &xBB,
                                    Asura_Bounding_Box &leftBB, Asura_Bounding_Box &rightBB)
{
    float fScaleX = (1.0f / 128.0f) * (xBB.MaxX - xBB.MinX);
    float fScaleY = (1.0f / 128.0f) * (xBB.MaxY - xBB.MinY);
    float fScaleZ = (1.0f / 128.0f) * (xBB.MaxZ - xBB.MinZ);
    float fMinX = xBB.MinX + node.uChildMinX * fScaleX;
    if (node.MinXBelongsToLeft) {
        leftBB.MinX = fMinX;
        rightBB.MinX = xBB.MinX;
    } else {
        leftBB.MinX = xBB.MinX;
        rightBB.MinX = fMinX;
    }
    float fMaxX = xBB.MaxX - node.uChildMaxX * fScaleX;
    if (node.MaxXBelongsToLeft) {
        leftBB.MaxX = fMaxX;
        rightBB.MaxX = xBB.MaxX;
    } else {
        leftBB.MaxX = xBB.MaxX;
        rightBB.MaxX = fMaxX;
    }
    float fMinY = xBB.MinY + node.uChildMinY * fScaleY;
    if (node.MinYBelongsToLeft) {
        leftBB.MinY = fMinY;
        rightBB.MinY = xBB.MinY;
    } else {
        leftBB.MinY = xBB.MinY;
        rightBB.MinY = fMinY;
    }
    float fMaxY = xBB.MaxY - node.uChildMaxY * fScaleY;
    if (node.MaxYBelongsToLeft) {
        leftBB.MaxY = fMaxY;
        rightBB.MaxY = xBB.MaxY;
    } else {
        leftBB.MaxY = xBB.MaxY;
        rightBB.MaxY = fMaxY;
    }
    float fMinZ = xBB.MinZ + node.uChildMinZ * fScaleZ;
    if (node.MinZBelongsToLeft) {
        leftBB.MinZ = fMinZ;
        rightBB.MinZ = xBB.MinZ;
    } else {
        leftBB.MinZ = xBB.MinZ;
        rightBB.MinZ = fMinZ;
    }
    float fMaxZ = xBB.MaxZ - node.uChildMaxZ * fScaleZ;
    if (node.MaxZBelongsToLeft) {
        leftBB.MaxZ = fMaxZ;
        rightBB.MaxZ = xBB.MaxZ;
    } else {
        leftBB.MaxZ = xBB.MaxZ;
        rightBB.MaxZ = fMaxZ;
    }
}

bool Asura_AABB_Tree::TestNode(int nodeIndex, const Asura_Bounding_Box &xParentBB) const
{
    Asura_Bounding_Box leftBB;
    Asura_Bounding_Box rightBB;

    const Asura_AABB_Tree_Node &node = Nodes[nodeIndex];

    SetBoundingBoxes(node, xParentBB, leftBB, rightBB);

    if (TestBB->Intersects(leftBB)) {
        if (node.LeftIsLeaf) {
            if (!OutputCallback(node.LeftIndex))
                return false;
        } else if (TestBB->Contains(leftBB)) {
            if (!OutputAll(node.LeftIndex))
                return false;
        } else {
            if (!TestNode(node.LeftIndex, leftBB))
                return false;
        }
    }

    if (TestBB->Intersects(rightBB)) {
        if (node.RightIsLeaf) {
            if (!OutputCallback(node.RightIndex))
                return false;
        } else if (TestBB->Contains(rightBB)) {
            if (!OutputAll(node.RightIndex))
                return false;
        } else {
            if (!TestNode(node.RightIndex, rightBB))
                return false;
        }
    }
    return true;
}

bool Asura_AABB_Tree::OutputAll(int iNode) const
{
    const Asura_AABB_Tree_Node &node = Nodes[iNode];

    if (node.LeftIsLeaf) {
        if (!OutputCallback(node.LeftIndex))
            return false;
    } else {
        if (!OutputAll(node.LeftIndex))
            return false;
    }

    if (node.RightIsLeaf) {
        if (!OutputCallback(node.RightIndex))
            return false;
    } else {
        if (!OutputAll(node.RightIndex))
            return false;
    }
    return true;
}

unsigned short *Asura_AABB_Tree_Creator::OldObjectSet;
unsigned short *Asura_AABB_Tree_Creator::NewObjectSet;
unsigned char *Asura_AABB_Tree_Creator::ToRightBitfield;
const Asura_Vector_3 *Asura_AABB_Tree_Creator::LeafCentre;
const Asura_Bounding_Box *Asura_AABB_Tree_Creator::LeafAABB;
Asura_AABB_Tree *Asura_AABB_Tree_Creator::Tree;
unsigned short Asura_AABB_Tree_Creator::NodeIndex;

Asura_AABB_Tree *Asura_AABB_Tree_Creator::Create(int iNumObjs,
                                                 bool (*pfnPopulateArraysCallback)(unsigned int, Asura_Bounding_Box *,
                                                                                   Asura_Vector_3 *))
{
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_AABB_TREE);

    Tree = new Asura_AABB_Tree;
    if (iNumObjs > 1)
        Asura_ResourceAllocateArray(Tree->Nodes, iNumObjs - 1);

    Asura_Bounding_Box *pxLeafAABB = new Asura_Bounding_Box[iNumObjs];
    Asura_Vector_3 *pxLeafCentre = new Asura_Vector_3[iNumObjs];
    {
        bool bFilledInCentres = pfnPopulateArraysCallback(iNumObjs, pxLeafAABB, pxLeafCentre);
        if (!bFilledInCentres) {
            for (int i = 0; i < iNumObjs; i++)
                pxLeafCentre[i] = pxLeafAABB[i].CalculateCentre();
        }
        LeafAABB = pxLeafAABB;
        LeafCentre = pxLeafCentre;

        if (iNumObjs == 1) {
            Tree->RootBoundingBox = LeafAABB[0];
        } else {
            Tree->RootBoundingBox.Reset();
            for (int i = 0; i < iNumObjs; i++)
                Tree->RootBoundingBox.Set(LeafAABB[i]);

            OldObjectSet = new unsigned short[iNumObjs];
            NewObjectSet = new unsigned short[iNumObjs];
            ToRightBitfield = new unsigned char[iNumObjs];
            for (int i = 0; i < iNumObjs; i++)
                OldObjectSet[i] = i;

            NodeIndex = 0;
            SortObjectsIntoNodes(0, iNumObjs, Tree->RootBoundingBox, Tree->RootBoundingBox);

            delete[] ToRightBitfield;
            delete[] NewObjectSet;
            delete[] OldObjectSet;
        }
    }
    delete[] pxLeafCentre;
    delete[] pxLeafAABB;

    Asura_ResourceAllocator::PopResource();
    return Tree;
}

void Asura_AABB_Tree_Creator::SortObjectsIntoNodes(int start, int end, const Asura_Bounding_Box &xParentBB,
                                                   const Asura_Bounding_Box &xEstimatedBB)
{
    Asura_AABB_Tree_Node &node = Tree->Nodes[NodeIndex];

    float score[3];
    int objectsToTheRight[3];
    int objectsToTheLeft[3];
    Asura_Bounding_Box leftBB[3], rightBB[3];

    for (int i = 0; i < 3; i++) {
        unsigned char ucAxisBit = 1 << i;
        float midpoint;
        switch (i) {
        default:
            midpoint = 0.5f * (xParentBB.MaxX + xParentBB.MinX);
            break;
        case 1:
            midpoint = 0.5f * (xParentBB.MaxY + xParentBB.MinY);
            break;
        case 2:
            midpoint = 0.5f * (xParentBB.MaxZ + xParentBB.MinZ);
            break;
        }

        objectsToTheRight[i] = 0;
        objectsToTheLeft[i] = 0;
        leftBB[i].Reset();
        rightBB[i].Reset();

        for (int j = start; j < end; j++) {
            int objectIndex = OldObjectSet[j];
            if (LeafCentre[objectIndex][i] > midpoint) {
                objectsToTheRight[i]++;
                rightBB[i].Set(LeafAABB[objectIndex]);
                ToRightBitfield[j] |= ucAxisBit;
            } else {
                objectsToTheLeft[i]++;
                leftBB[i].Set(LeafAABB[objectIndex]);
                ToRightBitfield[j] &= ~ucAxisBit;
            }
        }

        float leftVolume = 0.0f;
        float rightVolume = 0.0f;
        if (objectsToTheRight[i])
            rightVolume = rightBB[i].GetVolume();
        if (objectsToTheLeft[i])
            leftVolume = leftBB[i].GetVolume();

        score[i] = rightVolume + (leftVolume + 100.0f * ((float)objectsToTheLeft[i] * (float)objectsToTheLeft[i] +
                                                         (float)objectsToTheRight[i] * (float)objectsToTheRight[i]));
    }

    int axis = 2;
    if (score[0] < score[1]) {
        if (score[0] < score[2])
            axis = 0;
    } else if (score[1] < score[2]) {
        axis = 1;
    }

    if (objectsToTheLeft[axis] == 0 || objectsToTheRight[axis] == 0) {
        for (int i = start; i < end; i++)
            NewObjectSet[i] = OldObjectSet[i];

        objectsToTheLeft[axis] = 1;
        leftBB[axis].Reset();
        leftBB[axis].Set(LeafAABB[NewObjectSet[start]]);

        objectsToTheRight[axis] = end - start - 1;
        rightBB[axis].Reset();
        for (int i = start + 1; i < end; i++)
            rightBB[axis].Set(LeafAABB[NewObjectSet[i]]);
    } else {
        unsigned char ucAxisBit = 1 << axis;
        int iLeft = start;
        int iRight = end;
        for (int i = start; i < end; i++) {
            unsigned short objectIndex = OldObjectSet[i];
            if (ToRightBitfield[i] & ucAxisBit) {
                iRight--;
                NewObjectSet[iRight] = objectIndex;
            } else {
                NewObjectSet[iLeft] = objectIndex;
                iLeft++;
            }
        }
    }

    for (int i = start; i < end; i++)
        OldObjectSet[i] = NewObjectSet[i];

    float fLengthX = xEstimatedBB.MaxX - xEstimatedBB.MinX;
    float fLengthY = xEstimatedBB.MaxY - xEstimatedBB.MinY;
    float fLengthZ = xEstimatedBB.MaxZ - xEstimatedBB.MinZ;
    if (fLengthX <= 0.0f)
        fLengthX = 1.0e10f;
    if (fLengthY <= 0.0f)
        fLengthY = 1.0e10f;
    if (fLengthZ <= 0.0f)
        fLengthZ = 1.0e10f;

    if (xParentBB.MinX != leftBB[axis].MinX) {
        node.MinXBelongsToLeft = 1;
        node.uChildMinX = (int)(128.0f * (leftBB[axis].MinX - xEstimatedBB.MinX) / fLengthX);
    } else {
        node.MinXBelongsToLeft = 0;
        node.uChildMinX = (int)(128.0f * (rightBB[axis].MinX - xEstimatedBB.MinX) / fLengthX);
    }
    if (xParentBB.MaxX != leftBB[axis].MaxX) {
        node.MaxXBelongsToLeft = 1;
        node.uChildMaxX = (int)(128.0f * (xEstimatedBB.MaxX - leftBB[axis].MaxX) / fLengthX);
    } else {
        node.MaxXBelongsToLeft = 0;
        node.uChildMaxX = (int)(128.0f * (xEstimatedBB.MaxX - rightBB[axis].MaxX) / fLengthX);
    }
    if (xParentBB.MinY != leftBB[axis].MinY) {
        node.MinYBelongsToLeft = 1;
        node.uChildMinY = (int)(128.0f * (leftBB[axis].MinY - xEstimatedBB.MinY) / fLengthY);
    } else {
        node.MinYBelongsToLeft = 0;
        node.uChildMinY = (int)(128.0f * (rightBB[axis].MinY - xEstimatedBB.MinY) / fLengthY);
    }
    if (xParentBB.MaxY != leftBB[axis].MaxY) {
        node.MaxYBelongsToLeft = 1;
        node.uChildMaxY = (int)(128.0f * (xEstimatedBB.MaxY - leftBB[axis].MaxY) / fLengthY);
    } else {
        node.MaxYBelongsToLeft = 0;
        node.uChildMaxY = (int)(128.0f * (xEstimatedBB.MaxY - rightBB[axis].MaxY) / fLengthY);
    }
    if (xParentBB.MinZ != leftBB[axis].MinZ) {
        node.MinZBelongsToLeft = 1;
        node.uChildMinZ = (int)(128.0f * (leftBB[axis].MinZ - xEstimatedBB.MinZ) / fLengthZ);
    } else {
        node.MinZBelongsToLeft = 0;
        node.uChildMinZ = (int)(128.0f * (rightBB[axis].MinZ - xEstimatedBB.MinZ) / fLengthZ);
    }
    if (xParentBB.MaxZ != leftBB[axis].MaxZ) {
        node.MaxZBelongsToLeft = 1;
        node.uChildMaxZ = (int)(128.0f * (xEstimatedBB.MaxZ - leftBB[axis].MaxZ) / fLengthZ);
    } else {
        node.MaxZBelongsToLeft = 0;
        node.uChildMaxZ = (int)(128.0f * (xEstimatedBB.MaxZ - rightBB[axis].MaxZ) / fLengthZ);
    }

    Asura_Bounding_Box xEstimatedLeftBB;
    Asura_Bounding_Box xEstimatedRightBB;
    SetBoundingBoxes(node, xEstimatedBB, xEstimatedLeftBB, xEstimatedRightBB);

    if (objectsToTheLeft[axis] == 1) {
        node.LeftIsLeaf = 1;
        node.LeftIndex = NewObjectSet[start];
    } else {
        node.LeftIsLeaf = 0;
        node.LeftIndex = ++NodeIndex;
        SortObjectsIntoNodes(start, start + objectsToTheLeft[axis], leftBB[axis], xEstimatedLeftBB);
    }
    if (objectsToTheRight[axis] == 1) {
        node.RightIsLeaf = 1;
        node.RightIndex = NewObjectSet[end - 1];
    } else {
        node.RightIsLeaf = 0;
        node.RightIndex = ++NodeIndex;
        SortObjectsIntoNodes(start + objectsToTheLeft[axis], end, rightBB[axis], xEstimatedRightBB);
    }
}

void Asura_AABB_Tree_Node::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    xStream >> uChildMinX;
    xStream >> uChildMinY;
    xStream >> uChildMinZ;
    xStream >> uChildMaxX;
    xStream >> uChildMaxY;
    xStream >> uChildMaxZ;
    xStream >> LeftIndex;
    xStream >> RightIndex;
    xStream >> m_ucFlags;
    xStream.SkipPadding((2 - xStream.GetChunkSize()) & 1);
}
