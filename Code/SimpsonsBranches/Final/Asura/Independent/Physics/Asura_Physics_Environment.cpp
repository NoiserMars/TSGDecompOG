// Physics environment = the level's collision zone. Faces are tested against boxes (fills environment caches via the
// sector and face trees) and against rays (finds the polygon a line of sight hits). Triangle / box overlap is the
// separating-axis test from Tomas Akenine-Moller's tribox3 code.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Physics_Zone.h"
#include "Asura_Physics_EnvironmentCache.h"
#include "Asura_LBAABB_Tree.h"
#include "Asura_ResourceAllocator.h"
#include "Asura_Collision_Object.h"
#include "Asura_Matrix_3x3.h"
#include "Asura_AMatrix3x3.h"
#include "Asura_LOS.h"
#include "Asura_Maths.h"
#include "Asura_Maths_Scalar.h"
#include "Asura_Comp_Quat_Fast.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#define X 0
#define Y 1
#define Z 2

#define CROSS(dest, v1, v2) \
    dest[0] = v1[1] * v2[2] - v1[2] * v2[1]; \
    dest[1] = v1[2] * v2[0] - v1[0] * v2[2]; \
    dest[2] = v1[0] * v2[1] - v1[1] * v2[0];

#define DOT(v1, v2) (v1[0] * v2[0] + v1[1] * v2[1] + v1[2] * v2[2])

#define SUB(dest, v1, v2) \
    dest[0] = v1[0] - v2[0]; \
    dest[1] = v1[1] - v2[1]; \
    dest[2] = v1[2] - v2[2];

#define FINDMINMAX(x0, x1, x2, min, max) \
    min = max = x0; \
    if (x1 < min) min = x1; \
    if (x1 > max) max = x1; \
    if (x2 < min) min = x2; \
    if (x2 > max) max = x2;

// Whether the plane through vert with the given normal crosses the box centred on the origin.
int planeBoxOverlap(float normal[3], float vert[3], float maxbox[3])
{
    int q;
    float vmin[3], vmax[3], v;
    for (q = X; q <= Z; q++) {
        v = vert[q];
        if (normal[q] > 0.0f) {
            vmin[q] = -maxbox[q] - v;
            vmax[q] = maxbox[q] - v;
        } else {
            vmin[q] = maxbox[q] - v;
            vmax[q] = -maxbox[q] - v;
        }
    }
    if (DOT(normal, vmin) > 0.0f) return 0;
    if (DOT(normal, vmax) >= 0.0f) return 1;
    return 0;
}

// Separating-axis tests against the cross products of the triangle edges and the box axes.
#define AXISTEST_X01(a, b, fa, fb) \
    p0 = a * v0[Y] - b * v0[Z]; \
    p2 = a * v2[Y] - b * v2[Z]; \
    if (p0 < p2) { min = p0; max = p2; } else { min = p2; max = p0; } \
    rad = fa * boxhalfsize[Y] + fb * boxhalfsize[Z]; \
    if (min > rad || max < -rad) return 0;

#define AXISTEST_X2(a, b, fa, fb) \
    p0 = a * v0[Y] - b * v0[Z]; \
    p1 = a * v1[Y] - b * v1[Z]; \
    if (p0 < p1) { min = p0; max = p1; } else { min = p1; max = p0; } \
    rad = fa * boxhalfsize[Y] + fb * boxhalfsize[Z]; \
    if (min > rad || max < -rad) return 0;

#define AXISTEST_Y02(a, b, fa, fb) \
    p0 = -a * v0[X] + b * v0[Z]; \
    p2 = -a * v2[X] + b * v2[Z]; \
    if (p0 < p2) { min = p0; max = p2; } else { min = p2; max = p0; } \
    rad = fa * boxhalfsize[X] + fb * boxhalfsize[Z]; \
    if (min > rad || max < -rad) return 0;

#define AXISTEST_Y1(a, b, fa, fb) \
    p0 = -a * v0[X] + b * v0[Z]; \
    p1 = -a * v1[X] + b * v1[Z]; \
    if (p0 < p1) { min = p0; max = p1; } else { min = p1; max = p0; } \
    rad = fa * boxhalfsize[X] + fb * boxhalfsize[Z]; \
    if (min > rad || max < -rad) return 0;

