#ifndef ASURA_PHYSICS_SPHEREGROUP_H
#define ASURA_PHYSICS_SPHEREGROUP_H

// Up to four spheres standing in for a box, swept through the environment.
#include "Asura_AVector3.h"

class Asura_OBB;
class Asura_Physics_EnvironmentCache;
class Asura_Physics_RigidBodyInstance;

// Collision recorded by a sweep: normal, flags + ID of the face hit, edge or not.
class Asura_Physics_CollisionData {
public:
    Asura_AVector3 m_xNormal;                              // +0
    unsigned int m_uPolyFlags;                             // +12
    unsigned int m_uPolyID;                                // +16
    bool m_bIsEdge;                                        // +20
};
typedef char AsuraPhysicsCollisionDataSize[sizeof(Asura_Physics_CollisionData) == 24 ? 1 : -1];

// Spheres fitted to a box (one, or a stack along the longest axis): radius, centres, and the group's sweep along a
// direction through the environment cache.
class Asura_Physics_SphereGroup {
public:
    Asura_Physics_SphereGroup(const Asura_Physics_RigidBodyInstance &xInstance);
    Asura_Physics_SphereGroup(const Asura_OBB &xOBB, bool bSphereStack);
    unsigned int GetNumberOfSpheres() const;
    const Asura_AVector3 *GetSphereCentres() const;
    float GetSphereRadius() const;
    float SweptSpheresVsEnvironment(const Asura_AVector3 &xDirection, const float fDistance,
                                    const Asura_Physics_EnvironmentCache &xEnvCache, Asura_AVector3 &xLastCollisionNormal,
                                    unsigned int &uLastCollisionFaceID, bool &bHitEdge);
    float SweptSpheresVsEnvironment(const Asura_AVector3 &xDirection, const float fDistance,
                                    const Asura_Physics_EnvironmentCache &xEnvCache,
                                    Asura_Physics_CollisionData *pxCollisionData, unsigned int &uNumberOfCollisions,
                                    unsigned int uMaxNumberOfCollisionsToRecord);

    unsigned int m_uNumberOfSpheres;                       // +0
    float m_fRadius;                                       // +4
    Asura_AVector3 m_axSphereCentres[4];                   // +8
};
typedef char AsuraPhysicsSphereGroupSize[sizeof(Asura_Physics_SphereGroup) == 56 ? 1 : -1];

#endif
