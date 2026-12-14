// Loose bounding-box tree. Each pair of children is one twelve-byte record: six signed byte offsets per child
// shrink the parent's box, in 127ths of its size, from the minimum (offsets >= 0) or the maximum (negative). Indices
// from the node count upwards are leaves. Tests walk an explicit stack and report leaves through a callback.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"

static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Asura_LBAABB_Tree.h"
#include "Asura_Vector_3.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_ResourceAllocator.h"

// One traversal stack and one list of pending results per thread.
static Asura_LBAABB_Tree_StackElement g_axStack[2][32];
static unsigned int g_auOutputList[2][1024];

// Which element of a min / max pair an offset moves: 0 = minimum, 1 = maximum.
static inline int GetBoundIndex(char cOffset)
{
    return (unsigned char)cOffset >> 7;
}

// Parent box -> its two children's. Both boxes come in as the parent's; each offset moves one bound of its axis by that
// many 127ths of the parent's size.
static inline void AdjustBoundingBoxes(const char *pcArray, Asura_Bounding_Box &xLeftBB, Asura_Bounding_Box &xRightBB)
{
    float fScaleX = (xLeftBB.MaxX - xLeftBB.MinX) * (1.0f / 127.0f);
    float fScaleY = (xLeftBB.MaxY - xLeftBB.MinY) * (1.0f / 127.0f);
    float fScaleZ = (xLeftBB.MaxZ - xLeftBB.MinZ) * (1.0f / 127.0f);
    float fLeftX = pcArray[0] * fScaleX;
    float fLeftY = pcArray[1] * fScaleY;
    float fLeftZ = pcArray[2] * fScaleZ;
    xLeftBB.m_fElement[0 + GetBoundIndex(pcArray[0])] += fLeftX;
    xLeftBB.m_fElement[2 + GetBoundIndex(pcArray[1])] += fLeftY;
    xLeftBB.m_fElement[4 + GetBoundIndex(pcArray[2])] += fLeftZ;
    float fRightX = pcArray[3] * fScaleX;
    float fRightY = pcArray[4] * fScaleY;
    float fRightZ = pcArray[5] * fScaleZ;
    xRightBB.m_fElement[0 + GetBoundIndex(pcArray[3])] += fRightX;
    xRightBB.m_fElement[2 + GetBoundIndex(pcArray[4])] += fRightY;
    xRightBB.m_fElement[4 + GetBoundIndex(pcArray[5])] += fRightZ;
}

// Ray from xAlpha along xBeta against a box. A hit closer than fDistance returns true and sets fDistance to the entry
// distance, or zero if the ray starts inside.
static inline bool Fast_RayIntersectsBoundingBox(const Asura_Vector_3 &xAlpha, const Asura_Vector_3 &xBeta,
                                                 const Asura_Bounding_Box &xBox, float &fDistance)
{
    Asura_Vector_3 xMinCorner(xBox.MinX, xBox.MinY, xBox.MinZ);
    Asura_Vector_3 xMaxCorner(xBox.MaxX, xBox.MaxY, xBox.MaxZ);
    float fMaxT = -1.0f;
    int iWhichPlane = -1;
    for (int i = 0; i < 3; i++) {
        float fT = -1.0f;
        if (xAlpha[i] < xMinCorner[i]) {
            if (xBeta[i] <= 1.0e-6f)
                return false;
            fT = (xMinCorner[i] - xAlpha[i]) / xBeta[i];
        } else if (xAlpha[i] > xMaxCorner[i]) {
            if (xBeta[i] >= -1.0e-6f)
                return false;
            fT = (xMaxCorner[i] - xAlpha[i]) / xBeta[i];
        }
        if (fT > fMaxT) {
            fMaxT = fT;
            iWhichPlane = i;
        }
    }
    if (iWhichPlane == -1) {
        fDistance = 0.0f;
        return true;
    }
    if (fMaxT > fDistance)
        return false;
    int j = (iWhichPlane + 1) % 3;
    float fHit = xAlpha[j] + fMaxT * xBeta[j];
    if (fHit < xMinCorner[j] || fHit > xMaxCorner[j])
        return false;
    j = (iWhichPlane + 2) % 3;
    fHit = xAlpha[j] + fMaxT * xBeta[j];
    if (fHit < xMinCorner[j] || fHit > xMaxCorner[j])
        return false;
    fDistance = fMaxT;
    return true;
}

// Same test for a ray straight along +y: origin's x and z inside the box and its y span reached within fDistance.
static inline bool TestBBVertDown(const Asura_Vector_3 &xRayOrigin, const Asura_Bounding_Box &xBB, float &fDistance)
{
    if (xRayOrigin.x >= xBB.MinX && xRayOrigin.x <= xBB.MaxX && xRayOrigin.z >= xBB.MinZ && xRayOrigin.z <= xBB.MaxZ &&
        xRayOrigin.y <= xBB.MaxY && xRayOrigin.y + fDistance >= xBB.MinY) {
        fDistance = xBB.MinY - xRayOrigin.y;
        if (0.0f > fDistance)
            fDistance = 0.0f;
        return true;
    }
    return false;
}