#define AXISTEST_Z12(a, b, fa, fb) \
    p1 = a * v1[X] - b * v1[Y]; \
    p2 = a * v2[X] - b * v2[Y]; \
    if (p2 < p1) { min = p2; max = p1; } else { min = p1; max = p2; } \
    rad = fa * boxhalfsize[X] + fb * boxhalfsize[Y]; \
    if (min > rad || max < -rad) return 0;

#define AXISTEST_Z0(a, b, fa, fb) \
    p0 = a * v0[X] - b * v0[Y]; \
    p1 = a * v1[X] - b * v1[Y]; \
    if (p0 < p1) { min = p0; max = p1; } else { min = p1; max = p0; } \
    rad = fa * boxhalfsize[X] + fb * boxhalfsize[Y]; \
    if (min > rad || max < -rad) return 0;

// Triangle / box overlap: box axes, the triangle's plane, the nine edge cross products.
int triBoxOverlap(float boxcenter[3], float boxhalfsize[3], float triverts[3][3])
{
    float v0[3], v1[3], v2[3];
    float min, max, p0, p1, p2, rad, fex, fey, fez;
    float normal[3], e0[3], e1[3], e2[3];

    SUB(v0, triverts[0], boxcenter);
    SUB(v1, triverts[1], boxcenter);
    SUB(v2, triverts[2], boxcenter);

    SUB(e0, v1, v0);
    SUB(e1, v2, v1);
    SUB(e2, v0, v2);

    fex = Asura_Maths::Abs(e0[X]);
    fey = Asura_Maths::Abs(e0[Y]);
    fez = Asura_Maths::Abs(e0[Z]);
    AXISTEST_X01(e0[Z], e0[Y], fez, fey);
    AXISTEST_Y02(e0[Z], e0[X], fez, fex);
    AXISTEST_Z12(e0[Y], e0[X], fey, fex);

    fex = Asura_Maths::Abs(e1[X]);
    fey = Asura_Maths::Abs(e1[Y]);
    fez = Asura_Maths::Abs(e1[Z]);
    AXISTEST_X01(e1[Z], e1[Y], fez, fey);
    AXISTEST_Y02(e1[Z], e1[X], fez, fex);
    AXISTEST_Z0(e1[Y], e1[X], fey, fex);

    fex = Asura_Maths::Abs(e2[X]);
    fey = Asura_Maths::Abs(e2[Y]);
    fez = Asura_Maths::Abs(e2[Z]);
    AXISTEST_X2(e2[Z], e2[Y], fez, fey);
    AXISTEST_Y1(e2[Z], e2[X], fez, fex);
    AXISTEST_Z12(e2[Y], e2[X], fey, fex);

    FINDMINMAX(v0[X], v1[X], v2[X], min, max);
    if (min > boxhalfsize[X] || max < -boxhalfsize[X]) return 0;

    FINDMINMAX(v0[Y], v1[Y], v2[Y], min, max);
    if (min > boxhalfsize[Y] || max < -boxhalfsize[Y]) return 0;

    FINDMINMAX(v0[Z], v1[Z], v2[Z], min, max);
    if (min > boxhalfsize[Z] || max < -boxhalfsize[Z]) return 0;

    CROSS(normal, e0, e1);
    if (!planeBoxOverlap(normal, v0, boxhalfsize)) return 0;

    return 1;
}

unsigned int Asura_Physics_Zone::s_uCurrentAABBSector;
Asura_Physics_EnvironmentCache *Asura_Physics_Zone::s_pxCurrentCache;
Asura_Physics_Zone *Asura_Physics_Zone::s_pxCurrentZone;

// Current line-of-sight query, and the sector and polygon of its nearest hit so far.
static const Asura_LOS_InputData *g_pxInputData;
static Asura_LOS_OutputData *g_pxOutputData;
static unsigned int g_uHitSector;
static unsigned int g_uHitPoly;

// Frees the node array.
inline void Asura_LBAABB_Tree::DeleteNodes()
{
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_MODULE);
    if (m_pxNodes)
    {
        delete[] m_pxNodes;
        m_pxNodes = 0;
    }
    m_pxNodes = 0;
    Asura_ResourceAllocator::PopResource();
}

