#ifndef ASURA_DYNAMICS_SYSTEM_H
#define ASURA_DYNAMICS_SYSTEM_H

// Pools of dynamic, static, pusher and externally controlled objects; collision polygons gathered per move; gravity;
// the particle mover.
#include "Asura_Vector_3.h"
#include "Asura_Bounding_Box.h"

class Asura_Collision_Poly;
class Asura_Dynamic_Object;
class Asura_Dynamic_DynamicObject;
class Asura_Dynamic_StaticObject;
class Asura_Dynamic_PusherObject;
class Asura_Dynamic_ExternalControlObject;
class Asura_Physics_EnvironmentCache;
template <class T> class Asura_TrackingHandlePool;

//-----------------------------------------------------------------------------
// Purpose: Static dynamics service.
//-----------------------------------------------------------------------------
// Four object pools, collision polygons gathered from the environment cache, dynamic bounding box, gravity, and the
// state of the object being updated.
class Asura_Dynamics_System {
public:
    static void Initialise();
    static void Shutdown();
    static void Reset();
private:
    static void OutputCacheContentsToCollisionPolys(Asura_Physics_EnvironmentCache &xCache, bool bWithFlags);
public:
    static bool MoveParticle(Asura_Vector_3 &xPosition, Asura_Vector_3 &xVelocity, float fElasticity);
    static float GetGravity() { return s_fGravity; }
    static void ResetCollisionPolyList();
    static void FindLandscapePolygonsInObjectsPath();
    static void FindPusherObjectPolygonsInObjectsPath(const Asura_Dynamic_Object *pxDynamic);
private:
    static void ResetDynamicsBlocks(bool bShutdown);

private:
    static int s_aiNumberOfObjects[4];
    static Asura_TrackingHandlePool<Asura_Dynamic_DynamicObject> s_xBlocksDynamic;
    static Asura_TrackingHandlePool<Asura_Dynamic_StaticObject> s_xBlocksStatic;
    static Asura_TrackingHandlePool<Asura_Dynamic_PusherObject> s_xBlocksPusher;
    static Asura_TrackingHandlePool<Asura_Dynamic_ExternalControlObject> s_xBlocksExternalControl;
    static Asura_Vector_3 s_xDirectionOfTravel;
    static Asura_Vector_3 s_xOngoingCollisionNormal;
    static Asura_Collision_Poly *s_pxCollisionPolysArray;
    static Asura_Collision_Poly *s_pxCollisionPolysPtr;
    static int s_iNumberOfCollisionPolys;
    static int s_iFirstLandscapeCollisionPoly;
    static int s_iNumberOfLandscapeCollisionPolys;
    static Asura_Collision_Poly *s_pxInterferencePolygons;
    static Asura_Bounding_Box DynamicBoundingBox;
    static float s_fGravity;
    static Asura_Vector_3 s_xParticlesLastObstacleNormal;
    static Asura_Dynamic_Object *s_pxCurrentlyUpdatingObject;
};

#endif