// Calls the callback for every leaf whose box touches xTestBB; leaves are collected in a list and reported in batches.
void Asura_LBAABB_Tree::TestTreeWithBB(const Asura_Bounding_Box &xTestBB,
                                       void (*pfnOutputCallback)(const unsigned int uIndex),
                                       const unsigned int uThread) const
{
    if (m_uNumberOfNodes == 0) {
        if (xTestBB.Intersects(m_xRootBoundingBox))
            pfnOutputCallback(0);
        return;
    }

    Asura_LBAABB_Tree_StackElement *pxStack = g_axStack[uThread];
    pxStack->m_uIndex = 0;
    pxStack->m_xBB = m_xRootBoundingBox;
    pxStack++;

    unsigned int uNumberOfResults = 0;

    while (pxStack != g_axStack[uThread]) {
        pxStack--;

        unsigned int uNodeIndex = pxStack->m_uIndex;

        Asura_Bounding_Box xLeftBB = pxStack->m_xBB;

        AdjustBoundingBoxes(m_pxNodes[uNodeIndex >> 1].m_aacElements[uNodeIndex & 1], xLeftBB, pxStack->m_xBB);

        bool bLeftHit = xTestBB.Intersects(xLeftBB);
        bool bRightHit = xTestBB.Intersects(pxStack->m_xBB);

        if (bRightHit) {
            unsigned int uRightIndex = uNodeIndex * 2 + 2;

            if (uRightIndex >= m_uNumberOfNodes) {
                if (uNumberOfResults == 1024) {
                    do {
                        pfnOutputCallback(g_auOutputList[uThread][--uNumberOfResults]);
                    } while (uNumberOfResults);
                }

                g_auOutputList[uThread][uNumberOfResults++] = uRightIndex - m_uNumberOfNodes;
            } else {
                pxStack->m_uIndex = uRightIndex;
                pxStack++;

                if (bLeftHit) {
                    pxStack->m_uIndex = uRightIndex - 1;
                    pxStack->m_xBB = xLeftBB;
                    pxStack++;
                }
                continue;
            }
        }

        if (bLeftHit) {
            unsigned int uLeftIndex = uNodeIndex * 2 + 1;

            if (uLeftIndex >= m_uNumberOfNodes) {
                if (uNumberOfResults == 1024) {
                    do {
                        pfnOutputCallback(g_auOutputList[uThread][--uNumberOfResults]);
                    } while (uNumberOfResults);
                }

                g_auOutputList[uThread][uNumberOfResults++] = uLeftIndex - m_uNumberOfNodes;
            } else {
                pxStack->m_uIndex = uLeftIndex;
                pxStack->m_xBB = xLeftBB;
                pxStack++;
            }
        }
    }

    while (uNumberOfResults--)
        pfnOutputCallback(g_auOutputList[uThread][uNumberOfResults]);
}

// Calls the callback for every leaf the ray hits within *pfDistance, nearer child first. Callback may shorten
// *pfDistance.
void Asura_LBAABB_Tree::TestTreeWithRay(const Asura_Vector_3 &xRayOrigin, const Asura_Vector_3 &xRayDirection,
                                        float *pfDistance, void (*pfnRayTestCallback)(const unsigned int uIndex),
                                        const unsigned int uThread) const
{
    if (m_uNumberOfNodes == 0) {
        float fDistance = *pfDistance;
        if (Fast_RayIntersectsBoundingBox(xRayOrigin, xRayDirection, m_xRootBoundingBox, fDistance))
            pfnRayTestCallback(0);
        return;
    }

    if (xRayDirection.y == 1.0f) {
        TestTreeWithRay_VertDown(xRayOrigin, pfDistance, pfnRayTestCallback, uThread);
        return;
    }

    Asura_LBAABB_Tree_StackElement *pxStack = g_axStack[uThread];
    pxStack->m_uIndex = 0;
    pxStack->m_xBB = m_xRootBoundingBox;
    pxStack++;

    while (pxStack != g_axStack[uThread]) {
        pxStack--;

        Asura_Bounding_Box xRightBB = pxStack->m_xBB;

        unsigned int uNodeIndex = pxStack->m_uIndex;

        AdjustBoundingBoxes(m_pxNodes[uNodeIndex >> 1].m_aacElements[uNodeIndex & 1], pxStack->m_xBB, xRightBB);

        float fLeftDistance = *pfDistance;
        bool bLeftHit = Fast_RayIntersectsBoundingBox(xRayOrigin, xRayDirection, pxStack->m_xBB, fLeftDistance);

        float fRightDistance = *pfDistance;
        bool bRightHit = Fast_RayIntersectsBoundingBox(xRayOrigin, xRayDirection, xRightBB, fRightDistance);

        unsigned int uLeftIndex = pxStack->m_uIndex * 2 + 1;
        unsigned int uRightIndex = uLeftIndex + 1;

        bool bLeftFirst = bLeftHit && bRightHit && fLeftDistance < fRightDistance;

        if (bLeftFirst && uLeftIndex >= m_uNumberOfNodes) {
            pfnRayTestCallback(uLeftIndex - m_uNumberOfNodes);
            bLeftHit = false;
            bRightHit &= *pfDistance > fRightDistance;
        }

        if (bRightHit && uRightIndex >= m_uNumberOfNodes) {
            pfnRayTestCallback(uRightIndex - m_uNumberOfNodes);
            bRightHit = false;
            bLeftHit &= *pfDistance > fLeftDistance;
        }

        if (bLeftHit && !bLeftFirst) {
            if (uLeftIndex >= m_uNumberOfNodes) {
                pfnRayTestCallback(uLeftIndex - m_uNumberOfNodes);
                continue;
            }
            pxStack->m_uIndex = uLeftIndex;
            pxStack++;
        }

        if (bRightHit) {
            pxStack->m_uIndex = uRightIndex;
            pxStack[1].m_xBB = pxStack->m_xBB;
            pxStack->m_xBB = xRightBB;
            pxStack++;
        }

        if (bLeftHit && bLeftFirst) {
            pxStack->m_uIndex = uLeftIndex;
            pxStack++;
        }
    }
}