Asura_Physics_Zone::Asura_Physics_Zone()
    : m_pxSectors(0), m_uNumberOfSectors(0), m_uTotalNumberOfFaces(0), m_pxFaces(0), m_pxFaceFlags(0),
      m_uTotalNumberOfVertices(0), m_pxVertices(0), m_uTotalNumberOfPolygonFlags(0), m_pusPolygonFlags(0),
      m_uTotalNumberOfMaterialIDs(0), m_psMaterialIDs(0), m_bTreesUseOneHugeNodeArray(false), m_pxOneHugeNodeArray(0),
      m_uZoneIndex(0)
{
}

Asura_Physics_Zone::~Asura_Physics_Zone()
{
    Reset();
}

// Frees the trees' nodes (one shared array, or each sector's and the sector tree's own) and every table.
void Asura_Physics_Zone::Reset()
{
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_COLLISION_MESH);

    if (m_bTreesUseOneHugeNodeArray)
    {
        if (m_pxOneHugeNodeArray)
        {
            delete[] m_pxOneHugeNodeArray;
            m_pxOneHugeNodeArray = 0;
        }
    }
    else if (m_pxSectors)
    {
        for (unsigned int u = 0; u < m_uNumberOfSectors; u++)
        {
            m_pxSectors[u].m_xFaceTree.DeleteNodes();
        }
        m_xSectorsTree.DeleteNodes();
    }

    m_uNumberOfSectors = 0;
    if (m_pxSectors)
    {
        delete[] m_pxSectors;
        m_pxSectors = 0;
    }

    m_uTotalNumberOfVertices = 0;
    if (m_pxVertices)
    {
        delete[] m_pxVertices;
        m_pxVertices = 0;
    }

    m_uTotalNumberOfFaces = 0;
    if (m_pxFaces)
    {
        delete[] m_pxFaces;
        m_pxFaces = 0;
    }

    if (m_pxFaceFlags)
    {
        delete[] m_pxFaceFlags;
        m_pxFaceFlags = 0;
    }

    m_uTotalNumberOfPolygonFlags = 0;
    if (m_pusPolygonFlags)
    {
        delete[] m_pusPolygonFlags;
        m_pusPolygonFlags = 0;
    }

    m_uTotalNumberOfMaterialIDs = 0;
    if (m_psMaterialIDs)
    {
        delete[] m_psMaterialIDs;
        m_psMaterialIDs = 0;
    }

    Asura_ResourceAllocator::PopResource();
}

// Searches the face tree of a sector the cache box touches, unless every face of the sector is ignored.
void Asura_Physics_Zone::FillCache_SectorCallback(const unsigned int uIndex)
{
    s_uCurrentAABBSector = uIndex;
    const Asura_Physics_Environment_Sector &xSector = s_pxCurrentZone->m_pxSectors[uIndex];
    if (xSector.m_bAllFacesUseSamePolygonFlag &&
        (s_pxCurrentZone->GetFlagsForPolygonInSector(xSector, 0) & s_pxCurrentCache->GetFlagsOfPolysToIgnore()))
    {
        return;
    }
    xSector.m_xFaceTree.TestTreeWithBB(s_pxCurrentCache->GetCacheBoundingBox(), FaceSearchCallback, 1);
}

