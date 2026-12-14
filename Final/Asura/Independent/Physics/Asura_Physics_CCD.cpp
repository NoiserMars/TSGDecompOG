// Continuous collision detection: polygon clipping / projection helpers, the swept box tests the movement query uses,
// box / triangle / sphere penetration tests, and the sphere groups that stand in for boxes.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Mem.h"
#include "Asura_AVector3.h"
#include "Asura_Maths.h"
#include "Asura_Maths_Scalar.h"
#include "Asura_Physics_CollisionMesh.h"
#include "Asura_OBB.h"
#include "Asura_Physics_RigidBodyDefinition.h"
#include "Asura_Physics_CCD.h"
#include "Asura_Physics_SphereGroup.h"
#include "Asura_AMatrix3x3.h"
#include "Asura_Physics_RigidBody.h"
#include "Asura_Physics_Zone.h"
#include "Asura_Physics_EnvironmentCache.h"
#include "Asura_Physics.h"

// The box's largest half extent.
inline float Asura_OBB::GetMaximumHalfExtent() const
{
    float fMaxRadius = m_xHalfExtents.GetX();
    fMaxRadius = Asura_Maths::Max(fMaxRadius, m_xHalfExtents.GetY());
    fMaxRadius = Asura_Maths::Max(fMaxRadius, m_xHalfExtents.GetZ());
    return fMaxRadius;
}

