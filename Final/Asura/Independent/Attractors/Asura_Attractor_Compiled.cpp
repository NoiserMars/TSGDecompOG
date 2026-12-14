// Compiled attractor (capsule between two nodes, with a radius). Point tests, pos relative to the axis, the axis
// itself, and a bounding-box overlap test.
#include "Asura_Chunk_Attractors.h"
#include "Asura_MemoryManagement_System.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

inline float ClampAttractorDistance(float value, const float &minimum, const float &maximum)
{
    if (value < minimum) return minimum;
    if (value > maximum) return maximum;
    return value;
}

// True when the point is inside the capsule. fEndAdjustment may stretch the ends; a positive fRadiusOverride
// replaces the attractor's radius.
bool Asura_Attractor_Compiled::Contains(const Asura_Vector_3 &xPos,
    float fEndAdjustment, float fRadiusOverride) const
{
    const Asura_Vector_3 &start = m_axNodes[0].m_xPosition;
    Asura_Vector_3 xAxis = m_axNodes[1].m_xPosition - start;
    float fAxisLength = xAxis.Normalise();
    Asura_Vector_3 xNode1ToPos = xPos - start;
    float fAxisDistance = PSVECDotProduct((const Vec *)&xNode1ToPos, (const Vec *)&xAxis);
    if (fAxisDistance < -fEndAdjustment || fAxisDistance > fAxisLength + fEndAdjustment)
        return false;
    float fRadius = fRadiusOverride > 0.0f ? fRadiusOverride : m_fRadius;
    float fRadiusSquared = fRadius * fRadius;
    Asura_Vector_3 xClosestPointOnAxis = start + xAxis * fAxisDistance;
    Asura_Vector_3 xPerpendicularDir = xPos - xClosestPointOnAxis;
    if (PSVECSquareMag((const Vec *)&xPerpendicularDir) > fRadiusSquared) return false;
    return true;
}

// Projects a point onto the axis and fills in whichever results are requested: distance along the axis (optionally
// clamped to the ends), closest point, distance from the axis, direction away from it.
void Asura_Attractor_Compiled::GetRelativePosition(const Asura_Vector_3 &xPos,
    float fEndAdjustment, float *pfDistanceAlongAxis, Asura_Vector_3 *pxClosestPointOnAxis,
    float *pfDistanceFromAxis, Asura_Vector_3 *pxVectorFromAxis, bool bClampClosestPosToEnds) const
{
    const Asura_Vector_3 &start = m_axNodes[0].m_xPosition;
    Asura_Vector_3 axis = m_axNodes[1].m_xPosition - start;
    float axisLength = axis.Normalise();
    Asura_Vector_3 nodeToPosition = xPos - start;
    float axisDistance = PSVECDotProduct((const Vec *)&nodeToPosition, (const Vec *)&axis);
    float distance = bClampClosestPosToEnds ? ClampAttractorDistance(axisDistance, -fEndAdjustment,
                                                        axisLength + fEndAdjustment) : axisDistance;
    Asura_Vector_3 closest = start + axis * distance;
    Asura_Vector_3 perpendicular = xPos - closest;
    if (pfDistanceAlongAxis) *pfDistanceAlongAxis = distance;
    if (pxClosestPointOnAxis) *pxClosestPointOnAxis = closest;
    if (pfDistanceFromAxis) *pfDistanceFromAxis = PSVECMag((const Vec *)&perpendicular);
    if (pxVectorFromAxis) *pxVectorFromAxis = perpendicular;
}

// The length of the axis between the two nodes.
float Asura_Attractor_Compiled::GetAxisLength() const
{
    Asura_Vector_3 xAxis = m_axNodes[1].m_xPosition - m_axNodes[0].m_xPosition;
    return PSVECMag((const Vec *)&xAxis);
}

// The unit direction from the first node to the second.
void Asura_Attractor_Compiled::GetAxisDirection(Asura_Vector_3 &xDirection) const
{
    xDirection = m_axNodes[1].m_xPosition - m_axNodes[0].m_xPosition;
    xDirection.Normalise();
}

// Grows a bounding box to include a point.
inline void IncludeAttractorPoint(Asura_Bounding_Box &box, const Asura_Vector_3 &point)
{
    if (point.x > box.m_fElement[1]) box.m_fElement[1] = point.x;
    if (point.y > box.m_fElement[3]) box.m_fElement[3] = point.y;
    if (point.z > box.m_fElement[5]) box.m_fElement[5] = point.z;
    if (point.x < box.m_fElement[0]) box.m_fElement[0] = point.x;
    if (point.y < box.m_fElement[2]) box.m_fElement[2] = point.y;
    if (point.z < box.m_fElement[4]) box.m_fElement[4] = point.z;
}
// True when the capsule's bounding box overlaps the given box.
bool Asura_Attractor_Compiled::CouldIntersect(const Asura_Bounding_Box &box) const
{
    Asura_Bounding_Box xAttractorBB;
    xAttractorBB.m_fElement[0] = 1.0e30f;
    xAttractorBB.m_fElement[2] = 1.0e30f;
    xAttractorBB.m_fElement[4] = 1.0e30f;
    xAttractorBB.m_fElement[1] = -1.0e30f;
    xAttractorBB.m_fElement[3] = -1.0e30f;
    xAttractorBB.m_fElement[5] = -1.0e30f;
    IncludeAttractorPoint(xAttractorBB, m_axNodes[0].m_xPosition);
    IncludeAttractorPoint(xAttractorBB, m_axNodes[1].m_xPosition);
    xAttractorBB.m_fElement[0] -= m_fRadius;
    xAttractorBB.m_fElement[2] -= m_fRadius;
    xAttractorBB.m_fElement[4] -= m_fRadius;
    xAttractorBB.m_fElement[1] += m_fRadius;
    xAttractorBB.m_fElement[3] += m_fRadius;
    xAttractorBB.m_fElement[5] += m_fRadius;
    if (xAttractorBB.m_fElement[1] >= box.m_fElement[0] && xAttractorBB.m_fElement[0] <= box.m_fElement[1]
        && xAttractorBB.m_fElement[3] >= box.m_fElement[2] && xAttractorBB.m_fElement[2] <= box.m_fElement[3]
        && xAttractorBB.m_fElement[5] >= box.m_fElement[4] && xAttractorBB.m_fElement[4] <= box.m_fElement[5])
        return true;
    return false;
}