// Adds a polygon of the current sector to the cache when either of its triangles touches the cache box, then its
// convex edges and vertices.
void Asura_Physics_Zone::FaceSearchCallback(const unsigned int uIndex)
{
    const Asura_Physics_Environment_Sector &xSector = s_pxCurrentZone->m_pxSectors[s_uCurrentAABBSector];

    if (s_pxCurrentZone->GetFlagsForPolygonInSector(xSector, uIndex) & s_pxCurrentCache->GetFlagsOfPolysToIgnore())
        return;

    unsigned int uSectorIndex = s_uCurrentAABBSector << 16;
    unsigned int uFaceIndex = uSectorIndex + uIndex * 2;

    bool bFaceAdded = false;
    const Asura_Physics_Environment_Face &xFace = s_pxCurrentZone->m_pxFaces[xSector.m_uFaceIndexOffset + uIndex];

    if (s_pxCurrentZone->DoesFaceIntersectAABB(uFaceIndex, s_pxCurrentCache->GetCacheBoundingBox()))
    {
        s_pxCurrentCache->AddFaceToCache(uFaceIndex);
        bFaceAdded = true;
    }

    if (xFace.m_usVertexID[3] != 0xFFFF)
    {
        if (s_pxCurrentZone->DoesFaceIntersectAABB(uFaceIndex + 1, s_pxCurrentCache->GetCacheBoundingBox()))
        {
            s_pxCurrentCache->AddFaceToCache(uFaceIndex + 1);
            bFaceAdded = true;
        }
    }

    if (!bFaceAdded || s_pxCurrentCache->GetFacesOnly())
        return;

    const Asura_Physics_Environment_FaceFlags &uFlags =
        s_pxCurrentZone->m_pxFaceFlags[xSector.m_uFaceIndexOffset + uIndex];

    if (!uFlags.m_ucFlags)
        return;

    unsigned int uVertex0Index = xFace.m_usVertexID[0] + uSectorIndex;
    unsigned int uVertex1Index = xFace.m_usVertexID[1] + uSectorIndex;
    unsigned int uVertex2Index = xFace.m_usVertexID[2] + uSectorIndex;
    unsigned int uVertex3Index = xFace.m_usVertexID[3] + uSectorIndex;

    if (uFlags.m_bEdge0IsConvex)
        s_pxCurrentCache->AddEdgeToCache(uVertex0Index, uVertex1Index);

    if (uFlags.m_bEdge1IsConvex)
        s_pxCurrentCache->AddEdgeToCache(uVertex1Index, uVertex2Index);

    if (uFlags.m_bEdge2IsConvex)
    {
        if (xFace.m_usVertexID[3] == 0xFFFF)
            s_pxCurrentCache->AddEdgeToCache(uVertex2Index, uVertex0Index);
        else
            s_pxCurrentCache->AddEdgeToCache(uVertex2Index, uVertex3Index);
    }

    if (uFlags.m_bEdge3IsConvex)
        s_pxCurrentCache->AddEdgeToCache(uVertex3Index, uVertex0Index);

    if (uFlags.m_bVertex0IsConvex)
        s_pxCurrentCache->AddVertexToCache(uVertex0Index);

    if (uFlags.m_bVertex1IsConvex)
        s_pxCurrentCache->AddVertexToCache(uVertex1Index);

    if (uFlags.m_bVertex2IsConvex)
        s_pxCurrentCache->AddVertexToCache(uVertex2Index);

    if (uFlags.m_bVertex3IsConvex)
        s_pxCurrentCache->AddVertexToCache(uVertex3Index);
}

// Whether a face's triangle touches the box.
bool Asura_Physics_Zone::DoesFaceIntersectAABB(const unsigned int uFaceID, const Asura_Bounding_Box &xTestBB) const
{
    const Asura_AVector3 &xV0 = GetFaceVertex(uFaceID, 0);
    const Asura_AVector3 &xV1 = GetFaceVertex(uFaceID, 1);
    const Asura_AVector3 &xV2 = GetFaceVertex(uFaceID, 2);
    float fTriVerts[3][3] =
    {
        { xV0.GetX(), xV0.GetY(), xV0.GetZ() },
        { xV1.GetX(), xV1.GetY(), xV1.GetZ() },
        { xV2.GetX(), xV2.GetY(), xV2.GetZ() }
    };
    float boxcenter[3] = { 0.5f * (xTestBB.MaxX + xTestBB.MinX), 0.5f * (xTestBB.MaxY + xTestBB.MinY), 0.5f * (xTestBB.MaxZ + xTestBB.MinZ) };
    float boxhalfsize[3] = { 0.5f * (xTestBB.MaxX - xTestBB.MinX), 0.5f * (xTestBB.MaxY - xTestBB.MinY), 0.5f * (xTestBB.MaxZ - xTestBB.MinZ) };

    return triBoxOverlap(boxcenter, boxhalfsize, fTriVerts) != 0;
}

