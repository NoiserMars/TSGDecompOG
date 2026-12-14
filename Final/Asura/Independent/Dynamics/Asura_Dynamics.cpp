// Dynamics system: pools of dynamic, static, pusher and externally controlled objects; collision polygons gathered
// from the environment for each move; the particle mover that bounces a point off them.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Dynamics_System.h"
#include "Asura_Dynamic_Object.h"
#include "Asura_TrackingHandlePool.h"
#include "Asura_Collision_Poly.h"
#include "Asura_Collision_Box.h"
#include "Asura_AABB_Tree.h"
#include "Asura_Physics_EnvironmentCache.h"
#include "Asura_Physics_Zone.h"
#include "Asura_AVector3.h"
#include "Asura_Maths.h"
#include "Asura_Timers.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

int Asura_Dynamics_System::s_aiNumberOfObjects[4];
Asura_TrackingHandlePool<Asura_Dynamic_DynamicObject> Asura_Dynamics_System::s_xBlocksDynamic(64);
Asura_TrackingHandlePool<Asura_Dynamic_StaticObject> Asura_Dynamics_System::s_xBlocksStatic(64);
Asura_TrackingHandlePool<Asura_Dynamic_PusherObject> Asura_Dynamics_System::s_xBlocksPusher(4);
Asura_TrackingHandlePool<Asura_Dynamic_ExternalControlObject> Asura_Dynamics_System::s_xBlocksExternalControl(64);
Asura_Vector_3 Asura_Dynamics_System::s_xDirectionOfTravel;
Asura_Vector_3 Asura_Dynamics_System::s_xOngoingCollisionNormal;
Asura_Collision_Poly *Asura_Dynamics_System::s_pxCollisionPolysArray;
Asura_Collision_Poly *Asura_Dynamics_System::s_pxCollisionPolysPtr;
int Asura_Dynamics_System::s_iNumberOfCollisionPolys;
int Asura_Dynamics_System::s_iFirstLandscapeCollisionPoly;
int Asura_Dynamics_System::s_iNumberOfLandscapeCollisionPolys;
Asura_Collision_Poly *Asura_Dynamics_System::s_pxInterferencePolygons;
Asura_Bounding_Box Asura_Dynamics_System::DynamicBoundingBox;
float Asura_Dynamics_System::s_fGravity;
Asura_Vector_3 Asura_Dynamics_System::s_xParticlesLastObstacleNormal;
Asura_Dynamic_Object *Asura_Dynamics_System::s_pxCurrentlyUpdatingObject;

#pragma force_active on
static Asura_Dynamic_ExternalControlObject *g_apxExternalControlList[32];
static Asura_AABB_Tree *g_pxStaticObjAABBTree;
static Asura_Bounding_Box g_xPusherBoundingBox;
#pragma force_active reset

// Pusher test's collision box. Neither the helper nor its caller is in the release build; the box is.
#pragma dont_inline on
static void PusherCollisionBox()
{
    static Asura_Collision_Box xCollisionBox(g_xPusherBoundingBox);
}
#pragma dont_inline reset

void Asura_Dynamics_System::FindPusherObjectPolygonsInObjectsPath(const Asura_Dynamic_Object *pxDynamic)
{
    PusherCollisionBox();
}

#pragma force_active on
static Asura_Vector_3 g_xCallbackVelocity;
#pragma force_active reset

template <class T> inline Asura_TrackingHandlePool_Node<T>::~Asura_TrackingHandlePool_Node()
{
    delete[] m_pxElementPool;
    delete m_pxHandleList;
    delete m_pxNextNode;
}
template Asura_TrackingHandlePool_Node<Asura_Dynamic_DynamicObject>::~Asura_TrackingHandlePool_Node();
template Asura_TrackingHandlePool_Node<Asura_Dynamic_StaticObject>::~Asura_TrackingHandlePool_Node();
template Asura_TrackingHandlePool_Node<Asura_Dynamic_PusherObject>::~Asura_TrackingHandlePool_Node();
template Asura_TrackingHandlePool_Node<Asura_Dynamic_ExternalControlObject>::~Asura_TrackingHandlePool_Node();

// Empties the four object pools and their counts. On shutdown and reset the static objects' tree goes too.
void Asura_Dynamics_System::ResetDynamicsBlocks(bool bShutdown)
{
    s_xBlocksDynamic.Reset();
    s_xBlocksStatic.Reset();
    s_xBlocksPusher.Reset();
    s_xBlocksExternalControl.Reset();
    s_aiNumberOfObjects[0] = 0;
    s_aiNumberOfObjects[1] = 0;
    s_aiNumberOfObjects[2] = 0;
    s_aiNumberOfObjects[3] = 0;
    if (bShutdown) {
        delete g_pxStaticObjAABBTree;
        g_pxStaticObjAABBTree = 0;
    }
}

void Asura_Dynamics_System::Initialise()
{
    s_fGravity = 10.0f;
    s_pxCollisionPolysArray = new Asura_Collision_Poly[2000];
    s_pxInterferencePolygons = new Asura_Collision_Poly[1000];
    ResetDynamicsBlocks(false);
}

void Asura_Dynamics_System::Shutdown()
{
    delete[] s_pxInterferencePolygons;
    delete[] s_pxCollisionPolysArray;
    ResetDynamicsBlocks(true);
}

void Asura_Dynamics_System::Reset()
{
    ResetDynamicsBlocks(true);
}

