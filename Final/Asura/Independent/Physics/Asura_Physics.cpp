// Physics system: module start-up / shutdown, the fixed-step update (ragdolls, vehicles, rest frames, force fields,
// broadphase, body movement, islands and their contacts), placement tests, swept-sphere helpers.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Physics.h"
#include "Asura_Physics_Island.h"
#include "Asura_Physics_Pairing.h"
#include "Asura_Physics_RigidBody.h"
#include "Asura_Physics_Vehicle.h"
#include "Asura_Physics_ForceField.h"
#include "Asura_Physics_RestFrame.h"
#include "Asura_Physics_Contact.h"
#include "Asura_Physics_ContactCluster.h"
#include "Asura_Physics_Object.h"
#include "Asura_Physics_Ragdoll_System.h"
#include "Asura_Physics_Zone.h"
#include "Asura_Physics_Broadphase.h"
#include "Asura_Physics_EnvironmentCache.h"
#include "Asura_CommandConsole.h"
#include "Asura_Timers.h"
#include "Asura_OBB.h"
#include "Asura_Physics_SphereGroup.h"
#include "Asura_Maths.h"
#include "Asura_Collision_Object.h"
#include "Asura_AMatrix3x3.h"
#include "Asura_Maths_Scalar.h"
#include "Asura_PlatformSqrt.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

static float g_fTimeLeft;

Asura_Physics_Island *Asura_Physics_Island::s_pxFirstIsland;
Asura_Physics_MemoryPool Asura_Physics_Island::s_xMemory(0x20000);
float Asura_Physics_System::s_fPhysicsTime;
float Asura_Physics_System::s_fPreviousPhysicsTime;
float Asura_Physics_System::s_fTimeCorrectionScale;
unsigned int Asura_Physics_System::s_uPhysicsUpdateCount;
bool Asura_Physics_System::s_bFirstUpdateThisFrame;
bool Asura_Physics_System::s_bStaticObjectsChanged;
Asura_AVector3 Asura_Physics_System::s_xGravityDirection;

// The vehicle list frees its nodes when cleared (the game has no vehicles).
template <> inline void Asura_Hashed_List<Asura_Physics_Vehicle>::Clear()
{
    if (m_ppxHeadOfList) {
        for (unsigned int i = 0; i < m_uHashSize; ++i) {
            Asura_Hashed_Node<Asura_Physics_Vehicle> *node = m_ppxHeadOfList[i];
            while (node) {
                Asura_Hashed_Node<Asura_Physics_Vehicle> *next = node->m_pxNext;
                delete node;
                node = next;
            }
            m_ppxHeadOfList[i] = 0;
        }
    }
}

// The full matrix's rotation, as the physics code keeps it.
inline Asura_AMatrix3x3::Asura_AMatrix3x3(const Asura_Matrix_3x3 &xMatrix)
{
    FromMat3(xMatrix);
}

// Forwards to the zone.
inline bool Asura_Physics_Environment::DoesFaceIntersectOBB(const unsigned int uFaceID,
                                                            const Asura_Collision_Object &xTestObject,
                                                            const Asura_Vector_3 xObjectPosition,
                                                            const Asura_Matrix_3x3 xObjectOrientation)
{
    return s_xZone.DoesFaceIntersectOBB(uFaceID, xTestObject, xObjectPosition, xObjectOrientation);
}

extern Asura_AVector3 g_xRagdollForceEffect;

static bool ConsoleCmd_Physics_WakeAllObjects(bool bHelp);