// Face triangle vs oriented box: the triangle is moved into the box's frame (about the triangle's centre) and tested
// against the box's own bounding box there.
bool Asura_Physics_Zone::DoesFaceIntersectOBB(const unsigned int uFaceID, const Asura_Collision_Object &xTestObject,
                                              const Asura_Vector_3 xObjectPosition,
                                              const Asura_Matrix_3x3 xObjectOrientation) const
{
    Asura_AVector3 xV0 = GetFaceVertex(uFaceID, 0);
    Asura_AVector3 xV1 = GetFaceVertex(uFaceID, 1);
    Asura_AVector3 xV2 = GetFaceVertex(uFaceID, 2);

    float fThird = 1.0f / 3.0f;
    Asura_AVector3 xCentre = (xV0 + xV1 + xV2) * fThird;
    xV0 -= xCentre;
    xV1 -= xCentre;
    xV2 -= xCentre;

    Asura_AVector3 xPos = xObjectPosition;
    xPos -= xCentre;

    Asura_AMatrix3x3 xTransposedOri;
    xTransposedOri.FromMat3(xObjectOrientation);
    xTransposedOri.Transpose();

    xV0 = xV0 * xTransposedOri;
    xV1 = xV1 * xTransposedOri;
    xV2 = xV2 * xTransposedOri;
    xPos = xPos * xTransposedOri;

    float fTriVerts[3][3] =
    {
        { xV0.GetX(),
          xV0.GetY(),
          xV0.GetZ() },
        { xV1.GetX(),
          xV1.GetY(),
          xV1.GetZ() },
        { xV2.GetX(),
          xV2.GetY(),
          xV2.GetZ() }
    };

    Asura_Bounding_Box xTestBB = xTestObject.GetBoundingBox();

    float boxcenter[3] = { 0.5f * (xTestBB.MaxX + xTestBB.MinX) + xPos.GetX(), 0.5f * (xTestBB.MaxY + xTestBB.MinY) + xPos.GetY(), 0.5f * (xTestBB.MaxZ + xTestBB.MinZ) + xPos.GetZ() };
    float boxhalfsize[3] = { 0.5f * (xTestBB.MaxX - xTestBB.MinX), 0.5f * (xTestBB.MaxY - xTestBB.MinY), 0.5f * (xTestBB.MaxZ - xTestBB.MinZ) };

    return triBoxOverlap(boxcenter, boxhalfsize, fTriVerts) != 0;
}

// Casts the query's ray through the sector tree; on a hit fills in the hit polygon's normal, flags, material and face
// ID.
bool Asura_Physics_Zone::FindPolyInLOS(const Asura_LOS_InputData *pxInputData, Asura_LOS_OutputData *pxOutputData)
{
    if (m_uNumberOfSectors == 0)
    {
        return false;
    }

    g_pxInputData = pxInputData;
    g_pxOutputData = pxOutputData;

    g_uHitSector = 0xFFFFFFFF;
    s_pxCurrentZone = this;

    m_xSectorsTree.TestTreeWithRay(pxInputData->m_xOrigin, pxInputData->m_xDirection,
                                   &pxOutputData->m_fDistanceToIntersection, FindPoly_SectorCallback, 0);

    if (g_uHitSector != 0xFFFFFFFF)
    {
        const Asura_Physics_Environment_Sector &xSector = m_pxSectors[g_uHitSector];
        const Asura_Physics_Environment_Face &xFace = m_pxFaces[xSector.m_uFaceIndexOffset + g_uHitPoly];
        unsigned int uOffset = xSector.m_uVertexIndexOffset;

        const Asura_AVector3 &xV0 = m_pxVertices[xFace.m_usVertexID[0] + uOffset].m_xPosition;
        const Asura_AVector3 &xV1 = m_pxVertices[xFace.m_usVertexID[1] + uOffset].m_xPosition;
        const Asura_AVector3 &xV2 = m_pxVertices[xFace.m_usVertexID[2] + uOffset].m_xPosition;

        Asura_AVector3 xNormal = (xV1 - xV0) ^ (xV2 - xV0);
        xNormal.Normalise();

        pxOutputData->m_xNormal = xNormal;
        pxOutputData->m_usPolyFlags = GetFlagsForPolygonInSector(xSector, g_uHitPoly);
        pxOutputData->m_sMaterialID = m_psMaterialIDs[xSector.m_uMaterialIDOffset + g_uHitPoly];

        pxOutputData->m_uEnvironmentFaceIndex = g_uHitSector << 16;
        pxOutputData->m_uEnvironmentFaceIndex += g_uHitPoly * 2;

        return true;
    }

    return false;
}

// Casts the query's ray through the face tree of a sector it passes through.
void Asura_Physics_Zone::FindPoly_SectorCallback(const unsigned int uIndex)
{
    s_uCurrentAABBSector = uIndex;
    s_pxCurrentZone->m_pxSectors[uIndex].m_xFaceTree.TestTreeWithRay(
        g_pxInputData->m_xOrigin, g_pxInputData->m_xDirection, &g_pxOutputData->m_fDistanceToIntersection,
        FindPoly_PolyCallback, 1);
}