// Min and max sphere count of a sphere stack.
static const unsigned int uASURA_MIN_NUMBER_OF_SPHERES_IN_SPHEREGROUP = 2;
static const unsigned int uASURA_MAX_NUMBER_OF_SPHERES_IN_SPHEREGROUP = 4;

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Clips a convex polygon against a plane, keeping the front part. Returns the new vertex count (0 when the whole
// polygon is behind the plane).
static unsigned int ClipPolyToPlane(Asura_AVector3 *pxVertices, unsigned int uVertexCount, Asura_AVector3 *pxNewVertices,
                                    Asura_AVector3 &xPlaneNormal, float fPlaneConstant)
{
    unsigned int uNewVertexCount = 0;

    float fDot[12];

    bool bAllNegative = true;
    for (unsigned int u = 0; u < uVertexCount; u++) {
        fDot[u] = pxVertices[u] * xPlaneNormal + fPlaneConstant;
        if (fDot[u] >= 0.0f) {
            bAllNegative = false;
        }
    }

    if (bAllNegative) {
        return 0;
    }

    for (unsigned int u = 0; u < uVertexCount; u++) {
        unsigned int uPrevious = uVertexCount - 1;
        if (u) {
            uPrevious = u - 1;
        }

        if (fDot[u] < 0.0f) {
            if (fDot[uPrevious] >= 0.0f) {
                Asura_AVector3 xEdge = pxVertices[uPrevious] - pxVertices[u];
                float fLambda = fDot[uPrevious] / (xEdge * xPlaneNormal);
                if (fLambda < 0.0f) {
                    fLambda = 0.0f;
                }
                if (fLambda > 1.0f) {
                    fLambda = 1.0f;
                }
                pxNewVertices[uNewVertexCount] = pxVertices[uPrevious] - xEdge * fLambda;
                uNewVertexCount++;
            }
        } else {
            if (fDot[uPrevious] < 0.0f) {
                Asura_AVector3 xEdge = pxVertices[u] - pxVertices[uPrevious];
                float fLambda = fDot[u] / (xEdge * xPlaneNormal);
                if (fLambda < 0.0f) {
                    fLambda = 0.0f;
                }
                if (fLambda > 1.0f) {
                    fLambda = 1.0f;
                }
                pxNewVertices[uNewVertexCount] = pxVertices[u] - xEdge * fLambda;
                uNewVertexCount++;
            }
            pxNewVertices[uNewVertexCount] = pxVertices[u];
            uNewVertexCount++;
        }
    }

    return uNewVertexCount;
}

// Clips an edge against a plane, keeping the front part. Returns 2, or 0 when the edge is behind the plane.
static unsigned int ClipEdgeToPlane(Asura_AVector3 *pxEdge, Asura_AVector3 *pxNewEdge, Asura_AVector3 &xPlaneNormal,
                                    float fPlaneConstant)
{
    float fDot0 = pxEdge[0] * xPlaneNormal + fPlaneConstant;
    float fDot1 = pxEdge[1] * xPlaneNormal + fPlaneConstant;

    bool bVert0Behind = fDot0 < 0.0f;
    bool bVert1Behind = fDot1 < 0.0f;

    if (bVert0Behind && bVert1Behind) {
        return 0;
    }

    if (bVert0Behind) {
        Asura_AVector3 xEdge = pxEdge[1] - pxEdge[0];
        float f = xEdge * xPlaneNormal;
        float fLambda = fDot1 / f;
        if (fLambda < 0.0f) {
            fLambda = 0.0f;
        }
        if (fLambda > 1.0f) {
            fLambda = 1.0f;
        }
        pxNewEdge[0] = pxEdge[1] - xEdge * fLambda;
        pxNewEdge[1] = pxEdge[1];
        return 2;
    }

    if (bVert1Behind) {
        Asura_AVector3 xEdge = pxEdge[0] - pxEdge[1];
        float f = xEdge * xPlaneNormal;
        float fLambda = fDot0 / f;
        if (fLambda < 0.0f) {
            fLambda = 0.0f;
        }
        if (fLambda > 1.0f) {
            fLambda = 1.0f;
        }
        pxNewEdge[0] = pxEdge[0];
        pxNewEdge[1] = pxEdge[0] - xEdge * fLambda;
        return 2;
    }

    pxNewEdge[0] = pxEdge[0];
    pxNewEdge[1] = pxEdge[1];
    return 2;
}

// Clips a polygon against every edge plane of a convex clipper polygon. Returns the vertices left (0 when nothing is
// left, the polygons are degenerate or the result grows too large).
static unsigned int ClipPolyToPoly(const Asura_AVector3 *pxClipperVertices, const unsigned int uNumberOfClipperVertices,
                                   const Asura_AVector3 *pxClippedVertices, unsigned int uNumberOfVerticesToClip,
                                   Asura_AVector3 *pxResultVertices)
{
    if (uNumberOfClipperVertices < 3) {
        return 0;
    }
    if (uNumberOfVerticesToClip < 3) {
        return 0;
    }

    Asura_AVector3 xClipperNormal = (pxClipperVertices[1] - pxClipperVertices[0]) ^ (pxClipperVertices[2] - pxClipperVertices[0]);
    float fMagnitude = xClipperNormal.NormaliseReturningMagnitude();
    if (0.0f == fMagnitude) {
        return 0;
    }

    unsigned int uNumberOfClippedVertices = uNumberOfVerticesToClip;
    Asura_Mem::Platform_Copy(pxResultVertices, pxClippedVertices, uNumberOfClippedVertices * sizeof(Asura_AVector3));

    Asura_AVector3 axBuffer[10];

    unsigned int uStart = uNumberOfClipperVertices - 1;

    Asura_AVector3 xCentre = pxClipperVertices[0] + pxClipperVertices[1] + pxClipperVertices[2] + pxClipperVertices[3];
    xCentre *= 0.25f;

    for (unsigned int uEnd = 0; uEnd < uNumberOfClipperVertices; uEnd++) {
        Asura_AVector3 xEdgeStart = pxClipperVertices[uStart];
        Asura_AVector3 xEdgeEnd = pxClipperVertices[uEnd];
        Asura_AVector3 xPlaneNormal = (xEdgeEnd - xEdgeStart) ^ xClipperNormal;
        xPlaneNormal.NormaliseReturningMagnitude();
        float fPlaneConstant = -xEdgeStart * xPlaneNormal;
        if (xCentre * xPlaneNormal + fPlaneConstant < 0.0f) {
            xPlaneNormal = -xPlaneNormal;
            fPlaneConstant = -fPlaneConstant;
        }
        if (xCentre * xPlaneNormal + fPlaneConstant < 0.0f) {
            return 0;
        }

        uNumberOfClippedVertices = ClipPolyToPlane(pxResultVertices, uNumberOfClippedVertices, axBuffer, xPlaneNormal,
                                                    fPlaneConstant);
        if (uNumberOfClippedVertices > 8) {
            return 0;
        }
        Asura_Mem::Platform_Copy(pxResultVertices, axBuffer, uNumberOfClippedVertices * sizeof(Asura_AVector3));
        if (!uNumberOfClippedVertices) {
            return 0;
        }
        uStart = uEnd;
    }

    return uNumberOfClippedVertices;
}

// Clips an edge against every edge plane of a convex clipper polygon. Returns 2, or 0 when nothing is left.
static unsigned int ClipEdgeToPoly(const Asura_AVector3 *pxClipperVertices, const unsigned int uNumberOfClipperVertices,
                                   const Asura_AVector3 *pxClippedVertices, Asura_AVector3 *pxResultVertices)
{
    if (uNumberOfClipperVertices < 3) {
        return 0;
    }

    Asura_AVector3 xClipperNormal = (pxClipperVertices[1] - pxClipperVertices[0]) ^ (pxClipperVertices[2] - pxClipperVertices[0]);
    xClipperNormal.Normalise();

    unsigned int uNumberOfClippedVertices = 2;
    Asura_Mem::Platform_Copy(pxResultVertices, pxClippedVertices, 2 * sizeof(Asura_AVector3));

    Asura_AVector3 axBuffer[2];

    unsigned int uStart = uNumberOfClipperVertices - 1;

    Asura_AVector3 xCentre = pxClipperVertices[0] + pxClipperVertices[1] + pxClipperVertices[2] + pxClipperVertices[3];
    xCentre *= 0.25f;

    for (unsigned int uEnd = 0; uEnd < uNumberOfClipperVertices; uEnd++) {
        Asura_AVector3 xEdgeStart = pxClipperVertices[uStart];
        Asura_AVector3 xEdgeEnd = pxClipperVertices[uEnd];
        Asura_AVector3 xPlaneNormal = (xEdgeEnd - xEdgeStart) ^ xClipperNormal;
        xPlaneNormal.NormaliseReturningMagnitude();
        float fPlaneConstant = -xEdgeStart * xPlaneNormal;
        if (xCentre * xPlaneNormal + fPlaneConstant < 0.0f) {
            xPlaneNormal = -xPlaneNormal;
            fPlaneConstant = -fPlaneConstant;
        }
        if (xCentre * xPlaneNormal + fPlaneConstant < 0.0f) {
            return 0;
        }

        uNumberOfClippedVertices = ClipEdgeToPlane(pxResultVertices, axBuffer, xPlaneNormal, fPlaneConstant);
        if (!uNumberOfClippedVertices) {
            return 0;
        }
        Asura_Mem::Platform_Copy(pxResultVertices, axBuffer, uNumberOfClippedVertices * sizeof(Asura_AVector3));
        uStart = uEnd;
    }

    return uNumberOfClippedVertices;
}

// The nearest point to a vertex on an edge.
static void ProjectVertexOntoEdge(const Asura_AVector3 &xVertex, const Asura_AVector3 *pxEdge, Asura_AVector3 &xResult)
{
    Asura_AVector3 xAlongEdge = pxEdge[1] - pxEdge[0];
    Asura_AVector3 xEdgeToVertex = xVertex - pxEdge[0];

    float fLengthOfEdgeSquared = xAlongEdge * xAlongEdge;
    if (fLengthOfEdgeSquared > 0.0f) {
        float fLambda = Asura_Maths::ClampToRange((xAlongEdge * xEdgeToVertex) / fLengthOfEdgeSquared, 0.0f, 1.0f);
        xResult = pxEdge[0] + xAlongEdge * fLambda;
    } else {
        xResult = pxEdge[0];
    }
}

// Nearest points between two edges: the point on edge A nearest edge B, and that point projected onto edge B.
static void ProjectEdgeOntoEdge(const Asura_AVector3 *pxEdgeA, const Asura_AVector3 *pxEdgeB, Asura_AVector3 &xResultA,
                                Asura_AVector3 &xResultB)
{
    Asura_AVector3 xAlongEdgeA = pxEdgeA[1] - pxEdgeA[0];
    Asura_AVector3 xAlongEdgeB = pxEdgeB[1] - pxEdgeB[0];

    Asura_AVector3 xNormal = xAlongEdgeA ^ xAlongEdgeB;
    Asura_AVector3 xM = xNormal ^ xAlongEdgeB;

    Asura_AVector3 xBetweenEdges = pxEdgeB[0] - pxEdgeA[0];

    float fNumerator = xBetweenEdges * xM;
    float fDenominator = xAlongEdgeA * xM;
    float fLambda = Asura_Maths::ClampToRange(fNumerator / fDenominator, 0.0f, 1.0f);

    xResultA = pxEdgeA[0] + xAlongEdgeA * fLambda;
    ProjectVertexOntoEdge(xResultA, pxEdgeB, xResultB);
}

// The nearest point to a vertex on the plane of a face.
static void ProjectVertexOntoFace(const Asura_AVector3 &xVertex, const Asura_AVector3 *pxFace, Asura_AVector3 &xResult)
{
    Asura_AVector3 xFaceNormal = (pxFace[1] - pxFace[0]) ^ (pxFace[2] - pxFace[0]);
    xFaceNormal.Normalise();

    float fDistanceFromFace = (xVertex - pxFace[0]) * xFaceNormal;
    xResult = xVertex - xFaceNormal * fDistanceFromFace;
}

// Clips an edge to a face and projects the clipped points onto the face. Returns the point count (0 or 2).
static unsigned int ProjectEdgeOntoFace(const Asura_AVector3 *pxEdge, const Asura_AVector3 *pxFace,
                                        Asura_AVector3 *pxProjectedVerticesEdge, Asura_AVector3 *pxProjectedVerticesFace,
                                        unsigned int uNumberOfFaceVertices)
{
    unsigned int uNumberOfPoints = ClipEdgeToPoly(pxFace, uNumberOfFaceVertices, pxEdge, pxProjectedVerticesEdge);
    if (uNumberOfPoints < 2) {
        return 0;
    }

    for (unsigned int u = 0; u < uNumberOfPoints; u++) {
        ProjectVertexOntoFace(pxProjectedVerticesEdge[u], pxFace, pxProjectedVerticesFace[u]);
    }

    return uNumberOfPoints;
}

// Clips face B to face A and projects the clipped points onto face A. Returns the point count (0 when fewer than three
// are left).
static unsigned int ProjectFaceOntoFace(const Asura_AVector3 *pxFaceA, const Asura_AVector3 *pxFaceB,
                                        Asura_AVector3 *pxProjectedVerticesFaceA, Asura_AVector3 *pxProjectedVerticesFaceB,
                                        unsigned int uNumberOfVerticesA, unsigned int uNumberOfVerticesB)
{
    unsigned int uNumberOfPoints = ClipPolyToPoly(pxFaceA, uNumberOfVerticesA, pxFaceB, uNumberOfVerticesB,
                                                  pxProjectedVerticesFaceB);
    if (uNumberOfPoints <= 2) {
        return 0;
    }

    for (unsigned int u = 0; u < uNumberOfPoints; u++) {
        ProjectVertexOntoFace(pxProjectedVerticesFaceB[u], pxFaceA, pxProjectedVerticesFaceA[u]);
    }

    return uNumberOfPoints;
}

#pragma dont_inline on
// Contact points of two rigid bodies touching along an axis: each body's support feature (vertex, edge or face) along
// the axis, projected onto the other's. Returns the contact point count.
unsigned int Asura_Physics_CCD::FindContactPointsFromSupportFeatures(Asura_AVector3 *pxContactPointsForA,
                                                                     Asura_AVector3 *pxContactPointsForB,
                                                                     const Asura_Physics_RigidBodyInstance *pxInstanceA,
                                                                     const Asura_Physics_RigidBodyInstance *pxInstanceB,
                                                                     const Asura_AVector3 &xAxis)
{
    Asura_AVector3 axSupportPointsForA[4];
    Asura_AVector3 axSupportPointsForB[4];

    unsigned int uNumberOfSupportPointsForA = pxInstanceA->GetSupportFeature(axSupportPointsForA, xAxis);
    unsigned int uNumberOfSupportPointsForB = pxInstanceB->GetSupportFeature(axSupportPointsForB, -xAxis);

    switch (uNumberOfSupportPointsForA) {
    default:
        return 0;
    case 1:
        pxContactPointsForA[0] = axSupportPointsForA[0];
        switch (uNumberOfSupportPointsForB) {
        default:
            return 0;
        case 1:
            pxContactPointsForB[0] = axSupportPointsForB[0];
            return 1;
        case 2:
            ProjectVertexOntoEdge(axSupportPointsForA[0], axSupportPointsForB, pxContactPointsForB[0]);
            return 1;
        case 4:
            ProjectVertexOntoFace(axSupportPointsForA[0], axSupportPointsForB, pxContactPointsForB[0]);
            return 1;
        }
    case 2:
        switch (uNumberOfSupportPointsForB) {
        default:
            return 0;
        case 1:
            pxContactPointsForB[0] = axSupportPointsForB[0];
            ProjectVertexOntoEdge(axSupportPointsForB[0], axSupportPointsForA, pxContactPointsForA[0]);
            return 1;
        case 2:
            ProjectEdgeOntoEdge(axSupportPointsForA, axSupportPointsForB, pxContactPointsForA[0], pxContactPointsForB[0]);
            return 1;
        case 4:
            return ProjectEdgeOntoFace(axSupportPointsForA, axSupportPointsForB, pxContactPointsForA, pxContactPointsForB, 4);
        }
    case 4:
        switch (uNumberOfSupportPointsForB) {
        default:
            return 0;
        case 1:
            pxContactPointsForB[0] = axSupportPointsForB[0];
            ProjectVertexOntoFace(axSupportPointsForB[0], axSupportPointsForA, pxContactPointsForA[0]);
            return 1;
        case 2:
            return ProjectEdgeOntoFace(axSupportPointsForB, axSupportPointsForA, pxContactPointsForB, pxContactPointsForA, 4);
        case 4:
            return ProjectFaceOntoFace(axSupportPointsForA, axSupportPointsForB, pxContactPointsForA, pxContactPointsForB, 4,
                                       4);
        }
    }
}

// Penetration of two overlapping boxes. Separating-axis test over both boxes' axes and their cross products -> axis of
// least overlap (pointing from the first box to the second) and its depth.
bool Asura_Physics_CCD::FindPenetration_OBBVsOBB(const Asura_OBB &xObjectA, const Asura_OBB &xObjectB, float &fPenetration,
                                                 Asura_AVector3 &xAxis)
{
    const Asura_AMatrix3x3 &xA = xObjectA.GetOrientation();
    const Asura_AMatrix3x3 &xB = xObjectB.GetOrientation();
    Asura_AVector3 axAxes[15];
    axAxes[0] = xA.m_xCol1;
    axAxes[1] = xA.m_xCol2;
    axAxes[2] = xA.m_xCol3;
    axAxes[3] = xB.m_xCol1;
    axAxes[4] = xB.m_xCol2;
    axAxes[5] = xB.m_xCol3;
    axAxes[6] = xA.m_xCol1 ^ xB.m_xCol1;
    axAxes[7] = xA.m_xCol1 ^ xB.m_xCol2;
    axAxes[8] = xA.m_xCol1 ^ xB.m_xCol3;
    axAxes[9] = xA.m_xCol2 ^ xB.m_xCol1;
    axAxes[10] = xA.m_xCol2 ^ xB.m_xCol2;
    axAxes[11] = xA.m_xCol2 ^ xB.m_xCol3;
    axAxes[12] = xA.m_xCol3 ^ xB.m_xCol1;
    axAxes[13] = xA.m_xCol3 ^ xB.m_xCol2;
    axAxes[14] = xA.m_xCol3 ^ xB.m_xCol3;

    float fMinimumDistance = 1.0e30f;
    unsigned int uBestAxis = 15;
    for (unsigned int u = 0; u < 15; u++) {
        if (axAxes[u].m_fX * axAxes[u].m_fX + axAxes[u].m_fY * axAxes[u].m_fY + axAxes[u].m_fZ * axAxes[u].m_fZ < 0.001f) {
            continue;
        }
        axAxes[u].Normalise();

        float fCentreA, fHalfExtentA;
        xObjectA.GetCentreAndHalfExtentAlongAxis(axAxes[u], fCentreA, fHalfExtentA);
        float fCentreB, fHalfExtentB;
        xObjectB.GetCentreAndHalfExtentAlongAxis(axAxes[u], fCentreB, fHalfExtentB);

        float fOverlap = (fCentreA + fHalfExtentA) - (fCentreB - fHalfExtentB);
        float fOtherOverlap = (fCentreB + fHalfExtentB) - (fCentreA - fHalfExtentA);
        if (fOtherOverlap < fOverlap) {
            fOverlap = fOtherOverlap;
        }
        if (fOverlap < 0.0f) {
            return false;
        }
        if (fOverlap < fMinimumDistance) {
            uBestAxis = u;
            fMinimumDistance = fOverlap;
        }
    }

    if (uBestAxis == 15) {
        return false;
    }

    fPenetration = fMinimumDistance;
    xAxis = axAxes[uBestAxis];
    Asura_AVector3 xAToB = xObjectB.GetCentre() - xObjectA.GetCentre();
    if (xAxis.m_fX * xAToB.m_fX + xAxis.m_fY * xAToB.m_fY + xAxis.m_fZ * xAToB.m_fZ > 0.0f) {
        xAxis = -xAxis;
    }
    return true;
}
#pragma dont_inline reset

// Sphere vs front of a triangle: penetration depth, axis from the nearest point on the triangle to the centre, and
// that nearest point.
bool Asura_Physics_CCD::FindPenetration_SphereVsTri(const Asura_Physics_Tri &xTri, const Asura_AVector3 &xSphereCentre,
                                                    const float fRadius, float &fPenetration, Asura_AVector3 &xPenetrationAxis,
                                                    Asura_AVector3 &xContactPoint)
{
    Asura_AVector3 xNearestPoint;
    FindClosestPointOnTriangle(xSphereCentre, xTri.m_xV[0], xTri.m_xV[1], xTri.m_xV[2], xNearestPoint);

    xPenetrationAxis = xSphereCentre - xNearestPoint;
    if (xPenetrationAxis * xPenetrationAxis > fRadius * fRadius) {
        return false;
    }

    Asura_AVector3 xNormal;
    xTri.GetUnnormalisedNormal(xNormal);
    if (xPenetrationAxis * xNormal < 0.0f) {
        return false;
    }

    xContactPoint = xNearestPoint;
    float fSeparation = xPenetrationAxis.NormaliseReturningMagnitude();
    fPenetration = fRadius - fSeparation;
    return true;
}

// Separating-axis sweep of one box against another at a relative velocity over the frame (time 0 to 1): first touch
// time and the axis they touch along. Already overlapping with no separating axis found -> time 0 and a normal
// opposing the velocity, unless bFlag asks for a failure instead.
bool Asura_Physics_CCD::FindTimeOfIntersection_SweptOBBVsOBB(const Asura_OBB &xObjectA, const Asura_OBB &xObjectB,
                                                             const Asura_AVector3 &xRelativeVelocity,
                                                             float &fTimeToImpact, Asura_AVector3 &xAxisUsed, bool bIgnoreInitialOverlap)
{
    const Asura_AMatrix3x3 &xA = xObjectA.GetOrientation();
    const Asura_AMatrix3x3 &xB = xObjectB.GetOrientation();
    Asura_AVector3 axAxes[15] = {
        xA.GetColumn1() ^ xB.GetColumn1(),
        xA.GetColumn1() ^ xB.GetColumn2(),
        xA.GetColumn1() ^ xB.GetColumn3(),
        xA.GetColumn2() ^ xB.GetColumn1(),
        xA.GetColumn2() ^ xB.GetColumn2(),
        xA.GetColumn2() ^ xB.GetColumn3(),
        xA.GetColumn3() ^ xB.GetColumn1(),
        xA.GetColumn3() ^ xB.GetColumn2(),
        xA.GetColumn3() ^ xB.GetColumn3(),
        xA.GetColumn1(),
        xA.GetColumn2(),
        xA.GetColumn3(),
        xB.GetColumn1(),
        xB.GetColumn2(),
        xB.GetColumn3(),
    };

    float fOverlapMinTime = -0.0001f;
    float fOverlapMaxTime = 1.0f;
    unsigned int uBestAxis = 15;

    const Asura_AVector3 xAToB = xObjectB.GetCentre() - xObjectA.GetCentre();

    for (unsigned int u = 0; u < 15; u++) {
        if (axAxes[u].MagnitudeSquared() < 0.001f) {
            continue;
        }

        if (axAxes[u] * xAToB > 0.0f) {
            axAxes[u] = -axAxes[u];
        }
        axAxes[u].Normalise();

        float fCentreA = 0.0f;
        float fExtentsA = 0.0f;
        xObjectA.GetCentreAndHalfExtentAlongAxis(axAxes[u], fCentreA, fExtentsA);

        float fCentreB = 0.0f;
        float fExtentsB = 0.0f;
        xObjectB.GetCentreAndHalfExtentAlongAxis(axAxes[u], fCentreB, fExtentsB);

        float fRelativeVelocityAlongAxis = xRelativeVelocity * axAxes[u];

        float fMinkowskiSumMin = fCentreA - fCentreB - fExtentsA - fExtentsB;
        float fMinkowskiSumMax = fCentreA - fCentreB + fExtentsA + fExtentsB;

        float fRayMin = Asura_Maths::Min(0.0f, fRelativeVelocityAlongAxis);
        float fRayMax = Asura_Maths::Max(0.0f, fRelativeVelocityAlongAxis);
        if (0.0f < fMinkowskiSumMin + fRayMin || 0.0f > fMinkowskiSumMax + fRayMax) {
            return false;
        }

        if (Asura_Maths::Abs(fRelativeVelocityAlongAxis) > 1.0e-7f) {
            float fTime1 = -fMinkowskiSumMax / fRelativeVelocityAlongAxis;
            float fTime2 = -fMinkowskiSumMin / fRelativeVelocityAlongAxis;
            float fMinTime = Asura_Maths::Min(fTime1, fTime2);
            float fMaxTime = Asura_Maths::Max(fTime1, fTime2);
            if (fMinTime > fOverlapMinTime) {
                fOverlapMinTime = fMinTime;
                uBestAxis = u;
            }
            fOverlapMaxTime = Asura_Maths::Min(fOverlapMaxTime, fMaxTime);
            if (fOverlapMaxTime < fOverlapMinTime) {
                return false;
            }
        }
    }

    if (uBestAxis >= 15) {
        if (bIgnoreInitialOverlap) {
            return false;
        }

        fTimeToImpact = 0.0f;
        xAxisUsed = -xRelativeVelocity;
        xAxisUsed.Normalise();
        return true;
    }

    if (fOverlapMinTime < fTimeToImpact) {
        fTimeToImpact = fOverlapMinTime;
        xAxisUsed = axAxes[uBestAxis];
        return true;
    }
    return false;
}

// Separating-axis sweep of a moving box against a triangle over the frame, starting from the last separating plane
// found. Gives the first-contact time (or the separation reached), the contact normal, and whether the contact is on
// an edge instead of the face.
float Asura_Physics_CCD::FindTimeOfIntersection_SweptOBBVsTri(const Asura_OBB &xOBB, const Asura_AVector3 &xVelocity,
                                                              const Asura_Physics_Tri &xTri, Asura_AVector3 &xAxisUsed,
                                                              unsigned int &uFirstPlane, bool &bHitEdge, bool bCheckVelocityVsNormal)
{
    Asura_AVector3 xTriNormal, xTriEdge0, xTriEdge1, xTriEdge2;
    bHitEdge = false;

    xTri.GetUnnormalisedNormal(xTriNormal);

    if (bCheckVelocityVsNormal && xTriNormal * xVelocity >= 0.0f) {
        return 2.0f;
    }

    xTri.GetEdge0(xTriEdge0);
    xTri.GetEdge1(xTriEdge1);
    xTri.GetEdge2(xTriEdge2);

    const Asura_AMatrix3x3 &xOrientation = xOBB.GetOrientation();
    Asura_AVector3 axAxes[13] = {
        xOrientation.GetColumn1() ^ xTriEdge0,
        xOrientation.GetColumn1() ^ xTriEdge1,
        xOrientation.GetColumn1() ^ xTriEdge2,
        xOrientation.GetColumn2() ^ xTriEdge0,
        xOrientation.GetColumn2() ^ xTriEdge1,
        xOrientation.GetColumn2() ^ xTriEdge2,
        xOrientation.GetColumn3() ^ xTriEdge0,
        xOrientation.GetColumn3() ^ xTriEdge1,
        xOrientation.GetColumn3() ^ xTriEdge2,
        xOrientation.GetColumn1(),
        xOrientation.GetColumn2(),
        xOrientation.GetColumn3(),
        xTriNormal,
    };

    float fOverlapMinTime = -0.0001f;
    float fOverlapMaxTime = 1.0f;
    unsigned int uBestAxis = 13;

    Asura_AVector3 xRelativeVelocity = xVelocity;

    const Asura_AVector3 xAToB = xTri.GetCentre() - xOBB.GetCentre();

    for (unsigned int u = 0; u < 13; u++) {
        unsigned int uAxis = uFirstPlane + u;
        if (uAxis >= 13) {
            uAxis -= 13;
        }

        Asura_AVector3 &xAxis = axAxes[uAxis];
        if (xAxis.MagnitudeSquared() < 0.001f) {
            continue;
        }

        if (xAxis * xAToB > 0.0f) {
            xAxis = -xAxis;
        }
        xAxis.Normalise();

        float fCentreA, fExtentsA;
        xOBB.GetCentreAndHalfExtentAlongAxis(xAxis, fCentreA, fExtentsA);

        float fCentreB, fExtentsB;
        xTri.GetCentreAndHalfExtentAlongAxis(xAxis, fCentreB, fExtentsB);

        float fRelativeVelocityAlongAxis = xRelativeVelocity * xAxis;

        float fMinkowskiSumMin = fCentreA - fCentreB - fExtentsA - fExtentsB;
        float fMinkowskiSumMax = fCentreA - fCentreB + fExtentsA + fExtentsB;

        float fRayMin = Asura_Maths::Min(0.0f, fRelativeVelocityAlongAxis);
        float fRayMax = Asura_Maths::Max(0.0f, fRelativeVelocityAlongAxis);
        if (0.0f < fMinkowskiSumMin + fRayMin || 0.0f > fMinkowskiSumMax + fRayMax) {
            uFirstPlane = uAxis;
            return 2.0f;
        }

        if (Asura_Maths::Abs(fRelativeVelocityAlongAxis) > 1.0e-7f) {
            float fTime1 = -fMinkowskiSumMax / fRelativeVelocityAlongAxis;
            float fTime2 = -fMinkowskiSumMin / fRelativeVelocityAlongAxis;
            float fMinTime = Asura_Maths::Min(fTime1, fTime2);
            float fMaxTime = Asura_Maths::Max(fTime1, fTime2);
            if (fMinTime > fOverlapMinTime) {
                fOverlapMinTime = fMinTime;
                uBestAxis = uAxis;
            }
            fOverlapMaxTime = Asura_Maths::Min(fOverlapMaxTime, fMaxTime);
        }

        if (fOverlapMaxTime < fOverlapMinTime || fOverlapMaxTime <= 0.0f) {
            uFirstPlane = uAxis;
            return 2.0f;
        }
    }

    if (uBestAxis >= 13) {
        return -1.0f;
    }

    xAxisUsed = axAxes[uBestAxis];
    xAxisUsed.Normalise();

    if (fOverlapMinTime >= 1.0f) {
        return 2.0f;
    }

    if (fOverlapMinTime >= 0.0f) {
        bHitEdge = axAxes[12] * xAxisUsed < 0.999f;
        return fOverlapMinTime;
    }

    return 0.0f;
}

// Separating-axis test of a box against a triangle: box axes, triangle normal, the nine edge cross products. On
// intersection gives the axis of least penetration (pointing from the triangle to the box) and its depth; also false
// when that axis points against the triangle's normal.
bool Asura_Physics_CCD::DoesOBBIntersectTri(const Asura_OBB &xOBB, const Asura_Physics_Tri &xTri, float &fPenetration,
                                            Asura_AVector3 &xAxis)
{
    Asura_AVector3 xTriNormal, xTriEdge0, xTriEdge1, xTriEdge2;
    xTri.GetUnnormalisedNormal(xTriNormal);
    xTri.GetEdge0(xTriEdge0);
    xTri.GetEdge1(xTriEdge1);
    xTri.GetEdge2(xTriEdge2);

    Asura_AVector3 axAxes[13] = {
        xOBB.GetOrientation().GetColumn1() ^ xTriEdge0,
        xOBB.GetOrientation().GetColumn1() ^ xTriEdge1,
        xOBB.GetOrientation().GetColumn1() ^ xTriEdge2,
        xOBB.GetOrientation().GetColumn2() ^ xTriEdge0,
        xOBB.GetOrientation().GetColumn2() ^ xTriEdge1,
        xOBB.GetOrientation().GetColumn2() ^ xTriEdge2,
        xOBB.GetOrientation().GetColumn3() ^ xTriEdge0,
        xOBB.GetOrientation().GetColumn3() ^ xTriEdge1,
        xOBB.GetOrientation().GetColumn3() ^ xTriEdge2,
        xOBB.GetOrientation().GetColumn1(),
        xOBB.GetOrientation().GetColumn2(),
        xOBB.GetOrientation().GetColumn3(),
        xTriNormal,
    };

    float afSeparationDistance[13];
    unsigned int uBestAxis;

    const Asura_AVector3 xAToB = xTri.GetCentre() - xOBB.GetCentre();

    for (unsigned int u = 0; u < 13; u++) {
        afSeparationDistance[u] = 2.5e29f;
        if (axAxes[u].MagnitudeSquared() < 0.001f) {
            continue;
        }

        if (axAxes[u] * xAToB > 0.0f) {
            axAxes[u] = -axAxes[u];
        }
        axAxes[u].Normalise();

        float fCentreA, fExtentsA;
        xOBB.GetCentreAndHalfExtentAlongAxis(axAxes[u], fCentreA, fExtentsA);

        float fCentreB, fExtentsB;
        xTri.GetCentreAndHalfExtentAlongAxis(axAxes[u], fCentreB, fExtentsB);

        float fMinkowskiSumMin = fCentreA - fCentreB - fExtentsA - fExtentsB;
        float fMinkowskiSumMax = fCentreA - fCentreB + fExtentsA + fExtentsB;
        if (0.0f < fMinkowskiSumMin || 0.0f > fMinkowskiSumMax) {
            return false;
        }

        afSeparationDistance[u] = Asura_Maths::Min(fMinkowskiSumMax, -fMinkowskiSumMin);
    }

    uBestAxis = 13;
    float fMinimumDistance = 1.0e30f;
    for (unsigned int u = 0; u < 13; u++) {
        if (axAxes[u].MagnitudeSquared() < 0.001f) {
            continue;
        }
        float f = afSeparationDistance[u];
        if (f >= 0.0f && f < fMinimumDistance) {
            uBestAxis = u;
            fMinimumDistance = f;
        }
    }

    if (uBestAxis >= 13) {
        return false;
    }

    fPenetration = fMinimumDistance;
    xAxis = axAxes[uBestAxis];
    return !(xAxis * xTriNormal < 0.0f);
}

// Sphere vs box: penetration depth and the world-space axis to separate them along.
bool Asura_Physics_CCD::DoesOBBIntersectSphere(const Asura_OBB &xOBB, const Asura_AVector3 &xSphereCentre,
                                               const float fRadius, float &fPenetration, Asura_AVector3 &xAxis)
{
    Asura_AVector3 xSphereCentreInOBBSpace = xSphereCentre - xOBB.GetCentre();

    xSphereCentreInOBBSpace = xOBB.GetOrientation().ApplyTranspose(xSphereCentreInOBBSpace);

    const float fSX = xSphereCentreInOBBSpace.GetX();
    const float fSY = xSphereCentreInOBBSpace.GetY();
    const float fSZ = xSphereCentreInOBBSpace.GetZ();

    // The nearest point of the box to the sphere's centre.
    float fPX = Asura_Maths::ClampToRange(fSX, -xOBB.GetHalfExtents().GetX(), xOBB.GetHalfExtents().GetX());
    float fPY = Asura_Maths::ClampToRange(fSY, -xOBB.GetHalfExtents().GetY(), xOBB.GetHalfExtents().GetY());
    float fPZ = Asura_Maths::ClampToRange(fSZ, -xOBB.GetHalfExtents().GetZ(), xOBB.GetHalfExtents().GetZ());

    Asura_AVector3 xDisp(fPX - fSX, fPY - fSY, fPZ - fSZ);

    float fDistanceSquared = xDisp * xDisp;
    if (fDistanceSquared > fRadius * fRadius) {
        return false;
    }

    if (fDistanceSquared > 0.0f) {
        xAxis = xDisp;
        float fDistance = xAxis.NormaliseReturningMagnitude();
        fPenetration = fRadius - fDistance;
        xAxis = xAxis * xOBB.GetOrientation();
        return true;
    }

    // Centre inside the box: separate along the nearest face's axis.
    float fX = xOBB.GetHalfExtents().GetX() - Asura_Maths::Abs(fSX);
    float fY = xOBB.GetHalfExtents().GetY() - Asura_Maths::Abs(fSY);
    float fZ = xOBB.GetHalfExtents().GetZ() - Asura_Maths::Abs(fSZ);
    if (fX < fY) {
        if (fX < fZ) {
            fPenetration = fX;
            xAxis = Asura_AVector3(-Asura_Maths::Sign(fSX), 0.0f, 0.0f);
        } else {
            fPenetration = fZ;
            xAxis = Asura_AVector3(0.0f, 0.0f, -Asura_Maths::Sign(fSZ));
        }
    } else if (fY < fZ) {
        fPenetration = fY;
        xAxis = Asura_AVector3(0.0f, -Asura_Maths::Sign(fSY), 0.0f);
    } else {
        fPenetration = fZ;
        xAxis = Asura_AVector3(0.0f, 0.0f, -Asura_Maths::Sign(fSZ));
    }
    fPenetration += fRadius;
    xAxis = xAxis * xOBB.GetOrientation();
    return true;
}

#pragma dont_inline on
// Contact points of a rigid body touching a triangle along an axis, as for two rigid bodies.
unsigned int Asura_Physics_CCD::FindContactPoints_OBBTri(Asura_AVector3 *pxContactPointsForOBB,
                                                         Asura_AVector3 *pxContactPointsForTri,
                                                         const Asura_Physics_RigidBodyInstance *pxInstance,
                                                         const Asura_Physics_Tri &xTri, const Asura_AVector3 &xAxis)
{
    Asura_AVector3 axSupportPointsForA[4];
    Asura_AVector3 axSupportPointsForB[4];

    unsigned int uNumberOfSupportPointsForA = pxInstance->GetSupportFeature(axSupportPointsForA, xAxis);
    unsigned int uNumberOfSupportPointsForB = xTri.GetSupportFeature(axSupportPointsForB, -xAxis);

    switch (uNumberOfSupportPointsForA) {
    default:
        return 0;
    case 1:
        pxContactPointsForOBB[0] = axSupportPointsForA[0];
        switch (uNumberOfSupportPointsForB) {
        default:
            return 0;
        case 1:
            pxContactPointsForTri[0] = axSupportPointsForB[0];
            return 1;
        case 2:
            ProjectVertexOntoEdge(axSupportPointsForA[0], axSupportPointsForB, pxContactPointsForTri[0]);
            return 1;
        case 3:
            ProjectVertexOntoFace(axSupportPointsForA[0], axSupportPointsForB, pxContactPointsForTri[0]);
            return 1;
        }
    case 2:
        switch (uNumberOfSupportPointsForB) {
        default:
            return 0;
        case 1:
            pxContactPointsForTri[0] = axSupportPointsForB[0];
            ProjectVertexOntoEdge(axSupportPointsForB[0], axSupportPointsForA, pxContactPointsForOBB[0]);
            return 1;
        case 2:
            ProjectEdgeOntoEdge(axSupportPointsForA, axSupportPointsForB, pxContactPointsForOBB[0], pxContactPointsForTri[0]);
            return 1;
        case 3:
            return ProjectEdgeOntoFace(axSupportPointsForA, axSupportPointsForB, pxContactPointsForOBB, pxContactPointsForTri, 3);
        }
    case 4:
        switch (uNumberOfSupportPointsForB) {
        default:
            return 0;
        case 1:
            pxContactPointsForTri[0] = axSupportPointsForB[0];
            ProjectVertexOntoFace(axSupportPointsForB[0], axSupportPointsForA, pxContactPointsForOBB[0]);
            return 1;
        case 2:
            return ProjectEdgeOntoFace(axSupportPointsForB, axSupportPointsForA, pxContactPointsForTri, pxContactPointsForOBB, 4);
        case 3:
            return ProjectFaceOntoFace(axSupportPointsForA, axSupportPointsForB, pxContactPointsForOBB, pxContactPointsForTri, 4,
                                       3);
        }
    }
}
#pragma dont_inline reset

// One of the environment's triangles, by face ID.
Asura_Physics_Tri::Asura_Physics_Tri(const unsigned int uFaceID)
{
    m_xV[0] = Asura_Physics_Environment::GetFaceVertex(uFaceID, 0);
    m_xV[1] = Asura_Physics_Environment::GetFaceVertex(uFaceID, 1);
    m_xV[2] = Asura_Physics_Environment::GetFaceVertex(uFaceID, 2);
}

// Triangle feature furthest along a direction: the whole face (3) when the direction is close to the normal, an edge
// (2) when it's close to perpendicular to one, else the vertex furthest along it (1).
unsigned int Asura_Physics_Tri::GetSupportFeature(Asura_AVector3 *pxSupportPoints, const Asura_AVector3 &xAxis) const
{
    Asura_AVector3 xNormal;
    GetUnnormalisedNormal(xNormal);
    xNormal.Normalise();

    float fDot = xNormal * xAxis;
    if (Asura_Maths::Abs(fDot) > 0.9999f) {
        pxSupportPoints[0] = m_xV[0];
        pxSupportPoints[1] = m_xV[1];
        pxSupportPoints[2] = m_xV[2];
        return 3;
    }

    unsigned int uVertB = 2;
    for (unsigned int uVertA = 0; uVertA < 3; uVertB = uVertA++) {
        Asura_AVector3 xEdge = m_xV[uVertA] - m_xV[uVertB];
        if (Asura_Maths::Abs(xEdge * xAxis) < 0.0026f) {
            pxSupportPoints[0] = m_xV[uVertB];
            pxSupportPoints[1] = m_xV[uVertA];
            return 2;
        }
    }

    unsigned int uVertex = 0;
    float fMinDot = m_xV[0] * xAxis;
    for (unsigned int u = 1; u < 3; u++) {
        float fDot = m_xV[u] * xAxis;
        if (fDot < fMinDot) {
            fMinDot = fDot;
            uVertex = u;
        }
    }
    pxSupportPoints[0] = m_xV[uVertex];
    return 1;
}

// Spheres standing in for a rigid body. Sphere-stack proxy: a stack along its box's longest axis. Sphere proxy: the
// enclosing sphere. Otherwise one sphere of half the smallest half extent.
Asura_Physics_SphereGroup::Asura_Physics_SphereGroup(const Asura_Physics_RigidBodyInstance &xInstance)
{
    Asura_AVector3 xCentre = xInstance.GetCentreOfMass();

    if (xInstance.GetCollisionProxy() == Asura_Physics_RigidBodyInstance::COLLISION_PROXY_SPHERESTACK) {
        Asura_AVector3 xAxis;
        xInstance.GetDefinition()->GetSphereStackInfo(xAxis, m_fRadius);

        float fHalfHeight = xAxis.NormaliseReturningMagnitude();
        xAxis = xAxis * xInstance.GetOrientation();

        m_uNumberOfSpheres = (int)(fHalfHeight / m_fRadius) + 1;
        m_uNumberOfSpheres = Asura_Maths::ClampToRange(m_uNumberOfSpheres, uASURA_MIN_NUMBER_OF_SPHERES_IN_SPHEREGROUP, uASURA_MAX_NUMBER_OF_SPHERES_IN_SPHEREGROUP);

        Asura_AVector3 xBottomOffset = xAxis * (fHalfHeight - m_fRadius);
        Asura_AVector3 xSphereCentre = xCentre + xBottomOffset;
        float fSphereOffset = (2.0f * (fHalfHeight - m_fRadius)) / (float)(m_uNumberOfSpheres - 1);
        Asura_AVector3 xSphereOffset = xAxis * fSphereOffset;
        for (unsigned int u = 0; u < m_uNumberOfSpheres; u++) {
            m_axSphereCentres[u] = xSphereCentre;
            xSphereCentre -= xSphereOffset;
        }
    } else if (xInstance.GetCollisionProxy() == Asura_Physics_RigidBodyInstance::COLLISION_PROXY_SPHERE) {
        m_fRadius = xInstance.GetDefinition()->GetMaximumRadius();
        m_uNumberOfSpheres = 1;
        m_axSphereCentres[0] = xCentre;
    } else {
        m_fRadius = 0.5f * xInstance.GetDefinition()->GetMinimumRadius();
        m_uNumberOfSpheres = 1;
        m_axSphereCentres[0] = xCentre;
    }
}

// Spheres standing in for a box: a stack along its longest axis, or the one sphere enclosing it.
Asura_Physics_SphereGroup::Asura_Physics_SphereGroup(const Asura_OBB &xOBB, bool bSphereStack)
{
    Asura_AVector3 xCentre = xOBB.GetCentre();

    if (bSphereStack) {
        Asura_AVector3 xAxis;
        xOBB.GetPrimaryAxisAndItsRadius(xAxis, m_fRadius);
        float fHalfHeight = xAxis.NormaliseReturningMagnitude();

        m_uNumberOfSpheres = (int)(fHalfHeight / m_fRadius) + 1;
        m_uNumberOfSpheres = Asura_Maths::ClampToRange(m_uNumberOfSpheres, uASURA_MIN_NUMBER_OF_SPHERES_IN_SPHEREGROUP, uASURA_MAX_NUMBER_OF_SPHERES_IN_SPHEREGROUP);

        Asura_AVector3 xBottomOffset = xAxis * (fHalfHeight - m_fRadius);
        Asura_AVector3 xSphereCentre = xCentre + xBottomOffset;
        float fSphereOffset = (2.0f * (fHalfHeight - m_fRadius)) / (float)(m_uNumberOfSpheres - 1);
        Asura_AVector3 xSphereOffset = xAxis * fSphereOffset;
        for (unsigned int u = 0; u < m_uNumberOfSpheres; u++) {
            m_axSphereCentres[u] = xSphereCentre;
            xSphereCentre -= xSphereOffset;
        }
    } else {
        m_fRadius = xOBB.GetMaximumHalfExtent();
        m_uNumberOfSpheres = 1;
        m_axSphereCentres[0] = xCentre;
    }
}

unsigned int Asura_Physics_SphereGroup::GetNumberOfSpheres() const
{
    return m_uNumberOfSpheres;
}

const Asura_AVector3 *Asura_Physics_SphereGroup::GetSphereCentres() const
{
    return m_axSphereCentres;
}

float Asura_Physics_SphereGroup::GetSphereRadius() const
{
    return m_fRadius;
}

// Sweeps the spheres along a direction through the cached environment. Each face (pushed out by the sphere radius) is
// ray tested from every sphere centre, then every edge swept against every sphere. Returns how far the spheres can
// move, with the normal and face of the nearest collision (face -1 for an edge).
float Asura_Physics_SphereGroup::SweptSpheresVsEnvironment(const Asura_AVector3 &xDirection, const float fDistance,
                                                           const Asura_Physics_EnvironmentCache &xEnvCache,
                                                           Asura_AVector3 &xLastCollisionNormal,
                                                           unsigned int &uLastCollisionFaceID, bool &bHitEdge)
{
    bHitEdge = false;

    float fEpsilon = (m_uNumberOfSpheres == 1) ? 0.001f : 0.0f;
    float fMaxAllowed = fDistance;

    for (const Asura_Physics_EnvironmentCache_Face *pxFace = xEnvCache.GetFaceList(); pxFace; pxFace = pxFace->m_pxNext) {
        const Asura_AVector3 &xV0 = Asura_Physics_Environment::GetFaceVertex(pxFace->m_uFaceID, 0);
        const Asura_AVector3 &xV1 = Asura_Physics_Environment::GetFaceVertex(pxFace->m_uFaceID, 1);
        const Asura_AVector3 &xV2 = Asura_Physics_Environment::GetFaceVertex(pxFace->m_uFaceID, 2);
        Asura_AVector3 xPV0 = xV0;
        Asura_AVector3 xPV1 = xV1;
        Asura_AVector3 xPV2 = xV2;

        Asura_AVector3 xNormal = (xPV1 - xPV0) ^ (xPV2 - xPV0);
        xNormal.Normalise();

        float fDot = -xNormal * xDirection;

        xPV0 = xPV0 + xNormal * GetSphereRadius();
        xPV1 = xPV1 + xNormal * GetSphereRadius();
        xPV2 = xPV2 + xNormal * GetSphereRadius();

        if (fDot <= 0.0f) {
            continue;
        }

        for (unsigned int v = 0; v < m_uNumberOfSpheres; v++) {
            bool bFacingTowards;
            float fHitDistance;
            if (Asura_Physics_System::RayIntersectsTri(m_axSphereCentres[v], xDirection, xPV0, xPV1, xPV2, bFacingTowards,
                                                       fHitDistance, fEpsilon)) {
                if (fHitDistance >= 0.0f && bFacingTowards) {
                    fHitDistance = Asura_Maths::Max(0.0f, fHitDistance);
                    if (fHitDistance <= fMaxAllowed) {
                        fMaxAllowed = fHitDistance;
                        uLastCollisionFaceID = pxFace->m_uFaceID;
                        xLastCollisionNormal = xNormal;
                    }
                } else if (fHitDistance > -m_fRadius) {
                    fMaxAllowed = 0.0f;
                    uLastCollisionFaceID = pxFace->m_uFaceID;
                    xLastCollisionNormal = xNormal;
                    return fMaxAllowed;
                }
            }
        }
    }

    for (Asura_Physics_EnvironmentCache_Edge *pxEdge = xEnvCache.GetEdgeList(); pxEdge; pxEdge = pxEdge->m_pxNext) {
        const Asura_AVector3 &xEdgeVertex0 = Asura_Physics_Environment::GetVertex(pxEdge->m_uEdgeVertex0ID);
        const Asura_AVector3 &xEdgeVertex1 = Asura_Physics_Environment::GetVertex(pxEdge->m_uEdgeVertex1ID);
        for (unsigned int v = 0; v < m_uNumberOfSpheres; v++) {
            const Asura_AVector3 &xSphereCentre = m_axSphereCentres[v];
            float fAllowedSphereMovement;
            Asura_AVector3 xCollisionPoint;
            Asura_AVector3 xSphereDirection = xDirection * fMaxAllowed;
            if (Asura_Physics_System::SweptSphereVsEdge(m_fRadius, xSphereCentre, xSphereDirection, xEdgeVertex0,
                                                        xEdgeVertex1, xCollisionPoint, fAllowedSphereMovement)) {
                float fSuggestedMaxAllowed = fAllowedSphereMovement * fMaxAllowed;
                if (fSuggestedMaxAllowed < fMaxAllowed) {
                    fMaxAllowed = fSuggestedMaxAllowed;
                    xLastCollisionNormal = xSphereCentre + xSphereDirection * fMaxAllowed - xCollisionPoint;
                    xLastCollisionNormal.Normalise();
                    uLastCollisionFaceID = 0xffffffff;
                    bHitEdge = true;
                }
            }
        }
    }

    if (fMaxAllowed != fDistance) {
        fMaxAllowed = Asura_Maths::Max(0.0f, fMaxAllowed - 0.005f);
    }

    return fMaxAllowed;
}

// Same sweep, recording the collisions: the nearest face, or for an edge every cached face sharing it (up to the given
// number), each with its normal, flags and face ID. Returns how far the spheres can move.
float Asura_Physics_SphereGroup::SweptSpheresVsEnvironment(const Asura_AVector3 &xDirection, const float fDistance,
                                                           const Asura_Physics_EnvironmentCache &xEnvCache,
                                                           Asura_Physics_CollisionData *pxCollisionData,
                                                           unsigned int &uNumberOfCollisions,
                                                           unsigned int uMaxNumberOfCollisionsToRecord)
{
    float fMaxAllowed = fDistance;

    for (const Asura_Physics_EnvironmentCache_Face *pxFace = xEnvCache.GetFaceList(); pxFace; pxFace = pxFace->m_pxNext) {
        const Asura_AVector3 &xV0 = Asura_Physics_Environment::GetFaceVertex(pxFace->m_uFaceID, 0);
        const Asura_AVector3 &xV1 = Asura_Physics_Environment::GetFaceVertex(pxFace->m_uFaceID, 1);
        const Asura_AVector3 &xV2 = Asura_Physics_Environment::GetFaceVertex(pxFace->m_uFaceID, 2);
        Asura_AVector3 xPV0 = xV0;
        Asura_AVector3 xPV1 = xV1;
        Asura_AVector3 xPV2 = xV2;

        Asura_AVector3 xNormal = (xPV1 - xPV0) ^ (xPV2 - xPV0);
        xNormal.Normalise();

        float fDot = -xNormal * xDirection;

        xPV0 = xPV0 + xNormal * GetSphereRadius();
        xPV1 = xPV1 + xNormal * GetSphereRadius();
        xPV2 = xPV2 + xNormal * GetSphereRadius();

        if (fDot <= 0.0f) {
            continue;
        }

        for (unsigned int v = 0; v < m_uNumberOfSpheres; v++) {
            bool bFacingTowards;
            float fHitDistance;
            if (Asura_Physics_System::RayIntersectsTri(m_axSphereCentres[v], xDirection, xPV0, xPV1, xPV2, bFacingTowards,
                                                       fHitDistance, 0.0f)) {
                if (fHitDistance >= 0.0f && bFacingTowards) {
                    fHitDistance = Asura_Maths::Max(0.0f, fHitDistance);
                    if (fHitDistance <= fMaxAllowed) {
                        fMaxAllowed = fHitDistance;
                        pxCollisionData[0].m_bIsEdge = false;
                        pxCollisionData[0].m_uPolyFlags = Asura_Physics_Environment::GetFaceFlags(pxFace->m_uFaceID);
                        pxCollisionData[0].m_uPolyID = pxFace->m_uFaceID;
                        pxCollisionData[0].m_xNormal = xNormal;
                        uNumberOfCollisions = 1;
                    }
                } else if (fHitDistance > -m_fRadius) {
                    fMaxAllowed = 0.0f;
                    pxCollisionData[0].m_bIsEdge = false;
                    pxCollisionData[0].m_uPolyFlags = Asura_Physics_Environment::GetFaceFlags(pxFace->m_uFaceID);
                    pxCollisionData[0].m_uPolyID = pxFace->m_uFaceID;
                    pxCollisionData[0].m_xNormal = xNormal;
                    uNumberOfCollisions = 1;
                    return fMaxAllowed;
                }
            }
        }
    }    for (Asura_Physics_EnvironmentCache_Edge *pxEdge = xEnvCache.GetEdgeList(); pxEdge; pxEdge = pxEdge->m_pxNext) {
        const Asura_AVector3 &xEdgeVertex0 = Asura_Physics_Environment::GetVertex(pxEdge->m_uEdgeVertex0ID);
        const Asura_AVector3 &xEdgeVertex1 = Asura_Physics_Environment::GetVertex(pxEdge->m_uEdgeVertex1ID);
        for (unsigned int v = 0; v < m_uNumberOfSpheres; v++) {
            const Asura_AVector3 &xSphereCentre = m_axSphereCentres[v];
            float fAllowedSphereMovement;
            Asura_AVector3 xCollisionPoint;
            Asura_AVector3 xSphereDirection = xDirection * fMaxAllowed;
            if (Asura_Physics_System::SweptSphereVsEdge(m_fRadius, xSphereCentre, xSphereDirection, xEdgeVertex0,
                                                        xEdgeVertex1, xCollisionPoint, fAllowedSphereMovement)) {
                float fSuggestedMaxAllowed = fAllowedSphereMovement * fMaxAllowed;
                if (fSuggestedMaxAllowed < fMaxAllowed) {
                    fMaxAllowed = fSuggestedMaxAllowed;
                    Asura_AVector3 xNormal = xSphereCentre + xSphereDirection * fMaxAllowed - xCollisionPoint;
                    xNormal.Normalise();

                    // Record every cached face that shares the edge.
                    uNumberOfCollisions = 0;
                    for (const Asura_Physics_EnvironmentCache_Face *pxFace = xEnvCache.GetFaceList(); pxFace;
                         pxFace = pxFace->m_pxNext) {
                        unsigned int uSharedVertices = 0;
                        for (unsigned int uVertex = 0; uVertex < 3; uVertex++) {
                            const Asura_AVector3 &xFaceVertex =
                                Asura_Physics_Environment::GetFaceVertex(pxFace->m_uFaceID, uVertex);
                            if (xEdgeVertex0.ApproximatelyEquals(xFaceVertex, 1.0e-6f)) {
                                uSharedVertices++;
                            } else if (xEdgeVertex1.ApproximatelyEquals(xFaceVertex, 1.0e-6f)) {
                                uSharedVertices++;
                            }
                        }
                        if (uSharedVertices == 2 && uNumberOfCollisions < uMaxNumberOfCollisionsToRecord) {
                            pxCollisionData[uNumberOfCollisions].m_bIsEdge = true;
                            pxCollisionData[uNumberOfCollisions].m_uPolyFlags =
                                Asura_Physics_Environment::GetFaceFlags(pxFace->m_uFaceID);
                            pxCollisionData[uNumberOfCollisions].m_uPolyID = pxFace->m_uFaceID;
                            pxCollisionData[uNumberOfCollisions].m_xNormal = xNormal;
                            uNumberOfCollisions++;
                        }
                    }

                    if (!uNumberOfCollisions) {
                        pxCollisionData[0].m_uPolyFlags = 0;
                        pxCollisionData[0].m_uPolyID = 0xffffffff;
                        pxCollisionData[0].m_xNormal = xNormal;
                        pxCollisionData[0].m_bIsEdge = true;
                        uNumberOfCollisions = 1;
                    }
                }
            }
        }
    }

    if (fMaxAllowed != fDistance) {
        fMaxAllowed = Asura_Maths::Max(0.0f, fMaxAllowed - 0.005f);
    }

    return fMaxAllowed;
}

// Point of triangle ABC nearest P, from P's Voronoi region: a vertex, an edge or the face.
void Asura_Physics_CCD::FindClosestPointOnTriangle(const Asura_AVector3 &xP, const Asura_AVector3 &xA,
                                                   const Asura_AVector3 &xB, const Asura_AVector3 &xC,
                                                   Asura_AVector3 &xClosestPoint)
{
    // In the region of vertex A?
    Asura_AVector3 xAB = xB - xA;
    Asura_AVector3 xAC = xC - xA;
    Asura_AVector3 xAP = xP - xA;

    float fD1 = xAB * xAP;
    float fD2 = xAC * xAP;
    if (fD1 <= 0.0f && fD2 <= 0.0f) {
        xClosestPoint = xA;
        return;
    }

    // In the region of vertex B?
    Asura_AVector3 xBP = xP - xB;
    float fD3 = xAB * xBP;
    float fD4 = xAC * xBP;
    if (fD3 >= 0.0f && fD4 <= fD3) {
        xClosestPoint = xB;
        return;
    }

    // In the region of edge AB?
    float fVC = fD1 * fD4 - fD3 * fD2;
    if (fVC <= 0.0f && fD1 >= 0.0f && fD3 <= 0.0f) {
        float fV = fD1 / (fD1 - fD3);
        xClosestPoint = xA + xAB * fV;
        return;
    }

    // In the region of vertex C?
    Asura_AVector3 xCP = xP - xC;
    float fD5 = xAB * xCP;
    float fD6 = xAC * xCP;
    if (fD6 >= 0.0f && fD5 <= fD6) {
        xClosestPoint = xC;
        return;
    }

    // In the region of edge AC?
    float fVB = fD5 * fD2 - fD1 * fD6;
    if (fVB <= 0.0f && fD2 >= 0.0f && fD6 <= 0.0f) {
        float fW = fD2 / (fD2 - fD6);
        xClosestPoint = xA + xAC * fW;
        return;
    }

    // In the region of edge BC?
    float fVA = fD3 * fD6 - fD5 * fD4;
    if (fVA <= 0.0f && (fD4 - fD3) >= 0.0f && (fD5 - fD6) >= 0.0f) {
        float fW = (fD4 - fD3) / ((fD4 - fD3) + (fD5 - fD6));
        xClosestPoint = xB + (xC - xB) * fW;
        return;
    }

    // Inside the face.
    float fDenom = 1.0f / (fVA + fVB + fVC);
    float fV = fVB * fDenom;
    float fW = fVC * fDenom;
    xClosestPoint = xA + xAB * fV + xAC * fW;
}