// TestTreeWithRay for a ray pointing straight along +y.
void Asura_LBAABB_Tree::TestTreeWithRay_VertDown(const Asura_Vector_3 &xRayOrigin, float *pfDistance,
                                                 void (*pfnRayTestCallback)(const unsigned int uIndex),
                                                 const unsigned int uThread) const
{
    Asura_LBAABB_Tree_StackElement *pxStack = g_axStack[uThread];
    pxStack->m_uIndex = 0;
    pxStack->m_xBB = m_xRootBoundingBox;
    pxStack++;

    while (pxStack != g_axStack[uThread]) {
        pxStack--;

        Asura_Bounding_Box xRightBB = pxStack->m_xBB;

        unsigned int uNodeIndex = pxStack->m_uIndex;

        AdjustBoundingBoxes(m_pxNodes[uNodeIndex >> 1].m_aacElements[uNodeIndex & 1], pxStack->m_xBB, xRightBB);

        float fLeftDistance = *pfDistance;
        bool bLeftHit = TestBBVertDown(xRayOrigin, pxStack->m_xBB, fLeftDistance);

        float fRightDistance = *pfDistance;
        bool bRightHit = TestBBVertDown(xRayOrigin, xRightBB, fRightDistance);

        unsigned int uLeftIndex = pxStack->m_uIndex * 2 + 1;
        unsigned int uRightIndex = uLeftIndex + 1;

        bool bLeftFirst = bLeftHit && bRightHit && fLeftDistance < fRightDistance;

        if (bLeftFirst && uLeftIndex >= m_uNumberOfNodes) {
            pfnRayTestCallback(uLeftIndex - m_uNumberOfNodes);
            bLeftHit = false;
            bRightHit &= *pfDistance > fRightDistance;
        }

        if (bRightHit && uRightIndex >= m_uNumberOfNodes) {
            pfnRayTestCallback(uRightIndex - m_uNumberOfNodes);
            bRightHit = false;
            bLeftHit &= *pfDistance > fLeftDistance;
        }

        if (bLeftHit && !bLeftFirst) {
            if (uLeftIndex >= m_uNumberOfNodes) {
                pfnRayTestCallback(uLeftIndex - m_uNumberOfNodes);
                continue;
            }
            pxStack->m_uIndex = uLeftIndex;
            pxStack++;
        }

        if (bRightHit) {
            pxStack->m_uIndex = uRightIndex;
            pxStack[1].m_xBB = pxStack->m_xBB;
            pxStack->m_xBB = xRightBB;
            pxStack++;
        }

        if (bLeftHit && bLeftFirst) {
            pxStack->m_uIndex = uLeftIndex;
            pxStack++;
        }
    }
}

// Reads the twelve offsets.
void Asura_LBAABB_Tree_Double_Node::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    for (unsigned int u = 0; u < 12; u++)
        xStream >> m_acElements[u];
}

// Reads the node count and the root box.
void Asura_LBAABB_Tree::ReadHeaderFromChunkStream(Asura_Chunk_Stream &xStream)
{
    xStream >> m_uNumberOfNodes;
    xStream >> m_xRootBoundingBox;
}

// Reads the header, then allocates and reads the node records (none for an empty tree).
void Asura_LBAABB_Tree::ReadTreeAndNodesFromChunkStream(Asura_Chunk_Stream &xStream)
{
    ReadHeaderFromChunkStream(xStream);

    unsigned int uNumNodes = (m_uNumberOfNodes + 1) / 2;

    if (uNumNodes) {
        Asura_ResourceAllocateArray(m_pxNodes, uNumNodes);

        for (unsigned int n = 0; n < uNumNodes; n++)
            m_pxNodes[n].ReadFromChunkStream(xStream);
    } else {
        m_pxNodes = 0;
    }
}