// Ray vs a polygon's triangles, keeping the nearest hit. Back faces only count on double-sided polygons (flag bit 0)
// or when the query asks for them.
void Asura_Physics_Zone::FindPoly_PolyCallback(const unsigned int uIndex)
{
    const Asura_Physics_Environment_Sector &xSector = s_pxCurrentZone->m_pxSectors[s_uCurrentAABBSector];

    short sFlags = s_pxCurrentZone->GetFlagsForPolygonInSector(xSector, uIndex);

    if (Asura_LOS::GetPolyFlagsToTestFor() != 0xFFFFFFFF)
    {
        if (!(sFlags & Asura_LOS::GetPolyFlagsToTestFor()))
            return;
    }

    if (sFlags & Asura_LOS::GetPolyFlagsToIgnore())
        return;

    const Asura_Physics_Environment_Face &xFace = s_pxCurrentZone->m_pxFaces[xSector.m_uFaceIndexOffset + uIndex];

    unsigned int uOffset = xSector.m_uVertexIndexOffset;
    unsigned int uVertex0Index = xFace.m_usVertexID[0] + uOffset;
    unsigned int uVertex1Index = xFace.m_usVertexID[1] + uOffset;
    unsigned int uVertex2Index = xFace.m_usVertexID[2] + uOffset;

    bool bIncludeBackfacing = (sFlags & 1) || g_pxInputData->m_bIncludeBackfacing;
    bool bFacingToward;

    float fDistance = Asura_Maths::RayIntersectsTri(
        g_pxInputData->m_xOrigin, g_pxInputData->m_xDirection,
        Asura_Vector_3(s_pxCurrentZone->m_pxVertices[uVertex0Index].m_xPosition),
        Asura_Vector_3(s_pxCurrentZone->m_pxVertices[uVertex1Index].m_xPosition),
        Asura_Vector_3(s_pxCurrentZone->m_pxVertices[uVertex2Index].m_xPosition), bFacingToward);

    if (fDistance >= 0.0f && fDistance < g_pxOutputData->m_fDistanceToIntersection)
    {
        if (bFacingToward || bIncludeBackfacing)
        {
            g_pxOutputData->m_fDistanceToIntersection = fDistance;
            g_uHitSector = s_uCurrentAABBSector;
            g_uHitPoly = uIndex;
        }
    }
    else if (xFace.m_usVertexID[3] != 0xFFFF)
    {
        unsigned int uVertex3Index = xFace.m_usVertexID[3] + uOffset;
        fDistance = Asura_Maths::RayIntersectsTri(
            g_pxInputData->m_xOrigin, g_pxInputData->m_xDirection,
            Asura_Vector_3(s_pxCurrentZone->m_pxVertices[uVertex2Index].m_xPosition),
            Asura_Vector_3(s_pxCurrentZone->m_pxVertices[uVertex3Index].m_xPosition),
            Asura_Vector_3(s_pxCurrentZone->m_pxVertices[uVertex0Index].m_xPosition), bFacingToward);

        if (fDistance >= 0.0f && fDistance < g_pxOutputData->m_fDistanceToIntersection)
        {
            if (bFacingToward || bIncludeBackfacing)
            {
                g_pxOutputData->m_fDistanceToIntersection = fDistance;
                g_uHitSector = s_uCurrentAABBSector;
                g_uHitPoly = uIndex;
            }
        }
    }
}

// Searches the zone's cache box: the sectors it touches, then their faces.
inline void Asura_Physics_Zone::FillCache(Asura_Physics_EnvironmentCache *pxCache)
{
    if (m_uNumberOfSectors == 0)
        return;
    s_pxCurrentCache = pxCache;
    s_pxCurrentZone = this;
    m_xSectorsTree.TestTreeWithBB(pxCache->GetCacheBoundingBox(), FillCache_SectorCallback, 0);
}

Asura_Physics_Zone Asura_Physics_Environment::s_xZone;

void Asura_Physics_Environment::Initialise()
{
}

void Asura_Physics_Environment::Reset()
{
    s_xZone.Reset();
}

void Asura_Physics_Environment::Shutdown()
{
    s_xZone.Reset();
}

bool Asura_Physics_Environment::FindPolyInLOS(const Asura_LOS_InputData *pxInputData,
                                              Asura_LOS_OutputData *pxOutputData)
{
    return s_xZone.FindPolyInLOS(pxInputData, pxOutputData);
}

