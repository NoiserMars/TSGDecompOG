// Movement query: sweeps a box (or a sphere stack) along a displacement through the environment cache and the
// broadphase's rigid bodies, up to ten slide iterations. Each pass moves as far as the earliest impact allows, then
// slides the remaining direction along the last collision normal.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Physics_MovementQuery.h"
#include "Asura_AVector3.h"
#include "Asura_AMatrix3x3.h"
#include "Asura_Vector_3.h"
#include "Asura_Bounding_Box.h"
#include "Asura_Maths.h"
#include "Asura_OBB.h"
#include "Asura_Physics_EnvironmentCache.h"
#include "Asura_Physics_CollisionMesh.h"
#include "Asura_Physics_CCD.h"
#include "Asura_Physics_SphereGroup.h"
#include "Asura_Physics_Broadphase.h"
#include "Asura_Physics_RigidBody.h"
#include "Asura_Physics_RigidBodyDefinition.h"
#include "Asura_Physics_Zone.h"
#include "Asura_Material.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// All members from the arguments except the handle to ignore, which starts at -1 (none).
Asura_Physics_MovementQuery::Asura_Physics_MovementQuery(const Asura_AVector3 &xStartPosition,
                                                         const Asura_AVector3 &xDisplacement, const Asura_OBB &xOBB,
                                                         ASURA_PMQ_COLLISION_PROXY eCollisionProxy,
                                                         unsigned short usFlagsToIgnore, bool bStopAtFirstCollision,
                                                         bool bCollideWithStaticObjects,
                                                         bool bCollideWithExternalControlObjects,
                                                         bool bCollideWithActorObjects, bool bCollideWithEnvironment,
                                                         bool bCollideWithDynamicObjects, unsigned int uCollisionGroups,
                                                         unsigned int uCollisionGroupsToCollideWith)
    : m_xStartPosition(xStartPosition), m_xDisplacement(xDisplacement), m_xOBB(xOBB), m_eCollisionProxy(eCollisionProxy),
      m_iHandleToIgnore(-1), m_usFlagsToIgnore(usFlagsToIgnore), m_bStopAtFirstCollision(bStopAtFirstCollision),
      m_bCollideWithStaticObjects(bCollideWithStaticObjects),
      m_bCollideWithExternalControlObjects(bCollideWithExternalControlObjects),
      m_bCollideWithActorObjects(bCollideWithActorObjects), m_bCollideWithEnvironment(bCollideWithEnvironment),
      m_bCollideWithDynamicObjects(bCollideWithDynamicObjects), m_uCollisionGroups(uCollisionGroups),
      m_uCollisionGroupsToCollideWith(uCollisionGroupsToCollideWith)
{
}

void Asura_Physics_MovementQuery::SetStartPosition(const Asura_AVector3 &xStartPosition)
{
    m_xStartPosition = xStartPosition;
}

const Asura_AVector3 &Asura_Physics_MovementQuery::GetStartPosition() const
{
    return m_xStartPosition;
}

const Asura_OBB &Asura_Physics_MovementQuery::GetOBB() const
{
    return m_xOBB;
}

void Asura_Physics_MovementQuery::SetDisplacement(const Asura_AVector3 &xDisplacement)
{
    m_xDisplacement = xDisplacement;
}

const Asura_AVector3 &Asura_Physics_MovementQuery::GetDisplacement() const
{
    return m_xDisplacement;
}

bool Asura_Physics_MovementQuery::GetStopAtFirstCollision() const
{
    return m_bStopAtFirstCollision;
}

unsigned short Asura_Physics_MovementQuery::GetFlagsToIgnore() const
{
    return m_usFlagsToIgnore;
}

void Asura_Physics_MovementQuery::SetHandleToIgnore(int iHandleToIgnore)
{
    m_iHandleToIgnore = iHandleToIgnore;
}

int Asura_Physics_MovementQuery::GetHandleToIgnore() const
{
    return m_iHandleToIgnore;
}

bool Asura_Physics_MovementQuery::GetCollideWithStaticObjects() const
{
    return m_bCollideWithStaticObjects;
}