void Asura_Physics_System::Initialise()
{
    s_xGravityDirection = Asura_AVector3(0.0f, 1.0f, 0.0f);
    Asura_Physics_Environment::Initialise();
    Asura_Physics_Contact::Initialise();
    Asura_Physics_RigidBodyInstance::Initialise();
    Asura_Physics_Pairing::Initialise();
    Asura_Physics_RestFrame::Initialise();
    Asura_Physics_Ragdoll_System::Initialise();
    Asura_CommandConsole::AddCmd(L"Physics.WakeAllObjects", ConsoleCmd_Physics_WakeAllObjects,
                                 Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    g_fTimeLeft = 0.0f;
    s_fPhysicsTime = 0.02f;
    s_fPreviousPhysicsTime = 0.02f;
    s_fTimeCorrectionScale = 1.0f;
    s_uPhysicsUpdateCount = 0;
    s_bStaticObjectsChanged = true;
}

void Asura_Physics_System::Reset()
{
    Asura_Physics_Environment::Reset();
    Asura_Physics_RigidBodyInstance::Reset();
    Asura_Physics_Pairing::Reset();
    Asura_Physics_Ragdoll_System::Reset();
    Asura_Physics_Contact::Reset();
    Asura_Physics_Vehicle::GetVehicleList().Clear();
    Asura_Physics_Object::Reset();
    Asura_Physics_RestFrame::Reset();
    g_fTimeLeft = 0.0f;
    s_fPhysicsTime = 0.02f;
    s_fPreviousPhysicsTime = 0.02f;
    s_fTimeCorrectionScale = 1.0f;
    s_uPhysicsUpdateCount = 0;
    s_bStaticObjectsChanged = true;
    Asura_Physics_Broadphase_System::Reset();
    Asura_Physics_ForceField::ResetAll();
}

void Asura_Physics_System::Shutdown()
{
    Asura_Physics_Environment::Shutdown();
    Asura_Physics_RigidBodyInstance::Shutdown();
    Asura_Physics_Pairing::Shutdown();
    Asura_Physics_Ragdoll_System::Shutdown();
    Asura_Physics_Contact::Shutdown();
    Asura_Physics_RestFrame::Shutdown();
    Asura_Physics_ForceField::ResetAll();
}

float Asura_Physics_System::GetGravityScalar()
{
    return 10.0f;
}

// Adds the frame's game time to the time left and runs the fixed steps it covers.
void Asura_Physics_System::Update()
{
    float fDeltaTime = Asura_Timers::GetGameTimeSlice();
    if (fDeltaTime < 0.00001f)
        return;
    g_fTimeLeft += fDeltaTime;
    s_fPreviousPhysicsTime = s_fPhysicsTime;
    s_fPhysicsTime = 0.02f;
    s_fTimeCorrectionScale = 1.0f;
    UpdateThread();
}

// Runs the fixed physics steps the time left covers (keeps at most four steps' worth).
void Asura_Physics_System::UpdateThread()
{
    float fDeltaTime = s_fPhysicsTime;
    Asura_Physics_EnvironmentCache::s_uNumberOfCacheUpdates = 0;
    while (g_fTimeLeft > 4.0f * fDeltaTime)
        g_fTimeLeft -= fDeltaTime;
    s_bFirstUpdateThisFrame = true;
    const Asura_AVector3 xForceEffectDueToGravity = s_xGravityDirection * (fDeltaTime * (10.0f * fDeltaTime));
    g_xRagdollForceEffect = xForceEffectDueToGravity;
    if (g_fTimeLeft >= fDeltaTime) {
        Asura_Physics_RigidBodyInstance::ResetAllCollisionReports();
        for (Asura_Physics_RigidBodyInstance *pxInstance = Asura_Physics_RigidBodyInstance::GetDynamicList(); pxInstance;
             pxInstance = pxInstance->GetNextInstance())
            pxInstance->ClearCollisionReports();
    }
    while (g_fTimeLeft >= s_fPhysicsTime) {
        s_uPhysicsUpdateCount++;
        g_fTimeLeft -= s_fPhysicsTime;
        Asura_Physics_Ragdoll_System::Update();
        for (Asura_Hashed_List_It<Asura_Physics_Vehicle> xVehicleIterator(&Asura_Physics_Vehicle::GetVehicleList());
             !xVehicleIterator.Done(); xVehicleIterator.Next())
            xVehicleIterator.GetCurrent()->Update();
        Asura_Physics_RestFrame::UpdateAll();
        Asura_Physics_ForceField::UpdateAll();
        Asura_Physics_Broadphase_System::ResetDynamicBroadphase();
        Asura_Physics_Island::ResetAllIslands();
        UpdateBroadphaseIfStaticObjectsHaveChanged();
        for (Asura_Physics_RigidBodyInstance *pxInstance = Asura_Physics_RigidBodyInstance::GetExternallyControlledList();
             pxInstance; pxInstance = pxInstance->GetNextInstance()) {
            pxInstance->ClearObstructionFlags();
            pxInstance->ClearCollisionReports();
            if (!pxInstance->IsMeshDefinitionInvalid() && !pxInstance->m_bIgnore) {
                pxInstance->CheckSleepStatus();
                pxInstance->SetIsland(0);
                if (!pxInstance->m_bIgnoreDynamicObjects)
                    Asura_Physics_Broadphase_System::AddObjectToDynamicBroadphase(pxInstance, false, true);
            }
        }
        for (Asura_Physics_RigidBodyInstance *pxInstance = Asura_Physics_RigidBodyInstance::GetDynamicList(); pxInstance;
             pxInstance = pxInstance->GetNextInstance()) {
            if (!pxInstance->IsMeshDefinitionInvalid() && !pxInstance->IsIgnore()) {
                pxInstance->SetIsland(0);
                if (pxInstance->IsActor()) {
                    if (pxInstance->GetActorMoveAsVehicle()) {
                        if (pxInstance->m_bFeelsGravity)
                            pxInstance->m_xJumpVelocity += pxInstance->GetGravityDirection() *
                                                           (10.0f * fDeltaTime * pxInstance->GetGravityScale());
                        else
                            pxInstance->m_xJumpVelocity.m_fX = pxInstance->m_xJumpVelocity.m_fY =
                                pxInstance->m_xJumpVelocity.m_fZ = 0.0f;
                        pxInstance->MoveActor();
                    } else {
                        if (pxInstance->m_bFeelsGravity)
                            pxInstance->m_xJumpVelocity += pxInstance->GetGravityDirection() *
                                                           (10.0f * fDeltaTime * pxInstance->GetGravityScale());
                        pxInstance->MoveActor();
                    }
                } else {
                    pxInstance->m_bHasAwakePartner = false;
                    if (!pxInstance->IsAsleep()) {
                        if (pxInstance->m_bFeelsGravity) {
                            if (pxInstance->GetUseOwnGravityDirection()) {
                                Asura_AVector3 xLocalGravityForce =
                                    pxInstance->GetOwnGravityDirection() * (fDeltaTime * (10.0f * fDeltaTime));
                                pxInstance->m_xForceEffect += xLocalGravityForce * pxInstance->GetGravityScale();
                            } else {
                                pxInstance->m_xForceEffect += xForceEffectDueToGravity * pxInstance->GetGravityScale();
                            }
                        }
                        pxInstance->MoveBase();
                        pxInstance->m_xForceEffect.m_fX = pxInstance->m_xForceEffect.m_fY =
                            pxInstance->m_xForceEffect.m_fZ = 0.0f;
                    }
                }
            }
        }
        for (Asura_Physics_RigidBodyInstance *pxInstance = Asura_Physics_RigidBodyInstance::GetDynamicList(); pxInstance;
             pxInstance = pxInstance->GetNextInstance()) {
            if (!pxInstance->IsIgnore() && pxInstance->m_bIgnoreDynamicObjects) {
                Asura_Physics_Broadphase_System::AddObjectToStaticBroadphase(pxInstance, true, false);
                if (!pxInstance->m_bIgnoreExternalControlObjects)
                    Asura_Physics_Broadphase_System::AddObjectToDynamicBroadphase(pxInstance, true, false);
                if (!pxInstance->GetIsland()) {
                    Asura_Physics_Island *pxIsland = Asura_Physics_Island::Create();
                    pxIsland->AddObject(pxInstance);
                    pxInstance->SetIsland(pxIsland);
                }
            }
        }
        for (Asura_Physics_RigidBodyInstance *pxInstance = Asura_Physics_RigidBodyInstance::GetDynamicList(); pxInstance;
             pxInstance = pxInstance->GetNextInstance()) {
            if (!pxInstance->IsIgnore() && !pxInstance->m_bIgnoreDynamicObjects) {
                Asura_Physics_Broadphase_System::AddObjectToStaticBroadphase(pxInstance, true, false);
                Asura_Physics_Broadphase_System::AddObjectToDynamicBroadphase(pxInstance, true, true);
                if (!pxInstance->GetIsland()) {
                    Asura_Physics_Island *pxIsland = Asura_Physics_Island::Create();
                    pxIsland->AddObject(pxInstance);
                    pxInstance->SetIsland(pxIsland);
                }
            }
        }
        Asura_Physics_Pairing::RemoveBrokenParings();
        for (Asura_Physics_Island *pxIsland = Asura_Physics_Island::GetFirstIsland(); pxIsland;
             pxIsland = pxIsland->GetNextIsland()) {
            for (unsigned int u = 0; u < 5; u++) {
                for (Asura_Physics_Island_ObjectNode *pxNode = pxIsland->m_pxObjectNode; pxNode;
                     pxNode = pxNode->m_pxNextObjectNode) {
                    Asura_Physics_RigidBodyInstance *pxInstance = pxNode->m_pxObject;
                    if (!pxInstance->IsAsleep())
                        pxInstance->m_xContactClusterList.Reset();
                }
                bool bNoContacts = true;
                Asura_Physics_Island_PairingNode *pxPairingNode = pxIsland->m_pxPairingNode;
                if (pxPairingNode) {
                    while (pxPairingNode) {
                        Asura_Physics_Pairing *pxPairing = pxPairingNode->m_pxPairing;
                        if (pxPairing) {
                            bool bShouldDestroy = pxPairing->Update();
                            if (bShouldDestroy) {
                                Asura_Physics_Pairing::Destroy(pxPairing);
                                pxPairingNode->m_pxPairing = 0;
                            } else {
                                bNoContacts = false;
                            }
                        }
                        pxPairingNode = pxPairingNode->m_pxNextPairingNode;
                    }
                }
                for (Asura_Physics_Island_ObjectNode *pxNode = pxIsland->m_pxObjectNode; pxNode;
                     pxNode = pxNode->m_pxNextObjectNode) {
                    Asura_Physics_RigidBodyInstance *pxInstance = pxNode->m_pxObject;
                    if (pxInstance->IsDynamic() && !pxInstance->IsAsleep()) {
                        pxInstance->TestForNewContacts();
                        if (bNoContacts && pxInstance->HasContacts())
                            bNoContacts = false;
                    }
                }
                if (bNoContacts)
                    break;
            }
            for (Asura_Physics_Island_ObjectNode *pxNode = pxIsland->m_pxObjectNode; pxNode;
                 pxNode = pxNode->m_pxNextObjectNode) {
                Asura_Physics_RigidBodyInstance *pxInstance = pxNode->m_pxObject;
                if (pxInstance->IsDynamic() && !pxInstance->IsActor())
                    pxInstance->CheckSleepStatus();
            }
        }
        s_bFirstUpdateThisFrame = false;
    }
}

const Asura_AVector3 &Asura_Physics_System::GetGravityDirection()
{
    return s_xGravityDirection;
}

// After a static body change, rebuilds the static broadphase from every usable static body.
void Asura_Physics_System::UpdateBroadphaseIfStaticObjectsHaveChanged()
{
    if (s_bStaticObjectsChanged) {
        s_bStaticObjectsChanged = false;
        Asura_Physics_Broadphase_System::ResetStaticBroadphase();
        for (Asura_Physics_RigidBodyInstance *pxInstance = Asura_Physics_RigidBodyInstance::GetStaticList(); pxInstance;
             pxInstance = pxInstance->GetNextInstance()) {
            if (!pxInstance->IsMeshDefinitionInvalid() && !pxInstance->m_bIgnore) {
                pxInstance->SetIsland(0);
                Asura_Physics_Broadphase_System::AddObjectToStaticBroadphase(pxInstance, false, true);
            }
        }
    }
}

bool Asura_Physics_System::DoesOBBIntersectDynamicObjects(const Asura_OBB &xOBB, int iHandleToIgnore)
{
    return Asura_Physics_Broadphase_System::DoesOBBIntersectDynamicObjects(xOBB, iHandleToIgnore);
}

// Does an unrotated object fit at a position? No dynamic or static body (as asked) overlaps its box, and no
// environment face of the tested kinds overlaps it.
bool Asura_Physics_System::CanPlaceObjectAt(const Asura_Vector_3 &xPosition, const Asura_Collision_Object &xObject,
                                            const unsigned short usFlagsOfPolysToIgnore,
                                            const int iHandleOfObjectToIgnore,
                                            const unsigned short usFlagsOfPolysToTestFor, bool bConsiderStaticObjects,
                                            bool bConsiderDynamicObjects)
{
    if (bConsiderDynamicObjects || bConsiderStaticObjects) {
        Asura_OBB xOBB(xObject.GetBoundingBox(), Asura_AVector3(xPosition));
        if (bConsiderDynamicObjects &&
            Asura_Physics_Broadphase_System::DoesOBBIntersectDynamicObjects(xOBB, iHandleOfObjectToIgnore))
            return false;
        if (bConsiderStaticObjects &&
            Asura_Physics_Broadphase_System::DoesOBBIntersectStaticObjects(xOBB, iHandleOfObjectToIgnore))
            return false;
    }
    Asura_Physics_EnvironmentCache xCache;
    Asura_Bounding_Box xBB = xObject.GetBoundingBox();
    xBB.Displace(xPosition);
    xCache.SetFlagsOfPolysToIgnore(usFlagsOfPolysToIgnore);
    xCache.SetFacesOnly(true);
    xCache.Update(xBB, 0.0f);
    if (usFlagsOfPolysToTestFor != 0xFFFF) {
        for (Asura_Physics_EnvironmentCache_Face *pxFace = xCache.GetFaceList(); pxFace; pxFace = pxFace->m_pxNext) {
            if (usFlagsOfPolysToTestFor & Asura_Physics_Environment::GetFaceFlags(pxFace->m_uFaceID))
                if (Asura_Physics_Environment::s_xZone.DoesFaceIntersectAABB(pxFace->m_uFaceID, xBB))
                    return false;
        }
    } else {
        for (Asura_Physics_EnvironmentCache_Face *pxFace = xCache.GetFaceList(); pxFace; pxFace = pxFace->m_pxNext) {
            if (Asura_Physics_Environment::s_xZone.DoesFaceIntersectAABB(pxFace->m_uFaceID, xBB))
                return false;
        }
    }
    return true;
}

// Same for a rotated object, with its oriented box and its own faces.
bool Asura_Physics_System::CanPlaceObjectAt(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xOrientation,
                                            const Asura_Collision_Object &xObject,
                                            const unsigned short usFlagsOfPolysToIgnore,
                                            const int iHandleOfObjectToIgnore,
                                            const unsigned short usFlagsOfPolysToTestFor, bool bConsiderStaticObjects,
                                            bool bConsiderDynamicObjects)
{
    if (bConsiderDynamicObjects || bConsiderStaticObjects) {
        Asura_AMatrix3x3 xOrient;
        xOrient.FromMat3(xOrientation);
        Asura_OBB xOBB(xObject.GetBoundingBox(), Asura_AVector3(xPosition), xOrient);
        if (bConsiderDynamicObjects &&
            Asura_Physics_Broadphase_System::DoesOBBIntersectDynamicObjects(xOBB, iHandleOfObjectToIgnore))
            return false;
        if (bConsiderStaticObjects &&
            Asura_Physics_Broadphase_System::DoesOBBIntersectStaticObjects(xOBB, iHandleOfObjectToIgnore))
            return false;
    }
    Asura_Physics_EnvironmentCache xCache;
    Asura_Vector_3 xMin(1e30f, 1e30f, 1e30f);
    Asura_Vector_3 xMax(-1e30f, -1e30f, -1e30f);
    Asura_Bounding_Box xBB;
    xBB.FromOBB(xObject.GetBoundingBox(), xOrientation, false);
    xBB.Displace(xPosition);
    xCache.SetFlagsOfPolysToIgnore(usFlagsOfPolysToIgnore);
    xCache.SetFacesOnly(true);
    xCache.Update(xBB, 0.0f);
    if (usFlagsOfPolysToTestFor != 0xFFFF) {
        for (Asura_Physics_EnvironmentCache_Face *pxFace = xCache.GetFaceList(); pxFace; pxFace = pxFace->m_pxNext) {
            if (usFlagsOfPolysToTestFor & Asura_Physics_Environment::GetFaceFlags(pxFace->m_uFaceID))
                if (Asura_Physics_Environment::DoesFaceIntersectOBB(pxFace->m_uFaceID, xObject, xPosition,
                                                                           xOrientation))
                    return false;
        }
    } else {
        for (Asura_Physics_EnvironmentCache_Face *pxFace = xCache.GetFaceList(); pxFace; pxFace = pxFace->m_pxNext) {
            if (Asura_Physics_Environment::DoesFaceIntersectOBB(pxFace->m_uFaceID, xObject, xPosition,
                                                                       xOrientation))
                return false;
        }
    }
    return true;
}

// Does a box-shaped stack of spheres fit at a position? No dynamic or static body (as asked) overlaps its box; no
// environment face is closer than allowed to a sphere (for a stack, to the centre along its long axis); no
// environment edge cuts into a sphere by more than allowed.
bool Asura_Physics_System::CanPlaceSphereStackAt(const Asura_Bounding_Box &xBB, const Asura_Vector_3 &xPosition,
                                                 const unsigned short usFlagsOfPolysToIgnore,
                                                 const float fAllowedPenetration, const int iHandleOfObjectToIgnore,
                                                 bool bConsiderStaticObjects, bool bConsiderDynamicObjects,
                                                 const Asura_Matrix_3x3 *pxOrientation)
{
    Asura_AMatrix3x3 xOrientation;
    if (pxOrientation)
        xOrientation.FromMat3(*pxOrientation);
    else
        xOrientation = Asura_Maths::IdentityAMatrix3x3;
    Asura_OBB xOBB(xBB, Asura_AVector3(xPosition), xOrientation);
    if (bConsiderStaticObjects || bConsiderDynamicObjects) {
        if (bConsiderDynamicObjects &&
            Asura_Physics_Broadphase_System::DoesOBBIntersectDynamicObjects(xOBB, iHandleOfObjectToIgnore))
            return false;
        if (bConsiderStaticObjects &&
            Asura_Physics_Broadphase_System::DoesOBBIntersectStaticObjects(xOBB, iHandleOfObjectToIgnore))
            return false;
    }
    Asura_Physics_SphereGroup xSphereStack(xOBB, true);
    const float fRadius = xSphereStack.GetSphereRadius();
    const float fRadiusSquared = fRadius * fRadius;
    const bool bSphereStack = xSphereStack.GetNumberOfSpheres() > 1;
    Asura_AVector3 xPrimaryAxis;
    xPrimaryAxis.Zero();
    float fHalfLength = 0.0f;
    if (bSphereStack) {
        const Asura_AVector3 &xHalfExtents = xOBB.GetHalfExtents();
        fHalfLength = xHalfExtents.GetX();
        const float fHalfExtentY = xHalfExtents.GetY();
        const float fHalfExtentZ = xHalfExtents.GetZ();
        if (fHalfLength > fHalfExtentY) {
            if (fHalfLength > fHalfExtentZ) {
                xPrimaryAxis.SetX(1.0f);
            } else {
                fHalfLength = fHalfExtentZ;
                xPrimaryAxis.SetZ(1.0f);
            }
        } else if (fHalfExtentY > fHalfExtentZ) {
            fHalfLength = fHalfExtentY;
            xPrimaryAxis.SetY(1.0f);
        } else {
            fHalfLength = fHalfExtentZ;
            xPrimaryAxis.SetZ(1.0f);
        }
    }
    Asura_Bounding_Box xDisplacedBox;
    xOBB.CalculateEnclosingAABB(xDisplacedBox);
    Asura_Physics_EnvironmentCache xEnvironmentCache;
    xEnvironmentCache.SetFlagsOfPolysToIgnore(usFlagsOfPolysToIgnore);
    xEnvironmentCache.Update(xDisplacedBox, 0.1f);
    Asura_AVector3 xCentreOfMass = xOBB.GetCentre();
    for (Asura_Physics_EnvironmentCache_Face *pxFace = xEnvironmentCache.GetFaceList(); pxFace; pxFace = pxFace->m_pxNext) {
        const Asura_AVector3 &xVertex0 = Asura_Physics_Environment::GetFaceVertex(pxFace->m_uFaceID, 0);
        const Asura_AVector3 &xVertex1 = Asura_Physics_Environment::GetFaceVertex(pxFace->m_uFaceID, 1);
        const Asura_AVector3 &xVertex2 = Asura_Physics_Environment::GetFaceVertex(pxFace->m_uFaceID, 2);
        Asura_AVector3 xNormal = (xVertex1 - xVertex0) ^ (xVertex2 - xVertex0);
        xNormal.Normalise();
        for (unsigned int u = 0; u < xSphereStack.GetNumberOfSpheres(); u++) {
            bool bFacingTowards;
            float fHitDistance;
            if (RayIntersectsTri(xSphereStack.GetSphereCentres()[u], -xNormal, xVertex0, xVertex1, xVertex2,
                                 bFacingTowards, fHitDistance, 0.0f) &&
                fRadius - Asura_Maths::Abs(fHitDistance) > fAllowedPenetration)
                return false;
        }
        if (bSphereStack) {
            bool bFacingTowards;
            float fHitDistance;
            if (RayIntersectsTri(xCentreOfMass, xPrimaryAxis, xVertex0, xVertex1, xVertex2, bFacingTowards,
                                 fHitDistance, 0.0f) &&
                fHalfLength - Asura_Maths::Abs(fHitDistance) > fAllowedPenetration)
                return false;
        }
    }
    for (Asura_Physics_EnvironmentCache_Edge *pxEdge = xEnvironmentCache.GetEdgeList(); pxEdge; pxEdge = pxEdge->m_pxNext) {
        const Asura_AVector3 &xEdgeVertex0 = Asura_Physics_Environment::GetVertex(pxEdge->m_uEdgeVertex0ID);
        const Asura_AVector3 &xEdgeVertex1 = Asura_Physics_Environment::GetVertex(pxEdge->m_uEdgeVertex1ID);
        for (unsigned int u = 0; u < xSphereStack.GetNumberOfSpheres(); u++) {
            Asura_AVector3 xNearestPoint;
            Asura_AVector3 xSphereCentre = xSphereStack.GetSphereCentres()[u];
            Asura_Maths::GetNearestPointOnLineSegment(xEdgeVertex0, xEdgeVertex1, xSphereCentre, xNearestPoint);
            Asura_AVector3 xToSphere = xSphereCentre - xNearestPoint;
            float fDistanceSquared = xToSphere.MagnitudeSquared();
            if (fDistanceSquared > 0.0f && fDistanceSquared < fRadiusSquared &&
                fRadius - xToSphere.NormaliseReturningMagnitude() > fAllowedPenetration)
                return false;
        }
    }
    return true;
}

// Ray / triangle intersection (Moller-Trumbore): where the ray from alpha along beta meets triangle v0 v1 v2, within
// the tolerance at the edges; also which side the ray comes from.
bool Asura_Physics_System::RayIntersectsTri(const Asura_AVector3 &alpha, const Asura_AVector3 &beta,
                                            const Asura_AVector3 &v0, const Asura_AVector3 &v1,
                                            const Asura_AVector3 &v2, bool &facingToward, float &distance,
                                            float fTolerance)
{
    Asura_AVector3 e1 = v1 - v0;
    Asura_AVector3 e2 = v2 - v0;
    Asura_AVector3 p = beta ^ e2;
    float a = e1 * p;
    if (a > -0.00001f && a < 0.00001f)
        return false;
    float fInvA = 1.0f / a;
    Asura_AVector3 s = alpha - v0;
    float u = fInvA * (s * p);
    if (u < -fTolerance || u > 1.0f + fTolerance)
        return false;
    Asura_AVector3 q = s ^ e1;
    float v = fInvA * (beta * q);
    if (v < -fTolerance || u + v > 1.0f + fTolerance)
        return false;
    float lambda = fInvA * (e2 * q);
    if (fInvA < 0.0f)
        facingToward = false;
    else
        facingToward = true;
    distance = lambda;
    return true;
}

// Closest-point parameters of two lines (a1 a2 and b1 b2); true when both lie within their segments.
bool Asura_Physics_System::SmallestVectorBetweenTwoLines(const Asura_AVector3 &a1, const Asura_AVector3 &a2,
                                                         const Asura_AVector3 &b1, const Asura_AVector3 &b2,
                                                         float &out_along_a, float &out_along_b)
{
    Asura_AVector3 M0 = a2 - a1;
    Asura_AVector3 M1 = b2 - b1;
    float a = M0 * M0;
    float b = -M0 * M1;
    float c = M1 * M1;
    float d = M0 * (a1 - b1);
    float e = -M1 * (a1 - b1);
    float det = a * c - b * b;
    if (det <= 0.00001f)
        return false;
    float over_det = 1.0f / det;
    out_along_a = over_det * (b * e - c * d);
    out_along_b = over_det * (b * d - a * e);
    if (out_along_a <= 0.0f || out_along_a >= 1.0f)
        return false;
    if (out_along_b <= 0.0f || out_along_b >= 1.0f)
        return false;
    return true;
}

// Sphere swept along a direction against an edge: its line and both end points.
bool Asura_Physics_System::SweptSphereVsEdge(const float fSphereRadius, const Asura_AVector3 &xSphereStart,
                                             const Asura_AVector3 &xSphereDir, const Asura_AVector3 &xLineStart,
                                             const Asura_AVector3 &xLineEnd, Asura_AVector3 &xCollisionPoint,
                                             float &fAllowedSphereMovement)
{
    fAllowedSphereMovement = 1.0f;
    bool bHitSomething = false;
    if (SweptSphereVsLineSegment(fSphereRadius, xSphereStart, xSphereDir, xLineStart, xLineEnd, xCollisionPoint,
                                 fAllowedSphereMovement))
        bHitSomething = true;
    if (SweptSphereVsPoint(fSphereRadius, xSphereStart, xSphereDir, xLineStart, xCollisionPoint,
                           fAllowedSphereMovement))
        bHitSomething = true;
    if (SweptSphereVsPoint(fSphereRadius, xSphereStart, xSphereDir, xLineEnd, xCollisionPoint,
                           fAllowedSphereMovement))
        bHitSomething = true;
    return bHitSomething;
}

// Sphere swept along a direction against a point: first touch, if before the movement allowed so far.
bool Asura_Physics_System::SweptSphereVsPoint(const float fSphereRadius, const Asura_AVector3 &xSphereStart,
                                              const Asura_AVector3 &xSphereDir, const Asura_AVector3 &xPoint,
                                              Asura_AVector3 &xCollisionPoint, float &fAllowedSphereMovement)
{
    Asura_AVector3 xAlpha = xSphereStart - xPoint;
    float fA = xSphereDir * xSphereDir;
    float fB = 2.0f * (xAlpha * xSphereDir);
    float fC = xAlpha * xAlpha - fSphereRadius * fSphereRadius;
    if (Asura_Maths::Abs(fA) < 0.000001f)
        return false;
    float fDeterminant = fB * fB - 4.0f * fA * fC;
    if (fDeterminant < 0.0f)
        return false;
    float fSqrtDeterminant = AsuraPlatformSqrt(fDeterminant);
    float fDenom = 1.0f / (2.0f * fA);
    float fLambda = fDenom * (-fB - fSqrtDeterminant);
    if (fLambda >= 0.0f && fLambda <= fAllowedSphereMovement) {
        fAllowedSphereMovement = fLambda;
        xCollisionPoint = xPoint;
        return true;
    }
    return false;
}

// Sphere swept along a direction against a line segment: first touch within the segment, and the movement.
bool Asura_Physics_System::SweptSphereVsLineSegment(const float fSphereRadius, const Asura_AVector3 &xSphereStart,
                                                    const Asura_AVector3 &xSphereDir,
                                                    const Asura_AVector3 &xLineStart, const Asura_AVector3 &xLineEnd,
                                                    Asura_AVector3 &xCollisionPoint, float &fAllowedSphereMovement)
{
    Asura_AVector3 xAlpha = xSphereStart - xLineStart;
    Asura_AVector3 xLineDir = xLineEnd - xLineStart;
    float fLineDirSqd = xLineDir * xLineDir;
    float fLineDirDotSphereDir = xSphereDir * xLineDir;
    float fAlphaDotLineDir = xAlpha * xLineDir;
    float fRadiusSquared = fSphereRadius * fSphereRadius;
    float fA = fLineDirSqd * (xSphereDir * xSphereDir) - fLineDirDotSphereDir * fLineDirDotSphereDir;
    float fB = 2.0f * (fLineDirSqd * (xAlpha * xSphereDir) - fAlphaDotLineDir * fLineDirDotSphereDir);
    float fC = fLineDirSqd * (xAlpha * xAlpha - fRadiusSquared) - fAlphaDotLineDir * fAlphaDotLineDir;
    if (Asura_Maths::Abs(fA) < 0.000001f)
        return false;
    float fDeterminant = fB * fB - 4.0f * fA * fC;
    if (fDeterminant < 0.0f)
        return false;
    float fDenom = 1.0f / (2.0f * fA);
    float fSqrtDet = AsuraPlatformSqrt(fDeterminant);
    float fLambda = fDenom * (-fB - fSqrtDet);
    if (fLambda >= 0.0f && fLambda <= 1.0f) {
        float fMu = ((xAlpha + xSphereDir * fLambda) * xLineDir) / fLineDirSqd;
        if (fMu >= 0.0f && fMu <= 1.0f) {
            xCollisionPoint = xLineStart + xLineDir * fMu;
            if (fLambda == 0.0f) {
                Asura_AVector3 xFromCollisionPoint = xSphereStart - xCollisionPoint;
                if (xFromCollisionPoint * xSphereDir > 0.0f)
                    return false;
            }
            fAllowedSphereMovement = fLambda;
            return true;
        }
    }
    fLambda = fDenom * (-fB + fSqrtDet);
    if (fLambda >= 0.0f && fLambda <= 1.0f) {
        float fMu = ((xAlpha + xSphereDir * fLambda) * xLineDir) / fLineDirSqd;
        if (fMu >= 0.0f && fMu <= 1.0f) {
            xCollisionPoint = xLineStart + xLineDir * fMu;
            if (fLambda == 0.0f) {
                Asura_AVector3 xFromCollisionPoint = xSphereStart - xCollisionPoint;
                if (xFromCollisionPoint * xSphereDir > 0.0f)
                    return false;
            }
            fAllowedSphereMovement = fLambda;
            return true;
        }
    }
    return false;
}

// Wakes every dynamic body.
static bool ConsoleCmd_Physics_WakeAllObjects(bool bHelp)
{
    if (bHelp) {
        Asura_CommandConsole::Printf(L"Physics.WakeAllObjects");
        Asura_CommandConsole::Printf(L"    Wakes all existing physics objects.");
    } else {
        for (Asura_Physics_RigidBodyInstance *pxInstance = Asura_Physics_RigidBodyInstance::GetDynamicList(); pxInstance;
             pxInstance = pxInstance->GetNextInstance())
            pxInstance->WakeUp();
    }
    return true;
}