void Asura_Physics_Environment::FillCache(Asura_Physics_EnvironmentCache *pxCache)
{
    s_xZone.FillCache(pxCache);
}

// Whether a triangle touches the box.
bool Asura_Physics_Environment::DoesFaceIntersectAABB(const Asura_AVector3 &xVertex0, const Asura_AVector3 &xVertex1,
                                                      const Asura_AVector3 &xVertex2, const Asura_Bounding_Box &xBox)
{
    float fTriVerts[3][3] =
    {
        { xVertex0.GetX(),
          xVertex0.GetY(),
          xVertex0.GetZ() },
        { xVertex1.GetX(),
          xVertex1.GetY(),
          xVertex1.GetZ() },
        { xVertex2.GetX(),
          xVertex2.GetY(),
          xVertex2.GetZ() }
    };
    float boxcenter[3] = { 0.5f * (xBox.MaxX + xBox.MinX), 0.5f * (xBox.MaxY + xBox.MinY), 0.5f * (xBox.MaxZ + xBox.MinZ) };
    float boxhalfsize[3] = { 0.5f * (xBox.MaxX - xBox.MinX), 0.5f * (xBox.MaxY - xBox.MinY), 0.5f * (xBox.MaxZ - xBox.MinZ) };

    return triBoxOverlap(boxcenter, boxhalfsize, fTriVerts) != 0;
}

// Edge vs box: the box axes, then the edge's cross products with them.
bool Asura_Physics_Environment::DoesEdgeIntersectAABB(const Asura_AVector3 &xEdge0, const Asura_AVector3 &xEdge1,
                                                      const Asura_Bounding_Box &xTestBB)
{
    Asura_AVector3 xBoxExtents, xDiff, xDir, fAWdU;
    Asura_AVector3 xBBCentre = xTestBB.CalculateCentre();

    xDir.SetX(0.5f * (xEdge1.GetX() - xEdge0.GetX()));
    xBoxExtents.SetX(xTestBB.MaxX - xBBCentre.GetX());
    xDiff.SetX(0.5f * (xEdge1.GetX() + xEdge0.GetX()) - xBBCentre.GetX());
    fAWdU.SetX(Asura_Maths::Abs(xDir.GetX()));
    if (Asura_Maths::Abs(xDiff.GetX()) > xBoxExtents.GetX() + fAWdU.GetX())
        return false;

    xDir.SetY(0.5f * (xEdge1.GetY() - xEdge0.GetY()));
    xBoxExtents.SetY(xTestBB.MaxY - xBBCentre.GetY());
    xDiff.SetY(0.5f * (xEdge1.GetY() + xEdge0.GetY()) - xBBCentre.GetY());
    fAWdU.SetY(Asura_Maths::Abs(xDir.GetY()));
    if (Asura_Maths::Abs(xDiff.GetY()) > xBoxExtents.GetY() + fAWdU.GetY())
        return false;

    xDir.SetZ(0.5f * (xEdge1.GetZ() - xEdge0.GetZ()));
    xBoxExtents.SetZ(xTestBB.MaxZ - xBBCentre.GetZ());
    xDiff.SetZ(0.5f * (xEdge1.GetZ() + xEdge0.GetZ()) - xBBCentre.GetZ());
    fAWdU.SetZ(Asura_Maths::Abs(xDir.GetZ()));
    if (Asura_Maths::Abs(xDiff.GetZ()) > xBoxExtents.GetZ() + fAWdU.GetZ())
        return false;

    float f0 = xDir.GetY() * xDiff.GetZ() - xDir.GetZ() * xDiff.GetY();
    if (Asura_Maths::Abs(f0) > xBoxExtents.GetY() * fAWdU.GetZ() + xBoxExtents.GetZ() * fAWdU.GetY())
        return false;

    float f1 = xDir.GetZ() * xDiff.GetX() - xDir.GetX() * xDiff.GetZ();
    if (Asura_Maths::Abs(f1) > xBoxExtents.GetX() * fAWdU.GetZ() + xBoxExtents.GetZ() * fAWdU.GetX())
        return false;

    float f2 = xDir.GetX() * xDiff.GetY() - xDir.GetY() * xDiff.GetX();
    if (Asura_Maths::Abs(f2) > xBoxExtents.GetX() * fAWdU.GetY() + xBoxExtents.GetY() * fAWdU.GetX())
        return false;

    return true;
}
