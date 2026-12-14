#ifndef ASURA_PHYSICS_H
#define ASURA_PHYSICS_H

#include "Asura_AVector3.h"

class Asura_OBB;
class Asura_Vector_3;
class Asura_Matrix_3x3;
class Asura_Collision_Object;
class Asura_Bounding_Box;

//-----------------------------------------------------------------------------
// Purpose: Physics system (static service).
//-----------------------------------------------------------------------------
// Start-up, fixed-step update, gravity, broadphase of static bodies, placement tests, swept-sphere helpers.
class Asura_Physics_System {
public:
    static void Initialise();
    static void Reset();
    static void Shutdown();
    static void Update();
    static void UpdateThread();
    static float GetTimeSlice() { return s_fPhysicsTime; }
    static float GetPreviousTimeSlice() { return s_fPreviousPhysicsTime; }
    static float GetTimeCorrectionScale() { return s_fTimeCorrectionScale; }
    static bool IsFirstUpdateThisFrame() { return s_bFirstUpdateThisFrame; }
    static unsigned int GetPhysicsUpdateCount() { return s_uPhysicsUpdateCount; }
    static float GetGravityScalar();
    static void NotifyOfChangeToStaticObjects() { s_bStaticObjectsChanged = true; }
    static void UpdateBroadphaseIfStaticObjectsHaveChanged();
    static void SetGravityDirection(const Asura_AVector3 &xGravityDirection) { s_xGravityDirection = xGravityDirection; }
    static const Asura_AVector3 &GetGravityDirection();
    static bool DoesOBBIntersectDynamicObjects(const Asura_OBB &xOBB, int iHandleToIgnore);
    static bool CanPlaceObjectAt(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xOrientation,
                                 const Asura_Collision_Object &xObject, const unsigned short usFlagsOfPolysToIgnore,
                                 const int iHandleOfObjectToIgnore, const unsigned short usFlagsOfPolysToTestFor,
                                 bool bConsiderStaticObjects, bool bConsiderDynamicObjects);
    static bool CanPlaceObjectAt(const Asura_Vector_3 &xPosition, const Asura_Collision_Object &xObject,
                                 const unsigned short usFlagsOfPolysToIgnore, const int iHandleOfObjectToIgnore,
                                 const unsigned short usFlagsOfPolysToTestFor, bool bConsiderStaticObjects,
                                 bool bConsiderDynamicObjects);
    static bool CanPlaceSphereStackAt(const Asura_Bounding_Box &xBB, const Asura_Vector_3 &xPosition,
                                      const unsigned short usFlagsOfPolysToIgnore, const float fAllowedPenetration,
                                      const int iHandleOfObjectToIgnore, bool bConsiderStaticObjects,
                                      bool bConsiderDynamicObjects, const Asura_Matrix_3x3 *pxOrientation);
    static bool RayIntersectsTri(const Asura_AVector3 &alpha, const Asura_AVector3 &beta,
                                 const Asura_AVector3 &v0, const Asura_AVector3 &v1,
                                 const Asura_AVector3 &v2, bool &facingToward, float &distance,
                                 float fTolerance);
    static bool SmallestVectorBetweenTwoLines(const Asura_AVector3 &a1, const Asura_AVector3 &a2,
                                              const Asura_AVector3 &b1, const Asura_AVector3 &b2,
                                              float &out_along_a, float &out_along_b);
    static bool SweptSphereVsEdge(const float fSphereRadius, const Asura_AVector3 &xSphereStart,
                                  const Asura_AVector3 &xSphereDir, const Asura_AVector3 &xLineStart,
                                  const Asura_AVector3 &xLineEnd, Asura_AVector3 &xCollisionPoint,
                                  float &fAllowedSphereMovement);

    static float s_fPhysicsTime;
private:
    static float s_fPreviousPhysicsTime;
    static float s_fTimeCorrectionScale;
    static unsigned int s_uPhysicsUpdateCount;
    static bool s_bFirstUpdateThisFrame;
public:
    static bool s_bStaticObjectsChanged;
private:
    static Asura_AVector3 s_xGravityDirection;

private:
    static bool SweptSphereVsPoint(const float fSphereRadius, const Asura_AVector3 &xSphereStart,
                                   const Asura_AVector3 &xSphereDir, const Asura_AVector3 &xPoint,
                                   Asura_AVector3 &xCollisionPoint, float &fAllowedSphereMovement);
    static bool SweptSphereVsLineSegment(const float fSphereRadius, const Asura_AVector3 &xSphereStart,
                                         const Asura_AVector3 &xSphereDir, const Asura_AVector3 &xLineStart,
                                         const Asura_AVector3 &xLineEnd, Asura_AVector3 &xCollisionPoint,
                                         float &fAllowedSphereMovement);
};

#endif