bool Asura_Physics_MovementQuery::GetCollideWithExternalControlObjects() const
{
    return m_bCollideWithExternalControlObjects;
}

bool Asura_Physics_MovementQuery::GetCollideWithActorObjects() const
{
    return m_bCollideWithActorObjects;
}

bool Asura_Physics_MovementQuery::GetCollideWithEnvironment() const
{
    return m_bCollideWithEnvironment;
}

bool Asura_Physics_MovementQuery::GetCollideWithDynamicObjects() const
{
    return m_bCollideWithDynamicObjects;
}

unsigned int Asura_Physics_MovementQuery::GetCollisionGroups() const
{
    return m_uCollisionGroups;
}

unsigned int Asura_Physics_MovementQuery::GetCollisionGroupsToCollideWIth() const
{
    return m_uCollisionGroupsToCollideWith;
}

// The box's largest half extent.
inline float Asura_OBB::GetMaximumHalfExtent() const
{
    float fMaxRadius = m_xHalfExtents.GetX();
    fMaxRadius = Asura_Maths::Max(fMaxRadius, m_xHalfExtents.GetY());
    fMaxRadius = Asura_Maths::Max(fMaxRadius, m_xHalfExtents.GetZ());
    return fMaxRadius;
}

// Rotates and then translates each of the triangle's vertices.
inline void Asura_Physics_Tri::Transform(const Asura_AMatrix3x3 &xOri, const Asura_AVector3 &xPos)
{
    for (unsigned int u = 0; u < 3; u++) {
        m_xV[u] = m_xV[u] * xOri + xPos;
    }
}

