#ifndef ASURA_PHYSICS_CCD_H
#define ASURA_PHYSICS_CCD_H

// Continuous collision detection: swept-box tests called by the movement query.
#include "Asura_AVector3.h"
#include "Asura_Physics_CollisionMesh.h"

class Asura_OBB;
class Asura_Physics_RigidBodyInstance;

// Static tests of a box swept along a velocity against another box or a triangle: whether and when they meet, and
// the collision normal.
class Asura_Physics_CCD {
public:
    static unsigned int FindContactPointsFromSupportFeatures(Asura_AVector3 *pxContactPointsForA,
                                                             Asura_AVector3 *pxContactPointsForB,
                                                             const Asura_Physics_RigidBodyInstance *pxInstanceA,
                                                             const Asura_Physics_RigidBodyInstance *pxInstanceB,
                                                             const Asura_AVector3 &xAxis);
    static bool FindPenetration_OBBVsOBB(const Asura_OBB &xObjectA, const Asura_OBB &xObjectB, float &fPenetration,
                                         Asura_AVector3 &xAxis);
    static bool FindTimeOfIntersection_SweptOBBVsOBB(const Asura_OBB &xObjectA, const Asura_OBB &xObjectB,
                                                     const Asura_AVector3 &xRelativeVelocity, float &fTimeToImpact,
                                                     Asura_AVector3 &xAxisUsed, bool bIgnoreInitialOverlap);
    static float FindTimeOfIntersection_SweptOBBVsTri(const Asura_OBB &xOBB, const Asura_AVector3 &xVelocity,
                                                      const Asura_Physics_Tri &xTri, Asura_AVector3 &xAxisUsed,
                                                      unsigned int &uFirstPlane, bool &bHitEdge, bool bCheckVelocityVsNormal);
    static bool DoesOBBIntersectTri(const Asura_OBB &xOBB, const Asura_Physics_Tri &xTri, float &fPenetration,
                                    Asura_AVector3 &xAxis);
    static bool DoesOBBIntersectSphere(const Asura_OBB &xOBB, const Asura_AVector3 &xSphereCentre, const float fRadius,
                                       float &fPenetration, Asura_AVector3 &xAxis);
    static bool FindPenetration_SphereVsTri(const Asura_Physics_Tri &xTri, const Asura_AVector3 &xSphereCentre,
                                            const float fRadius, float &fPenetration, Asura_AVector3 &xPenetrationAxis,
                                            Asura_AVector3 &xContactPoint);
    static unsigned int FindContactPoints_OBBTri(Asura_AVector3 *pxContactPointsForOBB, Asura_AVector3 *pxContactPointsForTri,
                                                 const Asura_Physics_RigidBodyInstance *pxInstance,
                                                 const Asura_Physics_Tri &xTri, const Asura_AVector3 &xAxis);
    static void FindClosestPointOnTriangle(const Asura_AVector3 &xP, const Asura_AVector3 &xA,
                                           const Asura_AVector3 &xB, const Asura_AVector3 &xC,
                                           Asura_AVector3 &xClosestPoint);
};

#endif