// One polygon per face in the cache (two for a two-sided face, the second facing the other way), up to the array's
// 2000.
void Asura_Dynamics_System::OutputCacheContentsToCollisionPolys(Asura_Physics_EnvironmentCache &xCache, bool bWithFlags)
{
    for (Asura_Physics_EnvironmentCache_Face *pxFace = xCache.GetFaceList(); pxFace; pxFace = pxFace->m_pxNext) {
        unsigned int uFlags;
        for (int i = 0; i < 3; i++) {
            Asura_AVector3 xVertex = Asura_Physics_Environment::GetFaceVertex(pxFace->m_uFaceID, i);
            Asura_Vector_3 &xDest = s_pxCollisionPolysPtr->Vertex[i];
            xDest.x = xVertex.GetX();
            xDest.y = xVertex.GetY();
            xDest.z = xVertex.GetZ();
        }
        s_pxCollisionPolysPtr->Normal = (s_pxCollisionPolysPtr->Vertex[1] - s_pxCollisionPolysPtr->Vertex[0]) ^
                                        (s_pxCollisionPolysPtr->Vertex[2] - s_pxCollisionPolysPtr->Vertex[0]);
        s_pxCollisionPolysPtr->Normal.Normalise();
        uFlags = Asura_Physics_Environment::GetFaceFlags(pxFace->m_uFaceID);

        s_pxCollisionPolysPtr++;
        s_iNumberOfCollisionPolys++;
        if (s_iNumberOfCollisionPolys == 2000) {
            return;
        }

        if (uFlags & 1) {
            *s_pxCollisionPolysPtr = s_pxCollisionPolysPtr[-1];
            s_pxCollisionPolysPtr->Normal = -s_pxCollisionPolysPtr->Normal;
            s_pxCollisionPolysPtr++;
            s_iNumberOfCollisionPolys++;
            if (s_iNumberOfCollisionPolys == 2000) {
                return;
            }
        }
    }
}

// Starts an empty polygon list.
inline void Asura_Dynamics_System::ResetCollisionPolyList()
{
    s_pxCollisionPolysPtr = s_pxCollisionPolysArray;
    s_iNumberOfCollisionPolys = 0;
    s_iNumberOfLandscapeCollisionPolys = 0;
}

// Adds the environment's faces inside the dynamic bounding box, skipping the moving object's ignored polygons.
inline void Asura_Dynamics_System::FindLandscapePolygonsInObjectsPath()
{
    unsigned short usFlags = 4;
    s_iFirstLandscapeCollisionPoly = s_iNumberOfCollisionPolys;
    if (s_pxCurrentlyUpdatingObject) {
        usFlags = s_pxCurrentlyUpdatingObject->GetIgnorePolyFlags();
    }
    Asura_Physics_EnvironmentCache xCache;
    xCache.SetFlagsOfPolysToIgnore(usFlags);
    xCache.SetFacesOnly(true);
    xCache.Update(DynamicBoundingBox, 0.0f);
    OutputCacheContentsToCollisionPolys(xCache, false);
    s_iNumberOfLandscapeCollisionPolys = s_iNumberOfCollisionPolys - s_iFirstLandscapeCollisionPoly;
}

// Moves a particle by its vel over the frame, bouncing it (with the elasticity) off the first environment polygon in
// its way; a second move continues along the polygon. True if it hit something.
bool Asura_Dynamics_System::MoveParticle(Asura_Vector_3 &xPosition, Asura_Vector_3 &xVelocity, float fElasticity)
{
    bool bCollisionOccurred = false;
    Asura_Vector_3 xDisplacement = xVelocity * Asura_Timers::GetGameTimeSlice();

    for (int iMoves = 0; iMoves < 2; iMoves++) {
        DynamicBoundingBox.Reset();
        DynamicBoundingBox.Set(xPosition);
        Asura_Vector_3 xEnd = xPosition + xDisplacement;
        DynamicBoundingBox.Set(xEnd);

        ResetCollisionPolyList();
        FindLandscapePolygonsInObjectsPath();

        float fLeastDistance = 1.0f;
        for (int i = 0; i < s_iNumberOfCollisionPolys; i++) {
            const Asura_Collision_Poly *pxVertices = &s_pxCollisionPolysArray[i];
            bool facingTowards;
            float fLambda = Asura_Maths::RayIntersectsTri(xPosition, xDisplacement, pxVertices->Vertex[0],
                                                          pxVertices->Vertex[1], pxVertices->Vertex[2], facingTowards);
            if (fLambda >= 0.0f && fLambda < fLeastDistance && facingTowards) {
                fLeastDistance = fLambda;
                s_xParticlesLastObstacleNormal = s_pxCollisionPolysArray[i].Normal;
            }
        }

        if (fLeastDistance < 1.0f) {
            float fMagOfPerpImp = (1.0f + fElasticity) * (s_xParticlesLastObstacleNormal * xVelocity);
            xVelocity -= s_xParticlesLastObstacleNormal * fMagOfPerpImp;
            fLeastDistance -= 0.01f;
            bCollisionOccurred = true;
        }
        if (fLeastDistance > 0.0f) {
            xPosition += xDisplacement * fLeastDistance;
        }
        if (fLeastDistance > 0.9f) {
            return bCollisionOccurred;
        }
        float fL = s_xParticlesLastObstacleNormal * xDisplacement;
        xDisplacement -= s_xParticlesLastObstacleNormal * fL * 1.01f;
    }
    return bCollisionOccurred;
}