Asura_Physics_MovementQuery_Results::Asura_Physics_MovementQuery_Results(const Asura_Physics_MovementQuery &xInput)
{
    Asura_AVector3 xDirection = xInput.GetDisplacement();
    float fDistanceLeftToTravel = xDirection.NormaliseReturningMagnitude();

    Asura_Physics_EnvironmentCache xEnvironmentCache;
    xEnvironmentCache.SetFlagsOfPolysToIgnore(xInput.GetFlagsToIgnore());

    m_xEndPosition = xInput.GetStartPosition();
    m_xAllowedDisplacement.Zero();
    m_xLastCollisionNormal.Zero();

    unsigned int uIterations = 0;

    bool bEnvironmentCollisions = xInput.GetCollideWithEnvironment();
    bool bObjectCollisions = xInput.GetCollideWithStaticObjects() || xInput.GetCollideWithExternalControlObjects() ||
                             xInput.GetCollideWithActorObjects() || xInput.GetCollideWithDynamicObjects();

    while (fDistanceLeftToTravel > 0.0f) {
        if (++uIterations > 10)
            break;

        unsigned int uLastCollisionFaceID = 0xffffffff;
        unsigned int uLastCollisionFaceFlags = 0;
        bool bPenetrating = false;
        Asura_AVector3 xVelocity = xDirection * fDistanceLeftToTravel;

        Asura_Bounding_Box xBoundingBox;
        xBoundingBox.Reset();
        xBoundingBox.Set(Asura_Vector_3(m_xEndPosition));
        xBoundingBox.Set(Asura_Vector_3(m_xEndPosition + xVelocity));
        xBoundingBox.Grow(xInput.GetOBB().GetMaximumHalfExtent());

        float fDistanceAllowed = fDistanceLeftToTravel;

        if (bEnvironmentCollisions) {
            xEnvironmentCache.Update(xBoundingBox, 0.0f);

            switch (xInput.GetCollisionProxy()) {
            case Asura_Physics_MovementQuery::ASURA_PMQCP_OBB:
            default: {
                float fTimeToImpact = 1.0f;

                if (xEnvironmentCache.GetFaceList()) {
                    for (Asura_Physics_EnvironmentCache_Face *pxFace = xEnvironmentCache.GetFaceList(); pxFace;
                         pxFace = pxFace->m_pxNext) {
                        Asura_Physics_Tri xTri(pxFace->m_uFaceID);
                        Asura_OBB xMovementOBB(xInput.GetOBB());
                        xMovementOBB.SetCentre(m_xEndPosition + xInput.GetOBB().GetCentre());

                        Asura_AVector3 xNormal;
                        bool bHitEdge;

                        float fHitTime = Asura_Physics_CCD::FindTimeOfIntersection_SweptOBBVsTri(
                            xMovementOBB, xVelocity, xTri, xNormal, pxFace->m_uLastSeparationPlane, bHitEdge,
                            true);

                        if (fHitTime < -0.1f)
                            return;

                        if (fHitTime < fTimeToImpact) {
                            fTimeToImpact = fHitTime;
                            uLastCollisionFaceID = pxFace->m_uFaceID;
                            m_xLastCollisionNormal = xNormal;
                        }

                        if (fTimeToImpact == 0.0f)
                            break;
                    }
                }

                if (fTimeToImpact < 1.0f) {
                    fDistanceAllowed =
                        Asura_Maths::Max(fTimeToImpact * fDistanceLeftToTravel - 0.005f, 0.0f);
                } else {
                    fDistanceAllowed = fDistanceLeftToTravel;
                }
                break;
            }

            case Asura_Physics_MovementQuery::ASURA_PMQCP_SPHERE:
            case Asura_Physics_MovementQuery::ASURA_PMQCP_SPHERESTACK: {
                Asura_OBB xMovementOBB(xInput.GetOBB());
                xMovementOBB.SetCentre(m_xEndPosition + xInput.GetOBB().GetCentre());

                bool bSphereStack =
                    xInput.GetCollisionProxy() == Asura_Physics_MovementQuery::ASURA_PMQCP_SPHERESTACK;
                Asura_Physics_SphereGroup xSphereStack(xMovementOBB, bSphereStack);
                bool bHitEdge;

                fDistanceAllowed = xSphereStack.SweptSpheresVsEnvironment(
                    xDirection, fDistanceLeftToTravel, xEnvironmentCache, m_xLastCollisionNormal,
                    uLastCollisionFaceID, bHitEdge);
                break;
            }
            }
        }

        if (bObjectCollisions && fDistanceAllowed > 0.0f) {
            Asura_Physics_Broadphase_Query xBroadphaseQuery;
            xBroadphaseQuery.MakeQuery(xBoundingBox, xInput.GetCollideWithStaticObjects(),
                                       xInput.GetCollideWithExternalControlObjects(),
                                       xInput.GetCollideWithActorObjects(),
                                       xInput.GetCollideWithDynamicObjects());

            Asura_OBB xMovementOBB(xInput.GetOBB());
            xMovementOBB.SetCentre(m_xEndPosition + xInput.GetOBB().GetCentre());

            Asura_AVector3 xRelativeVelocity(xVelocity);

            float fTimeToImpact = 1.0f;

            for (const Asura_Physics_Broadphase_Entry *pxEntry = xBroadphaseQuery.GetFirstEntry(); pxEntry;
                 pxEntry = pxEntry->GetNextEntry()) {
                Asura_Physics_RigidBodyInstance *pxObstacle = pxEntry->GetInstance();

                if (!(xInput.GetCollisionGroupsToCollideWIth() & pxObstacle->GetCollisionGroups()))
                    continue;
                if (!(xInput.GetCollisionGroups() & pxObstacle->GetCollisionGroupsToCollideWith()))
                    continue;
                if (pxObstacle->GetHandle() == xInput.GetHandleToIgnore())
                    continue;

                switch (pxObstacle->GetCollisionProxy()) {
                case Asura_Physics_RigidBodyInstance::COLLISION_PROXY_OBB:
                default: {
                    Asura_OBB xObstacleOBB(pxObstacle->GetHalfExtents(), pxObstacle->GetCentreOfMass(),
                                           pxObstacle->GetOrientation());

                    if (Asura_Physics_CCD::FindTimeOfIntersection_SweptOBBVsOBB(
                            xMovementOBB, xObstacleOBB, xRelativeVelocity, fTimeToImpact, m_xLastCollisionNormal,
                            false)) {
                        uLastCollisionFaceID = 0xffffffff;
                        m_xLastCollisionNormal.Normalise();
                    }
                    break;
                }

                case Asura_Physics_RigidBodyInstance::COLLISION_PROXY_POLYGONAL: {
                    if (pxObstacle->GetDefinition()) {
                        Asura_CollisionMesh *pxMesh = pxObstacle->GetDefinition()->GetCollisionMesh();

                        if (pxMesh) {
                            unsigned short usFlagsOfHitPoly = 0;
                            Asura_Physics_CollisionMesh_Iterator xTriIterator(pxMesh);
                            Asura_Physics_Tri xTri;

                            for (xTriIterator.AccessFirstTri(); xTriIterator.GetCurrentTri(xTri);
                                 xTriIterator.AccessNextTri()) {
                                xTri.Transform(pxObstacle->GetOrientation(),
                                               pxObstacle->GetRenderingPosition());

                                unsigned int uFirstPlane = 0;
                                Asura_AVector3 xAxisUsed;
                                bool bHitEdge;

                                float fHitTime = Asura_Physics_CCD::FindTimeOfIntersection_SweptOBBVsTri(
                                    xMovementOBB, xRelativeVelocity, xTri, xAxisUsed, uFirstPlane, bHitEdge,
                                    true);

                                if (fHitTime <= 0.0f) {
                                    fTimeToImpact = -1.0f;
                                    bPenetrating = true;
                                    break;
                                }

                                if (fHitTime < fTimeToImpact ||
                                    (fHitTime == fTimeToImpact &&
                                     xAxisUsed * xVelocity < m_xLastCollisionNormal * xVelocity)) {
                                    fTimeToImpact = fHitTime;
                                    m_xLastCollisionNormal = xAxisUsed;
                                    usFlagsOfHitPoly = xTriIterator.GetFlagsOfCurrentTri();
                                }
                            }

                            uLastCollisionFaceFlags = usFlagsOfHitPoly;
                        }
                    }
                    break;
                }
                }
            }

            if (fTimeToImpact < 0.0f) {
                fDistanceAllowed = 0.0f;
            } else if (fTimeToImpact < 1.0f) {
                fDistanceAllowed = Asura_Maths::Max(fTimeToImpact * fDistanceAllowed - 0.005f, 0.0f);
            }
        }

        if (bPenetrating)
            break;

        if (fDistanceAllowed > 0.0f) {
            Asura_AVector3 xAllowedDisplacement = xDirection * fDistanceAllowed;
            m_xEndPosition += xAllowedDisplacement;
            m_xAllowedDisplacement += xAllowedDisplacement;
            fDistanceLeftToTravel -= fDistanceAllowed;
        }

        if (xInput.GetStopAtFirstCollision())
            break;

        if (fDistanceLeftToTravel < 0.0001f)
            break;

        float fLastCollisionNormalY = m_xLastCollisionNormal.GetY();

        if (uLastCollisionFaceID != 0xffffffff)
            uLastCollisionFaceFlags = Asura_Physics_Environment::GetFaceFlags(uLastCollisionFaceID);

        if (fLastCollisionNormalY < -0.70710677f || (uLastCollisionFaceFlags & 0x10)) {
            if (xInput.GetDisplacement().GetX() == 0.0f && xInput.GetDisplacement().GetZ() == 0.0f)
                break;
        }

        if (fLastCollisionNormalY < 0.70710677f && fLastCollisionNormalY > -0.70710677f) {
            if (uLastCollisionFaceFlags & 0x10) {
                xDirection.SetY(-30.0f);
                xDirection.Normalise();
            }
        }

        float fDot = -xDirection * m_xLastCollisionNormal;
        if (fDot > 0.0f)
            xDirection += m_xLastCollisionNormal * fDot * 1.01f;

        float fMagnitude = xDirection.NormaliseReturningMagnitude();
        if (fMagnitude < 0.1f)
            break;
    }
}
