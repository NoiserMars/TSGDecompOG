// Rigid body instances. Covers the body pool and its dynamic / static / externally controlled lists; create, destroy
// and set-up from a definition; movement of dynamic bodies and actors; contact finding against the environment cache
// (spheres, body vertices, environment vertices and edges); collision responses and position relaxation; the test
// box, rest frames, sleeping and collision reports.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_mempool.h"
#include "Asura_Physics_Pairing.h"
#include "Asura_Physics_RigidBody.h"
#include "Asura_Physics_RigidBodyDefinition.h"
#include "Asura_Physics.h"
#include "Asura_Physics_Object.h"
#include "Asura_Physics_RestFrame.h"
#include "Asura_Physics_SphereGroup.h"
#include "Asura_Physics_Broadphase.h"
#include "Asura_Physics_Zone.h"
#include "Asura_Physics_CCD.h"
#include "Asura_Physics_CollisionMesh.h"
#include "Asura_Physics_ContactCluster.h"
#include "Asura_Physics_EnvironmentCache.h"
#include "Asura_AMatrix3x3.h"
#include "Asura_AVector3.h"
#include "Asura_Bounding_Box.h"
#include "Asura_OBB.h"
#include "Asura_Maths.h"
#include "Asura_Maths_Scalar.h"
#include "Asura_Maths_Sqrt.h"
#include "Asura_ClientEntity_PhysicalObject.h"
#include "Asura_Guid.h"

// One contact point of a collision response: position relative to the centre, normal, the normal speed it must reach,
// and the inverse of its normal impulse denominator.
class VelocityContact {
public:
    Asura_AVector3 m_xRel;                  // 0x00
    Asura_AVector3 m_xNormal;               // 0x0C
    float m_fRequiredNormalSpeed;           // 0x18
    float m_fInvNormalDenom;                // 0x1C
};

namespace Asura_Maths {
    static inline unsigned int Min(unsigned int a, unsigned int b) { return a < b ? a : b; }
}

// Contact cluster accessors (header inlines defined here).
inline unsigned int Asura_Physics_ContactCluster::GetNumberOfContacts() const
{
    return m_uNumberOfContacts;
}

inline const Asura_AVector3 &Asura_Physics_ContactCluster::GetContactNormal() const
{
    return m_xNormal;
}

inline const Asura_AVector3 &Asura_Physics_ContactCluster::GetContactPosition(unsigned int uContact) const
{
    return m_axContactPositions[uContact];
}

inline const Asura_Physics_ContactCluster *Asura_Physics_ContactCluster::GetNextCluster() const
{
    return m_pxNextCluster;
}

inline float Asura_Physics_ContactCluster::GetPlanePenetrationConstant() const
{
    return m_fPlanePenetrationConstant;
}

inline const Asura_Physics_ContactCluster *Asura_Physics_ContactCluster_List::GetFirstCluster() const
{
    return m_pxClusterHead;
}

// Frees every pairing that uses the instance.
template <class T>
inline void Asura_MempoolHashListTemplate<T>::RemoveNodesUsingInstance(const Asura_Physics_RigidBodyInstance *pxInstance)
{
    Asura_MempoolHashListTemplate_Node<T> **ppxNode = &m_pxHead;
    while (*ppxNode) {
        Asura_MempoolHashListTemplate_Node<T> *pxNode = *ppxNode;
        if (pxNode->m_xData.UsesInstance(pxInstance)) {
            *ppxNode = pxNode->m_pxNext;
            pxNode->m_xData.OnDeletion(true);
            m_xMempool.Deallocate(pxNode);
        } else {
            ppxNode = &pxNode->m_pxNext;
        }
    }
}

inline void Asura_Physics_Pairing::RemovePairingsUsingInstance(const Asura_Physics_RigidBodyInstance *pxInstance)
{
    s_xPairingsList.RemoveNodesUsingInstance(pxInstance);
}

// Rotates and then translates each of the triangle's vertices.
inline void Asura_Physics_Tri::Transform(const Asura_AMatrix3x3 &xOri, const Asura_AVector3 &xPos)
{
    for (unsigned int u = 0; u < 3; u++) {
        m_xV[u] = m_xV[u] * xOri + xPos;
    }
}

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Debug drawing of an ellipsoid round a position; nothing in the game calls it.
static void RenderEllipsoid(const Asura_AVector3 &xPosition, float fRadiusX, float fRadiusY, const unsigned int uARGB,
                            const Asura_AMatrix3x3 *pxOrientation)
{
    Asura_AVector3 xVertex(0.0f, 0.0f, 0.0f);
    xVertex.SetX(fRadiusX);
    xVertex.SetY(fRadiusY);
    xVertex.SetZ(fRadiusX);
}

// Debug drawing of a contact point and its normal; nothing in the game calls it.
static void RenderContactPoint(const Asura_AVector3 &xCentre, const Asura_AVector3 &xNormal)
{
    Asura_AVector3 xEnd = xCentre + xNormal * 0.1f;
}

Asura_TrackingHandlePool<Asura_Physics_RigidBodyInstance> Asura_Physics_RigidBodyInstance::s_xInstancePool(8);
Asura_ResizingMempool g_xObjectCollisionReportsPool(16, sizeof(Asura_Physics_ObjectCollisionReport));
Asura_ResizingMempool g_xEnvironmentCollisionReportsPool(16, sizeof(Asura_Physics_EnvironmentCollisionReport));
Asura_Physics_RigidBodyInstance *Asura_Physics_RigidBodyInstance::s_pxDynamicList;
Asura_Physics_RigidBodyInstance *Asura_Physics_RigidBodyInstance::s_pxExternallyControlledList;
Asura_Physics_RigidBodyInstance *Asura_Physics_RigidBodyInstance::s_pxStaticList;

// The pool node destructor, defined here as in Asura_Physics_Object.cpp.
template <class T> inline Asura_TrackingHandlePool_Node<T>::~Asura_TrackingHandlePool_Node()
{
    delete[] m_pxElementPool;
    delete m_pxHandleList;
    delete m_pxNextNode;
}

void Asura_Physics_RigidBodyInstance::Initialise()
{
    s_pxDynamicList = 0;
    s_pxExternallyControlledList = 0;
    s_pxStaticList = 0;
}

// Frees every instance and both collision report pools.
void Asura_Physics_RigidBodyInstance::Reset()
{
    s_xInstancePool.Reset();
    ResetAllCollisionReports();
}

void Asura_Physics_RigidBodyInstance::Shutdown()
{
    s_xInstancePool.Reset();
    g_xObjectCollisionReportsPool.ForceReset();
    g_xEnvironmentCollisionReportsPool.ForceReset();
}

void Asura_Physics_RigidBodyInstance::ResetAllCollisionReports()
{
    g_xObjectCollisionReportsPool.ForceReset();
    g_xEnvironmentCollisionReportsPool.ForceReset();
}

// New instance: no definition, zero velocities and tensors, identity orientation, empty bounding box, unit gravity and
// mass, default surface properties and collision groups.
void Asura_Physics_RigidBodyInstance::InitialiseInstanceAfterCreation(int iHandle)
{
    m_iHandle = iHandle;
    m_uEntityGuid = ASURA_GUID_UNREGISTERED;
    m_fInvMass = 1.0f;
    m_xWorldInvInertiaTensor.Zero();
    m_xInvInertiaTensorDiagonal.Zero();
    m_xAngularVelocity.Zero();
    m_xLinearVelocity.Zero();
    m_xCentreOfMass.Zero();
    m_xPreviousCentreOfMass.Zero();
    m_xInstancePosition.Zero();
    m_xBoundingBox.Reset();
    m_xInstanceOrientation.Identity();
    m_pxObjectVertexPosition = 0;
    m_pxObjectVertexPrevPosition = 0;
    m_pxDefinition = 0;
    m_xEnvironmentCache.Reset();
    m_fTimeMotionless = 0.0f;
    m_iHandleToIgnore = -1;
    m_xForceEffect.Zero();
    m_xJumpVelocity.Zero();
    m_fGravityScale = 1.0f;
    m_xOwnGravityDirection = Asura_AVector3(0.0f, 1.0f, 0.0f);
    m_fElasticity = 0.5f;
    m_fFriction = 1.0f;
    m_fDrag = 0.999f;
    m_fAngularDrag = 0.99f;
    m_eCollisionProxy = COLLISION_PROXY_OBB;
    m_bAsleep = true;
    m_bExternallyControlled = false;
    m_bPrevPositionValid = false;
    m_bHasHitSomething = false;
    m_bHasHitAnObject = false;
    m_bIsSupported = false;
    m_bIgnore = false;
    m_bAxiallyAligned = false;
    m_bStatic = false;
    m_bActor = false;
    m_bActor_MoveAsVehicle = false;
    m_bActor_DontPushActors = false;
    m_bOwnsRestFrame = false;
    m_bLockYAxisToBeVertical = false;
    m_bSelfRighting = false;
    m_bIgnoreExternalControlObjects = false;
    m_bIgnoreDynamicObjects = false;
    m_bFeelsGravity = true;
    m_bUseOwnGravityDirection = false;
    m_bActor_SuperSlidy = true;
    m_bActor_TreatSteepSlopesAsVertical = false;
    m_bReportObjectCollisions = false;
    m_bReportEnvironmentCollisions = false;
    m_bActorsSlideOffMe = false;
    m_bActorsDontPushMe = false;
    m_pxObjectCollisionReports = 0;
    m_pxEnvironmentCollisionReports = 0;
    m_pxRestFrame = 0;
    m_uCollisionGroupsBelongedTo = 0xFFFFFFFF;
    m_uCollisionGroupsToCollideWith = 0xFFFFFFFF;
}

void Asura_Physics_RigidBodyInstance::SetInvMass(float fInvMass)
{
    m_fInvMass = fInvMass;
    CalculateInvInertiaTensorDiagonal();
}

#pragma dont_inline on
// Body-space inverse inertia: solid sphere (2.5 m^-1 r^-2) or box (3 m^-1 / (a^2 + b^2)), each extent at least 5 cm;
// zero without a definition.
void Asura_Physics_RigidBodyInstance::CalculateInvInertiaTensorDiagonal()
{
    if (!GetDefinition()) {
        m_xInvInertiaTensorDiagonal.Zero();
        CalculateWorldInvInertiaTensor();
    } else {
        float fInvMass = GetInvMass(true);
        if (m_eCollisionProxy == COLLISION_PROXY_SPHERE) {
            Asura_Physics_SphereGroup xSphereStack(*this);
            float fRadius = Asura_Maths::Max(xSphereStack.GetSphereRadius(), 0.05f);
            float fInvInertia = (2.5f * fInvMass) / (fRadius * fRadius);
            m_xInvInertiaTensorDiagonal = Asura_AVector3(fInvInertia, fInvInertia, fInvInertia);
        } else {
            float fX = Asura_Maths::Max(GetDefinition()->GetOBBHalfExtentsX(), 0.05f);
            float fY = Asura_Maths::Max(GetDefinition()->GetOBBHalfExtentsY(), 0.05f);
            float fZ = Asura_Maths::Max(GetDefinition()->GetOBBHalfExtentsZ(), 0.05f);
            float fXX = fX * fX;
            float fYY = fY * fY;
            float fZZ = fZ * fZ;
            m_xInvInertiaTensorDiagonal = Asura_AVector3((3.0f * fInvMass) / (fYY + fZZ), (3.0f * fInvMass) / (fXX + fZZ),
                                                         (3.0f * fInvMass) / (fXX + fYY));
        }
        CalculateWorldInvInertiaTensor();
    }
}

#pragma dont_inline reset

// World inverse inertia R D R^T; zero for a body that can't rotate.
void Asura_Physics_RigidBodyInstance::CalculateWorldInvInertiaTensor()
{
    if ((IsActor() && !GetActorMoveAsVehicle()) || IsExternallyControlled() || IsStatic()) {
        m_xWorldInvInertiaTensor.Zero();
    } else {
        Asura_AMatrix3x3 xDiagonal(m_xInvInertiaTensorDiagonal.GetX(), 0.0f, 0.0f, 0.0f, m_xInvInertiaTensorDiagonal.GetY(),
                                   0.0f, 0.0f, 0.0f, m_xInvInertiaTensorDiagonal.GetZ());
        const Asura_AMatrix3x3 *pxOrientation = &m_xInstanceOrientation;
        Asura_AMatrix3x3 xTranspose = m_xInstanceOrientation;
        xTranspose.Transpose();
        m_xWorldInvInertiaTensor = (xTranspose * xDiagonal) * *pxOrientation;
    }
}

const Asura_AMatrix3x3 &Asura_Physics_RigidBodyInstance::GetInvInertiaTensorDiagonal() const
{
    return m_xWorldInvInertiaTensor;
}

int Asura_Physics_RigidBodyInstance::CreateDynamicInstance()
{
    int iHandle = s_xInstancePool.Allocate();
    if (iHandle == -1)
        return iHandle;
    Asura_Physics_RigidBodyInstance *pxInstance = s_xInstancePool.GetPointer(iHandle);
    if (!pxInstance)
        return -1;
    pxInstance->AddToList(&s_pxDynamicList);
    pxInstance->InitialiseInstanceAfterCreation(iHandle);
    return iHandle;
}

int Asura_Physics_RigidBodyInstance::CreateStaticInstance()
{
    int iHandle = s_xInstancePool.Allocate();
    if (iHandle == -1)
        return iHandle;
    Asura_Physics_RigidBodyInstance *pxInstance = s_xInstancePool.GetPointer(iHandle);
    if (!pxInstance)
        return -1;
    pxInstance->AddToList(&s_pxStaticList);
    pxInstance->InitialiseInstanceAfterCreation(iHandle);
    pxInstance->m_bStatic = true;
    Asura_Physics_System::NotifyOfChangeToStaticObjects();
    return iHandle;
}

int Asura_Physics_RigidBodyInstance::CreateExternallyControlledInstance()
{
    int iHandle = s_xInstancePool.Allocate();
    if (iHandle == -1)
        return iHandle;
    Asura_Physics_RigidBodyInstance *pxInstance = s_xInstancePool.GetPointer(iHandle);
    if (!pxInstance)
        return -1;
    pxInstance->AddToList(&s_pxExternallyControlledList);
    pxInstance->InitialiseInstanceAfterCreation(iHandle);
    pxInstance->m_bExternallyControlled = true;
    return iHandle;
}

// Takes the instance out of its list; drops its rest frame (destroyed if owned), pairings, definition and vertex
// buffers; frees its handle.
void Asura_Physics_RigidBodyInstance::Destroy(const int iHandle)
{
    Asura_Physics_RigidBodyInstance *pxInstance = s_xInstancePool.GetPointer(iHandle);
    if (!pxInstance)
        return;
    pxInstance->RemoveFromCurrentList();
    if (pxInstance->m_pxRestFrame) {
        if (pxInstance->HasOwnRestFrame()) {
            Asura_Physics_RestFrame::Destroy(pxInstance->m_pxRestFrame);
        } else {
            pxInstance->UnlinkFromRestFrame();
        }
    }
    Asura_Physics_Pairing::RemovePairingsUsingInstance(pxInstance);
    if (pxInstance->m_pxDefinition) {
        delete pxInstance->m_pxDefinition;
        pxInstance->m_pxDefinition = 0;
    }
    delete[] pxInstance->m_pxObjectVertexPosition;
    delete[] pxInstance->m_pxObjectVertexPrevPosition;
    pxInstance->m_pxObjectVertexPosition = 0;
    pxInstance->m_pxObjectVertexPrevPosition = 0;
    if (pxInstance->m_bStatic)
        Asura_Physics_System::NotifyOfChangeToStaticObjects();
    s_xInstancePool.Deallocate(iHandle);
}

// Drops the contact clusters, the environment cache and the collision reports.
void Asura_Physics_RigidBodyInstance::FlushCachedData()
{
    m_xContactClusterList.Reset();
    m_xEnvironmentCache.Flush();
    m_pxObjectCollisionReports = 0;
    m_pxEnvironmentCollisionReports = 0;
}

Asura_AVector3 Asura_Physics_RigidBodyInstance::GetHalfExtents() const
{
    if (!m_pxDefinition)
        return Asura_AVector3(0.0f, 0.0f, 0.0f);
    return Asura_AVector3(m_pxDefinition->GetOBBHalfExtentsX(), m_pxDefinition->GetOBBHalfExtentsY(),
                          m_pxDefinition->GetOBBHalfExtentsZ());
}

#pragma dont_inline on
// Box support feature against a direction: face (4 points), edge (2) or corner (1), by how closely each axis lines up
// with the direction.
unsigned int Asura_Physics_RigidBodyInstance::GetSupportFeature(Asura_AVector3 *pxSupportPoints,
                                                                const Asura_AVector3 &xAxis) const
{
    float fDotX = -xAxis * GetOrientation().GetColumn1();
    float fDotY = -xAxis * GetOrientation().GetColumn2();
    float fDotZ = -xAxis * GetOrientation().GetColumn3();
    Asura_AVector3 xCentre(GetCollisionMeshCentre());
    Asura_AVector3 xX = GetOrientation().GetColumn1() * GetDefinition()->GetOBBHalfExtentsX();
    Asura_AVector3 xY = GetOrientation().GetColumn2() * GetDefinition()->GetOBBHalfExtentsY();
    Asura_AVector3 xZ = GetOrientation().GetColumn3() * GetDefinition()->GetOBBHalfExtentsZ();
    if (Asura_Maths::Abs(fDotX) > 0.9999f) {
        Asura_AVector3 xFace = xCentre + xX * Asura_Maths::Sign(fDotX);
        pxSupportPoints[0] = xFace + xY + xZ;
        pxSupportPoints[1] = xFace + xY - xZ;
        pxSupportPoints[2] = xFace - xY - xZ;
        pxSupportPoints[3] = xFace - xY + xZ;
        return 4;
    }
    if (Asura_Maths::Abs(fDotY) > 0.9999f) {
        Asura_AVector3 xFace = xCentre + xY * Asura_Maths::Sign(fDotY);
        pxSupportPoints[0] = xFace + xX + xZ;
        pxSupportPoints[1] = xFace + xX - xZ;
        pxSupportPoints[2] = xFace - xX - xZ;
        pxSupportPoints[3] = xFace - xX + xZ;
        return 4;
    }
    if (Asura_Maths::Abs(fDotZ) > 0.9999f) {
        Asura_AVector3 xFace = xCentre + xZ * Asura_Maths::Sign(fDotZ);
        pxSupportPoints[0] = xFace + xY + xX;
        pxSupportPoints[1] = xFace + xY - xX;
        pxSupportPoints[2] = xFace - xY - xX;
        pxSupportPoints[3] = xFace - xY + xX;
        return 4;
    }
    if (Asura_Maths::Abs(fDotX) < 0.0026f) {
        Asura_AVector3 xEdge = xCentre + xY * Asura_Maths::Sign(fDotY) + xZ * Asura_Maths::Sign(fDotZ);
        pxSupportPoints[0] = xEdge + xX;
        pxSupportPoints[1] = xEdge - xX;
        return 2;
    }
    if (Asura_Maths::Abs(fDotY) < 0.0026f) {
        Asura_AVector3 xEdge = xCentre + xX * Asura_Maths::Sign(fDotX) + xZ * Asura_Maths::Sign(fDotZ);
        pxSupportPoints[0] = xEdge + xY;
        pxSupportPoints[1] = xEdge - xY;
        return 2;
    }
    if (Asura_Maths::Abs(fDotZ) < 0.0026f) {
        Asura_AVector3 xEdge = xCentre + xY * Asura_Maths::Sign(fDotY) + xX * Asura_Maths::Sign(fDotX);
        pxSupportPoints[0] = xEdge + xZ;
        pxSupportPoints[1] = xEdge - xZ;
        return 2;
    }
    pxSupportPoints[0] = xCentre + xX * Asura_Maths::Sign(fDotX) + xY * Asura_Maths::Sign(fDotY) +
                         xZ * Asura_Maths::Sign(fDotZ);
    return 1;
}
#pragma dont_inline reset

// Takes the definition's mesh: centre of mass at the OBB centre, fresh world vertex buffers, flushed cache, and the
// inertia and test box for it.
void Asura_Physics_RigidBodyInstance::InitialiseFromDefinition()
{
    if (m_bStatic)
        Asura_Physics_System::NotifyOfChangeToStaticObjects();
    m_xContactClusterList.Reset();
    m_xCentreOfMass = m_xInstancePosition + m_pxDefinition->GetOBBCentreOffset() * m_xInstanceOrientation;
    m_xPreviousCentreOfMass = m_xCentreOfMass;
    delete[] m_pxObjectVertexPosition;
    delete[] m_pxObjectVertexPrevPosition;
    unsigned int uNumberOfVertices = m_pxDefinition->m_pxObjectMesh->GetNumberOfVertices();
    m_pxObjectVertexPosition = new Asura_AVector3[uNumberOfVertices];
    m_pxObjectVertexPrevPosition = new Asura_AVector3[uNumberOfVertices];
    for (unsigned int i = 0; i < uNumberOfVertices; i++) {
        m_pxObjectVertexPosition[i] = m_pxDefinition->m_pxObjectMesh->GetVertexPosition(i) * m_xInstanceOrientation;
        m_pxObjectVertexPosition[i] += m_xInstancePosition;
        m_pxObjectVertexPrevPosition[i] = m_pxDefinition->m_pxObjectMesh->GetVertexPosition(i) * m_xInstanceOrientation;
        m_pxObjectVertexPrevPosition[i] += m_xInstancePosition;
    }
    m_bPrevPositionValid = true;
    m_xEnvironmentCache.Flush();
    CalculateInvInertiaTensorDiagonal();
    SetCollisionTestAABB(false);
}

void Asura_Physics_RigidBodyInstance::GetVelocitiesOfBody(Asura_AVector3 &xLinearVelocity,
                                                          Asura_AVector3 &xAngularVelocity) const
{
    xLinearVelocity = m_xLinearVelocity;
    xAngularVelocity = m_xAngularVelocity;
}

Asura_AVector3 Asura_Physics_RigidBodyInstance::CalculateVelocityOfPointOnBody(const Asura_AVector3 &xPosition) const
{
    return Asura_AVector3(m_xLinearVelocity + (m_xAngularVelocity ^ (xPosition - m_xCentreOfMass)));
}

void Asura_Physics_RigidBodyInstance::SetVelocitiesOfBody(const Asura_AVector3 &xLinearVelocity,
                                                          const Asura_AVector3 &xAngularVelocity)
{
    m_xLinearVelocity = xLinearVelocity;
    m_xAngularVelocity = xAngularVelocity;
}

void Asura_Physics_RigidBodyInstance::SetAngularVelocityOfBody(const Asura_AVector3 &xAngularVelocity)
{
    m_xAngularVelocity = xAngularVelocity;
}

void Asura_Physics_RigidBodyInstance::SetLinearVelocityOfBody(const Asura_AVector3 &xLinearVelocity)
{
    m_xLinearVelocity = xLinearVelocity;
}

void Asura_Physics_RigidBodyInstance::ZeroMomentum()
{
    m_xLinearVelocity.Zero();
    m_xAngularVelocity.Zero();
    m_xJumpVelocity.Zero();
}

float Asura_Physics_RigidBodyInstance::GetGravityScale() const
{
    return m_fGravityScale;
}

void Asura_Physics_RigidBodyInstance::SetGravityScale(float fGravityScale)
{
    m_fGravityScale = fGravityScale;
}

const Asura_AVector3 &Asura_Physics_RigidBodyInstance::GetGravityDirection() const
{
    if (m_bUseOwnGravityDirection)
        return GetOwnGravityDirection();
    return Asura_Physics_System::GetGravityDirection();
}

const Asura_AVector3 &Asura_Physics_RigidBodyInstance::GetOwnGravityDirection() const
{
    return m_xOwnGravityDirection;
}

void Asura_Physics_RigidBodyInstance::SetOwnGravityDirection(const Asura_AVector3 &xDirection)
{
    float fLength = Asura_Maths::Sqrt(xDirection * xDirection);
    m_xOwnGravityDirection = xDirection;
    if (fLength > 0.0f)
        m_xOwnGravityDirection /= fLength;
}

#pragma dont_inline on
// One dynamic-body step: drag and force effect; collision responses per contact cluster (flagging a body pushed down
// onto a floor); a swept environment test that may cut the step short; then the new position and the orientation
// integrated from the angular velocity.
void Asura_Physics_RigidBodyInstance::MoveBase()
{
    unsigned int uNumberOfVertices = m_pxDefinition->m_pxObjectMesh->GetNumberOfVertices();
    for (unsigned int i = 0; i < uNumberOfVertices; i++)
        m_pxObjectVertexPrevPosition[i] = m_pxObjectVertexPosition[i];
    m_bPrevPositionValid = true;
    ClearObstructionFlags();
    if (!IsExternallyControlled()) {
        MoveWithRestFrame();
        m_xLinearVelocity = m_xLinearVelocity * GetDrag() + GetForceEffect();
        m_xAngularVelocity = m_xAngularVelocity * GetAngularDrag();
        for (const Asura_Physics_ContactCluster *pxCluster = m_xContactClusterList.GetFirstCluster(); pxCluster;
             pxCluster = pxCluster->GetNextCluster()) {
            const Asura_AVector3 &xNormal = pxCluster->GetContactNormal();
            if (xNormal * GetGravityDirection() < -0.70710677f && xNormal * m_xLinearVelocity < 0.0f) {
                m_bIsInContactWithFloor = true;
                m_bIsSupported = true;
            }
            CalculateCollisionResponses(pxCluster, true);
        }
        float fFraction = 1.0f;
        Asura_AVector3 xDirection(m_xLinearVelocity);
        float fDistance = xDirection.NormaliseReturningMagnitude();
        if (fDistance > GetDefinition()->GetMinimumRadius()) {
            m_xBoundingBox.Reset();
            m_xBoundingBox.Set(Asura_Vector_3(m_xCentreOfMass));
            m_xBoundingBox.Set(Asura_Vector_3(m_xCentreOfMass + m_xLinearVelocity));
            m_xBoundingBox.Grow(m_pxDefinition->GetMaximumRadius());
            m_xEnvironmentCache.Update(m_xBoundingBox, 0.1f);
            Asura_Physics_SphereGroup xSphereGroup(*this);
            Asura_AVector3 xNormal;
            unsigned int uFaceFlags;
            bool bHitEdge;
            float fHitDistance = xSphereGroup.SweptSpheresVsEnvironment(xDirection, fDistance, m_xEnvironmentCache, xNormal,
                                                                       uFaceFlags, bHitEdge);
            float fAllowed = Asura_Maths::Min(0.01f + fHitDistance, fDistance);
            if (fAllowed < fDistance) {
                fFraction = fAllowed / fDistance;
                m_bHasHitSomething = true;
            }
        }
        m_xPreviousCentreOfMass = m_xCentreOfMass;
        m_xCentreOfMass += m_xLinearVelocity * fFraction;
        Asura_AMatrix3x3 xDelta;
        xDelta.Tilde(m_xAngularVelocity);
        xDelta = m_xInstanceOrientation * xDelta;
        m_xInstanceOrientation.Add(xDelta);
        m_xInstanceOrientation.Orthogonalise();
        HandleOrientationConstraints();
        CalculateWorldInvInertiaTensor();
    }
    SetCollisionTestAABB(false);
}
#pragma dont_inline reset

#pragma dont_inline on
// One actor step: up to ten sweeps along the wanted movement against the environment (spheres or the OBB) and the
// other bodies, sliding along whatever stops it, flagging floor contact and support. A vehicle then settles onto what
// is under it and turns towards it.
void Asura_Physics_RigidBodyInstance::MoveActor()
{
    ClearObstructionFlags();
    if (!GetActorMoveAsVehicle()) {
        m_xAngularVelocity.Zero();
        HandleOrientationConstraints();
        CalculateWorldInvInertiaTensor();
    }
    if (!m_bAxiallyAligned && m_eCollisionProxy == COLLISION_PROXY_OBB) {
        m_xContactClusterList.Reset();
        TestForNewContacts();
    }
    Asura_AVector3 xMovement(GetForceEffect());
    xMovement += m_xJumpVelocity * Asura_Physics_System::GetTimeSlice();
    unsigned int uNumberOfVertices = m_pxDefinition->m_pxObjectMesh->GetNumberOfVertices();
    for (unsigned int i = 0; i < uNumberOfVertices; i++)
        m_pxObjectVertexPrevPosition[i] = m_pxObjectVertexPosition[i];
    m_bPrevPositionValid = true;
    m_xPreviousCentreOfMass = m_xCentreOfMass;
    MoveWithRestFrame();
    m_xLinearVelocity = xMovement;
    float fDistanceAllowed;
    float fDistanceToMove = xMovement.NormaliseReturningMagnitude();
    if (fDistanceToMove < 1e-05f)
        return;
    bool bSlidOff = false;
    bool bMovingAlongGravity = m_xLinearVelocity * GetGravityDirection() > 0.003f;
    Asura_Physics_Broadphase_Query xBroadphaseQuery;
    unsigned int uIterations = 0;
    while (fDistanceToMove > 0.0f) {
        if (++uIterations > 10) {
            m_xJumpVelocity.Zero();
            m_bIsSupported = true;
            break;
        }
        Asura_Physics_CollisionData axCollisionData[8];
        unsigned int uNumberOfCollisions = 0;
        Asura_Physics_RigidBodyInstance *pxHitInstance = 0;
        if (m_eCollisionProxy < COLLISION_PROXY_SPHERE || m_eCollisionProxy > COLLISION_PROXY_SPHERESTACK) {
            m_xBoundingBox.Reset();
            for (unsigned int i = 0; i < uNumberOfVertices; i++) {
                const Asura_AVector3 &xVertex = m_pxObjectVertexPosition[i];
                Asura_AVector3 xMoved = xVertex + xMovement * fDistanceToMove;
                m_xBoundingBox.Set(Asura_Vector_3(xVertex));
                m_xBoundingBox.Set(Asura_Vector_3(xMoved));
            }
            m_xEnvironmentCache.Update(m_xBoundingBox, 0.1f);
            float fTimeOfIntersection = 1.0f;
            if (m_xEnvironmentCache.GetFaceList()) {
                Asura_AVector3 xCentre(m_xCentreOfMass);
                Asura_AVector3 xSweep = xMovement * fDistanceToMove;
                Asura_OBB xOBB(GetHalfExtents(), xCentre, GetOrientation());
                for (Asura_Physics_EnvironmentCache_Face *pxFace = m_xEnvironmentCache.GetFaceList(); pxFace;
                     pxFace = pxFace->m_pxNext) {
                    Asura_Physics_Tri xTri(pxFace->m_uFaceID);
                    Asura_AVector3 xNormal;
                    bool bIsEdge;
                    float fTime = Asura_Physics_CCD::FindTimeOfIntersection_SweptOBBVsTri(
                        xOBB, xSweep, xTri, xNormal, pxFace->m_uLastSeparationPlane, bIsEdge, true);
                    if (fTime < -0.1f) {
                        m_xJumpVelocity.Zero();
                        m_bIsSupported = true;
                        UnlinkFromRestFrame();
                        m_bHasHitSomething = true;
                        float fPenetration;
                        Asura_AVector3 xPenetrationNormal;
                        if (Asura_Physics_CCD::DoesOBBIntersectTri(xOBB, xTri, fPenetration, xPenetrationNormal) &&
                            fPenetration < 0.003f)
                            m_xCentreOfMass += xPenetrationNormal * Asura_Maths::Max(0.001f, fPenetration);
                        SetCollisionTestAABB(false);
                        m_xLinearVelocity = m_xCentreOfMass - m_xPreviousCentreOfMass;
                        return;
                    }
                    if (uNumberOfCollisions && Asura_Maths::Abs(fTime - fTimeOfIntersection) < 1e-04f) {
                        if (uNumberOfCollisions < 8) {
                            axCollisionData[uNumberOfCollisions].m_bIsEdge = bIsEdge;
                            axCollisionData[uNumberOfCollisions].m_uPolyFlags =
                                Asura_Physics_Environment::GetFaceFlags(pxFace->m_uFaceID);
                            axCollisionData[uNumberOfCollisions].m_uPolyID = pxFace->m_uFaceID;
                            axCollisionData[uNumberOfCollisions].m_xNormal = xNormal;
                            fTimeOfIntersection = Asura_Maths::Min(fTime, fTimeOfIntersection);
                            uNumberOfCollisions++;
                        }
                    } else if (fTime < fTimeOfIntersection) {
                        fTimeOfIntersection = fTime;
                        axCollisionData[0].m_bIsEdge = bIsEdge;
                        axCollisionData[0].m_uPolyFlags = Asura_Physics_Environment::GetFaceFlags(pxFace->m_uFaceID);
                        axCollisionData[0].m_uPolyID = pxFace->m_uFaceID;
                        axCollisionData[0].m_xNormal = xNormal;
                        uNumberOfCollisions = 1;
                    }
                }
            }
            if (fTimeOfIntersection < 1.0f)
                fDistanceAllowed = Asura_Maths::Max(fTimeOfIntersection * fDistanceToMove - 0.005f, 0.0f);
            else
                fDistanceAllowed = fDistanceToMove;
        } else {
            m_xBoundingBox.Reset();
            m_xBoundingBox.Set(Asura_Vector_3(m_xCentreOfMass));
            m_xBoundingBox.Set(Asura_Vector_3(m_xCentreOfMass + xMovement * fDistanceToMove));
            m_xBoundingBox.Grow(m_pxDefinition->GetMaximumRadius());
            m_xEnvironmentCache.Update(m_xBoundingBox, 0.1f);
            Asura_Physics_SphereGroup xSphereStack(*this);
            fDistanceAllowed = xSphereStack.SweptSpheresVsEnvironment(xMovement, fDistanceToMove, m_xEnvironmentCache,
                                                                     axCollisionData, uNumberOfCollisions, 8);
        }
        if (fDistanceAllowed > 0.0f) {
            bool bTestAgainstExternalControl = !m_bIgnoreExternalControlObjects;
            bool bTestAgainstOthers = false;
            if (!m_bIgnoreDynamicObjects && GetActorDontPushActors())
                bTestAgainstOthers = true;
            xBroadphaseQuery.MakeQuery_StandardActorMovement(m_xBoundingBox, bTestAgainstExternalControl, bTestAgainstOthers,
                                                   bTestAgainstOthers);
            Asura_AVector3 xSweep = xMovement * fDistanceAllowed;
            Asura_OBB xOBB(GetHalfExtents(), m_xCentreOfMass, GetOrientation());
            float fTimeOfIntersection = 1.0f;
            for (const Asura_Physics_Broadphase_Entry *pxEntry = xBroadphaseQuery.GetFirstEntry(); pxEntry;
                 pxEntry = pxEntry->GetNextEntry()) {
                Asura_Physics_RigidBodyInstance *pxOther = pxEntry->GetInstance();
                if (!CollisionGroupsAllowCollision(pxOther))
                    continue;
                if (pxOther == this)
                    continue;
                if (pxOther->GetHandle() == GetHandleToIgnore() || pxOther->GetIgnoreDynamicObjects())
                    continue;
                if (pxOther->GetCollisionProxy() != COLLISION_PROXY_POLYGONAL) {
                    Asura_OBB xOtherOBB(pxOther->GetHalfExtents(), pxOther->m_xCentreOfMass, pxOther->GetOrientation());
                    Asura_AVector3 xNormal;
                    if (Asura_Physics_CCD::FindTimeOfIntersection_SweptOBBVsOBB(xOBB, xOtherOBB, xSweep,
                                                                               fTimeOfIntersection, xNormal, true)) {
                        xNormal.Normalise();
                        axCollisionData[0].m_bIsEdge = false;
                        axCollisionData[0].m_uPolyFlags = 0;
                        axCollisionData[0].m_uPolyID = 0xFFFFFFFF;
                        axCollisionData[0].m_xNormal = xNormal;
                        uNumberOfCollisions = 1;
                        pxHitInstance = pxOther;
                    }
                } else {
                    if (pxOther->GetDefinition()) {
                        const Asura_CollisionMesh *pxMesh = pxOther->GetDefinition()->GetCollisionMesh();
                        if (pxMesh) {
                            Asura_Physics_CollisionMesh_Iterator xTriIterator(pxMesh);
                            Asura_Physics_Tri xTri;
                            xTriIterator.AccessFirstTri();
                            while (xTriIterator.GetCurrentTri(xTri)) {
                                xTri.Transform(pxOther->m_xInstanceOrientation, pxOther->m_xInstancePosition);
                                unsigned int uSeparationPlane = 0;
                                Asura_AVector3 xNormal;
                                bool bIsEdge;
                                float fTime = Asura_Physics_CCD::FindTimeOfIntersection_SweptOBBVsTri(
                                    xOBB, xSweep, xTri, xNormal, uSeparationPlane, bIsEdge, true);
                                if (fTime < 0.0f)
                                    break;
                                if (fTime < fTimeOfIntersection ||
                                    (fTime == fTimeOfIntersection &&
                                     xNormal * xMovement < axCollisionData[0].m_xNormal * xMovement)) {
                                    fTimeOfIntersection = fTime;
                                    axCollisionData[0].m_bIsEdge = bIsEdge;
                                    axCollisionData[0].m_uPolyFlags = xTriIterator.GetFlagsOfCurrentTri();
                                    axCollisionData[0].m_uPolyID = 0xFFFFFFFF;
                                    axCollisionData[0].m_xNormal = xNormal;
                                    uNumberOfCollisions = 1;
                                    pxHitInstance = pxOther;
                                }
                                xTriIterator.AccessNextTri();
                            }
                        }
                    }
                }
            }
            if (fTimeOfIntersection < 0.0f) {
                fDistanceAllowed = 0.0f;
            } else {
                if (fTimeOfIntersection < 1.0f) {
                    fDistanceAllowed = Asura_Maths::Max(fTimeOfIntersection * fDistanceAllowed - 0.005f, 0.0f);
                    if (pxHitInstance) {
                        if (pxHitInstance->IsAsleep())
                            pxHitInstance->WakeUp();
                        AddObjectCollisionReport(pxHitInstance);
                        pxHitInstance->AddObjectCollisionReport(this);
                        if (pxHitInstance->HasOwnRestFrame()) {
                            float fDot = axCollisionData[0].m_xNormal * GetGravityDirection();
                            if (!HasOwnRestFrame() && fDot < -0.70710677f)
                                LinkToRestFrame(pxHitInstance->m_pxRestFrame);
                        }
                    }
                }
            }
        }
        if (fDistanceAllowed > 0.0f) {
            Asura_AVector3 xStep = xMovement * fDistanceAllowed;
            m_xCentreOfMass += xStep;
            fDistanceToMove -= fDistanceAllowed;
        }
        if (fDistanceToMove < 1e-04f)
            break;
        m_bHasHitSomething = true;
        if (!uNumberOfCollisions)
            break;
        unsigned int uBest = 0;
        for (unsigned int i = 0; i < uNumberOfCollisions; i++) {
            const Asura_Physics_CollisionData &xData = axCollisionData[i];
            if (xData.m_uPolyID != 0xFFFFFFFF) {
                AddEnvironmentCollisionReport(xData.m_uPolyID, xData.m_xNormal);
                UnlinkFromRestFrame();
            }
            if (!xData.m_bIsEdge && axCollisionData[uBest].m_bIsEdge) {
                uBest = i;
            } else if (axCollisionData[uBest].m_xNormal * xMovement > xData.m_xNormal * xMovement &&
                       xData.m_bIsEdge == axCollisionData[uBest].m_bIsEdge) {
                uBest = i;
            }
        }
        const Asura_Physics_CollisionData &xBest = axCollisionData[uBest];
        Asura_AVector3 xNormal(xBest.m_xNormal);
        const Asura_AVector3 &xGravity = GetGravityDirection();
        float fNormalDotGravity = xNormal * xGravity;
        if (pxHitInstance && pxHitInstance->GetActorsSlideOffMe() && fNormalDotGravity < -0.70710677f) {
            Asura_AVector3 xGravityForce = xGravity * (xGravity * m_xForceEffect);
            Asura_AVector3 xLateralForce = m_xForceEffect - xGravityForce;
            if (xLateralForce.MagnitudeSquared() >= 0.025f * 0.025f) {
                xMovement = xLateralForce;
                xMovement.Normalise();
                fNormalDotGravity = 0.0f;
                bSlidOff = true;
            } else {
                Asura_AVector3 xAway = GetCentreOfMass() - pxHitInstance->GetCentreOfMass();
                xAway = xAway - xNormal * (xAway * xNormal);
                if (xAway.NormaliseReturningMagnitude() > 0.0f) {
                    xMovement = xAway;
                    fNormalDotGravity = 0.0f;
                    bSlidOff = true;
                }
            }
            if (bSlidOff) {
                Asura_AVector3 xAlongGravity = xGravity * (xGravity * m_xJumpVelocity);
                Asura_AVector3 xLateral = m_xJumpVelocity - xAlongGravity;
                if (xAlongGravity.MagnitudeSquared() > 100.0f) {
                    xAlongGravity.Normalise();
                    xAlongGravity *= 10.0f;
                    m_xJumpVelocity = xLateral + xAlongGravity;
                }
            }
        }
        bool bIsFloor = false;
        if (xBest.m_bIsEdge) {
            if (m_eCollisionProxy != COLLISION_PROXY_OBB || uNumberOfCollisions != 1) {
                unsigned int uFlags = xBest.m_uPolyFlags;
                for (unsigned int i = 0; i < uNumberOfCollisions; i++) {
                    if (axCollisionData[i].m_bIsEdge)
                        uFlags &= axCollisionData[i].m_uPolyFlags;
                }
                bIsFloor = (uFlags >> 4) & 1;
            }
        } else {
            bIsFloor = (xBest.m_uPolyFlags >> 4) & 1;
        }
        float fFloorLimit = xBest.m_bIsEdge ? -0.9848f : -0.70710677f;
        if (bIsFloor || fNormalDotGravity < fFloorLimit) {
            m_bIsInContactWithFloor = true;
            m_bIsSupported = true;
            m_xJumpVelocity.Zero();
        }
        if (m_bIsInContactWithFloor) {
            Asura_AVector3 xGravityForce = xGravity * (xGravity * m_xForceEffect);
            Asura_AVector3 xLateralForce = m_xForceEffect - xGravityForce;
            if (xLateralForce.MagnitudeSquared() < 3.1999997e-07f)
                break;
        }
        if (bIsFloor && fNormalDotGravity < 0.70710677f && fNormalDotGravity > -0.70710677f) {
            Asura_AVector3 xAlongGravity = xGravity * (xGravity * xMovement);
            Asura_AVector3 xLateral = xMovement - xAlongGravity;
            Asura_AVector3 xDown = xGravity * -30.0f;
            xMovement = xLateral + xDown;
            xMovement.Normalise();
        }
        float fInto = -xMovement * xNormal;
        if (fInto > 0.0f) {
            Asura_AVector3 xPushOut = xNormal * fInto * 1.01f;
            m_xJumpVelocity -= xNormal * (m_xJumpVelocity * xNormal);
            if (bMovingAlongGravity && !m_bIsSupported) {
                float fDot = m_xJumpVelocity * GetGravityDirection();
                if (fDot >= 0.0f && fDot < 0.001f) {
                    m_bIsSupported = true;
                    m_xJumpVelocity.Zero();
                }
            }
            xMovement += xPushOut;
            if (GetActorShouldTreatSteepSlopesAsVertical()) {
                bool bSteep = false;
                if (fNormalDotGravity < 0.0f && fNormalDotGravity > -0.70710677f && !bIsFloor)
                    bSteep = true;
                if (bSteep && xMovement * xGravity < 0.0f) {
                    xMovement -= xPushOut;
                    xNormal -= xGravity * fNormalDotGravity;
                    if (xNormal.NormaliseReturningMagnitude() > 0.01f)
                        xMovement -= xNormal * (1.01f * (xMovement * xNormal));
                    else
                        break;
                }
            }
        }
        float fRemaining = xMovement.NormaliseReturningMagnitude();
        if (fRemaining < 1e-05f)
            break;
        if (!GetActorIsSuperSlidy() && !bIsFloor)
            fDistanceToMove *= fRemaining;
    }
    m_xLinearVelocity = m_xCentreOfMass - m_xPreviousCentreOfMass;
    if (bSlidOff) {
        m_bIsSupported = false;
        m_bIsInContactWithFloor = false;
    } else if (m_bHasHitSomething && bMovingAlongGravity && !m_bIsSupported) {
        float fDot = m_xLinearVelocity * GetGravityDirection();
        if (fDot >= 0.0f && fDot < 0.001f) {
            m_bIsSupported = true;
            m_xJumpVelocity.Zero();
        }
    }
    if (GetActorMoveAsVehicle()) {
        float fRadius = Asura_Maths::Max(GetDefinition()->GetOBBHalfExtentsX(), GetDefinition()->GetOBBHalfExtentsZ());
        const Asura_AVector3 &xGravity = GetGravityDirection();
        m_xLinearVelocity = xGravity * 0.005f;
        m_xCentreOfMass += xGravity * 0.01f;
        SetCollisionTestAABB(true);
        TestForNewContacts_ObjectVertices();
        TestForNewContacts_EnvironmentVertices();
        TestForNewContacts_Edges();
        CalculateAllCollisionResponses(false);
        m_xContactClusterList.Reset();
        m_xCentreOfMass -= xGravity * 0.011f;
        SetCollisionTestAABB(false);
        m_xAngularVelocity = m_xAngularVelocity - xGravity * (m_xAngularVelocity * xGravity);
        Asura_AVector3 xTurn(m_xAngularVelocity);
        float fExcess = xTurn.NormaliseReturningMagnitude() - 0.0001f * fRadius;
        if (fExcess > 0.0f) {
            xTurn *= fExcess * Asura_Maths::Max(1.0f, fRadius * fRadius);
            Asura_AMatrix3x3 xDelta;
            xDelta.Tilde(xTurn);
            xDelta = m_xInstanceOrientation * xDelta;
            m_xInstanceOrientation.Add(xDelta);
            m_xInstanceOrientation.Orthogonalise();
        }
        m_xAngularVelocity *= 0.6f;
        HandleOrientationConstraints();
        CalculateWorldInvInertiaTensor();
    } else {
        SetCollisionTestAABB(false);
    }
}
#pragma dont_inline reset

#pragma dont_inline on
// New orientation about the instance position. Centre of mass follows (keeping the step's movement); test box and
// vertices rebuilt. Static body -> tells the physics system; externally controlled -> wakes.
void Asura_Physics_RigidBodyInstance::SetOrientation(const Asura_AMatrix3x3 &xNewOrientation)
{
    if (IsStatic())
        Asura_Physics_System::NotifyOfChangeToStaticObjects();
    else if (IsExternallyControlled())
        WakeUp();
    CalculateRenderingPosition();
    m_xInstanceOrientation = xNewOrientation;
    CalculateWorldInvInertiaTensor();
    if (m_pxDefinition) {
        Asura_AVector3 xOldOffset = m_xPreviousCentreOfMass - m_xCentreOfMass;
        m_xCentreOfMass = m_xInstancePosition + m_pxDefinition->GetOBBCentreOffset() * m_xInstanceOrientation;
        m_xPreviousCentreOfMass = xOldOffset + m_xCentreOfMass;
        SetCollisionTestAABB(false);
        unsigned int uNumberOfVertices = m_pxDefinition->m_pxObjectMesh->GetNumberOfVertices();
        for (unsigned int i = 0; i < uNumberOfVertices; i++)
            m_pxObjectVertexPrevPosition[i] = m_pxObjectVertexPosition[i];
        m_bPrevPositionValid = true;
    }
}
#pragma dont_inline reset

// Moves the instance. Externally controlled bodies wake; others drop their cached contacts and pairings.
void Asura_Physics_RigidBodyInstance::SetPosition(const Asura_AVector3 &xNewPosition)
{
    if (m_bStatic)
        Asura_Physics_System::NotifyOfChangeToStaticObjects();
    if (!IsExternallyControlled()) {
        FlushCachedData();
        Asura_Physics_Pairing::RemovePairingsUsingInstance(this);
    } else {
        WakeUp();
    }
    m_xInstancePosition = xNewPosition;
    if (m_pxDefinition) {
        m_xPreviousCentreOfMass = m_xCentreOfMass;
        m_xCentreOfMass = m_xInstancePosition + m_pxDefinition->GetOBBCentreOffset() * m_xInstanceOrientation;
        unsigned int uNumberOfVertices = m_pxDefinition->m_pxObjectMesh->GetNumberOfVertices();
        for (unsigned int i = 0; i < uNumberOfVertices; i++)
            m_pxObjectVertexPrevPosition[i] = m_pxObjectVertexPosition[i];
        m_bPrevPositionValid = true;
        SetCollisionTestAABB(false);
    }
}

// As SetPosition, without any movement from the old position.
void Asura_Physics_RigidBodyInstance::TeleportTo(const Asura_AVector3 &xNewPosition)
{
    if (m_xInstancePosition == xNewPosition)
        return;
    if (m_bStatic)
        Asura_Physics_System::NotifyOfChangeToStaticObjects();
    if (!IsExternallyControlled()) {
        FlushCachedData();
        Asura_Physics_Pairing::RemovePairingsUsingInstance(this);
    } else {
        WakeUp();
    }
    m_xInstancePosition = xNewPosition;
    if (m_pxDefinition) {
        m_xCentreOfMass = m_xInstancePosition + m_pxDefinition->GetOBBCentreOffset() * m_xInstanceOrientation;
        m_xPreviousCentreOfMass = m_xCentreOfMass;
        m_bPrevPositionValid = false;
        SetCollisionTestAABB(false);
        unsigned int uNumberOfVertices = m_pxDefinition->m_pxObjectMesh->GetNumberOfVertices();
        for (unsigned int i = 0; i < uNumberOfVertices; i++)
            m_pxObjectVertexPrevPosition[i] = m_pxObjectVertexPosition[i];
        m_bPrevPositionValid = true;
    }
}

bool Asura_Physics_RigidBodyInstance::HasContacts() const
{
    return false;
}

// Finds the new contacts for the body's proxy and resolves them (all at once for a vehicle).
void Asura_Physics_RigidBodyInstance::TestForNewContacts()
{
    SetCollisionTestAABB(true);
    if (m_eCollisionProxy < COLLISION_PROXY_SPHERE || m_eCollisionProxy > COLLISION_PROXY_SPHERESTACK) {
        TestForNewContacts_ObjectVertices();
        TestForNewContacts_EnvironmentVertices();
        TestForNewContacts_Edges();
    } else {
        TestForNewContacts_SphereStack();
    }
    const Asura_Physics_ContactCluster *pxCluster = m_xContactClusterList.GetFirstCluster();
    if (pxCluster) {
        if (m_bActor_MoveAsVehicle) {
            CalculateAllCollisionResponses(false);
        } else {
            for (; pxCluster; pxCluster = pxCluster->GetNextCluster())
                CalculateCollisionResponses(pxCluster, false);
        }
        RelaxPositionConstraints();
    }
}

#pragma dont_inline on
// Sphere contacts against the cached faces and edges. A sphere stack also casts its long axis from the centre of mass
// against each face.
void Asura_Physics_RigidBodyInstance::TestForNewContacts_SphereStack()
{
    Asura_Physics_SphereGroup xSphereStack(*this);
    float fSphereRadius = xSphereStack.GetSphereRadius();
    float fSphereRadiusSquared = fSphereRadius * fSphereRadius;
    bool bIsStack = xSphereStack.GetNumberOfSpheres() > 1;
    Asura_AVector3 xAxis;
    xAxis.Zero();
    float fHalfLength = 0.0f;
    if (bIsStack) {
        fHalfLength = GetHalfExtents().GetX();
        float fY = GetHalfExtents().GetY();
        float fZ = GetHalfExtents().GetZ();
        if (fHalfLength > fY) {
            if (fHalfLength > fZ) {
                xAxis.SetX(1.0f);
            } else {
                xAxis.SetZ(1.0f);
                fHalfLength = fZ;
            }
        } else if (fY > fZ) {
            xAxis.SetY(1.0f);
            fHalfLength = fY;
        } else {
            xAxis.SetZ(1.0f);
            fHalfLength = fZ;
        }
        xAxis = xAxis * GetOrientation();
    }
    for (const Asura_Physics_EnvironmentCache_Face *pxFace = m_xEnvironmentCache.GetFaceList(); pxFace;
         pxFace = pxFace->m_pxNext) {
        const Asura_AVector3 &xVertex0 = Asura_Physics_Environment::GetFaceVertex(pxFace->m_uFaceID, 0);
        const Asura_AVector3 &xVertex1 = Asura_Physics_Environment::GetFaceVertex(pxFace->m_uFaceID, 1);
        const Asura_AVector3 &xVertex2 = Asura_Physics_Environment::GetFaceVertex(pxFace->m_uFaceID, 2);
        Asura_AVector3 xNormal = (xVertex1 - xVertex0) ^ (xVertex2 - xVertex0);
        xNormal.Normalise();
        for (unsigned int i = 0; i < xSphereStack.GetNumberOfSpheres(); i++) {
            bool bFrontFacing;
            float fLambda;
            if (Asura_Physics_System::RayIntersectsTri(xSphereStack.GetSphereCentres()[i], -xNormal, xVertex0, xVertex1,
                                                       xVertex2, bFrontFacing, fLambda, 0.0f)) {
                if (fLambda >= 0.0f && bFrontFacing) {
                    float fPenetration = fSphereRadius - fLambda;
                    if (fPenetration > 0.0f) {
                        const float &fDistance = fLambda;
                        Asura_AVector3 xContact = xSphereStack.GetSphereCentres()[i] - xNormal * fDistance;
                        AddEnvironmentCollisionReport(pxFace->m_uFaceID, xNormal);
                        AddContactPosition(xContact, xNormal, fPenetration);
                    }
                }
            }
        }
        bool bFrontFacing;
        float fLambda;
        if (bIsStack && Asura_Physics_System::RayIntersectsTri(m_xCentreOfMass, xAxis, xVertex0, xVertex1, xVertex2,
                                                              bFrontFacing, fLambda, 0.0f)) {
            if (fLambda >= 0.0f && bFrontFacing) {
                float fPenetration = fHalfLength - fLambda;
                if (fPenetration > 0.0f) {
                    const float &fDistance = fLambda;
                    Asura_AVector3 xContact = m_xCentreOfMass + xAxis * fDistance;
                    AddEnvironmentCollisionReport(pxFace->m_uFaceID, -xAxis);
                    AddContactPosition(xContact, -xAxis, fPenetration);
                }
            } else if (fLambda < 0.0f && !bFrontFacing) {
                float fPenetration = fHalfLength + fLambda;
                if (fPenetration > 0.0f) {
                    const float &fDistance = fLambda;
                    Asura_AVector3 xContact = m_xCentreOfMass + xAxis * fDistance;
                    AddEnvironmentCollisionReport(pxFace->m_uFaceID, xAxis);
                    AddContactPosition(xContact, xAxis, fPenetration);
                }
            }
        }
    }
    for (const Asura_Physics_EnvironmentCache_Edge *pxEdge = m_xEnvironmentCache.GetEdgeList(); pxEdge;
         pxEdge = pxEdge->m_pxNext) {
        const Asura_AVector3 &xEdgeStart = Asura_Physics_Environment::GetVertex(pxEdge->m_uEdgeVertex0ID);
        const Asura_AVector3 &xEdgeEnd = Asura_Physics_Environment::GetVertex(pxEdge->m_uEdgeVertex1ID);
        for (unsigned int i = 0; i < xSphereStack.GetNumberOfSpheres(); i++) {
            Asura_AVector3 xNearest;
            Asura_AVector3 xCentre(xSphereStack.GetSphereCentres()[i]);
            Asura_Maths::GetNearestPointOnLineSegment(xEdgeStart, xEdgeEnd, xCentre, xNearest);
            Asura_AVector3 xToCentre = xCentre - xNearest;
            float fDistanceSquared = xToCentre.MagnitudeSquared();
            if (fDistanceSquared > 0.0f && fDistanceSquared < fSphereRadiusSquared) {
                float fDistance = xToCentre.NormaliseReturningMagnitude();
                AddContactPosition(xNearest, xToCentre, fSphereRadius - fDistance);
            }
        }
    }
}
#pragma dont_inline reset

#pragma dont_inline on
// Body vertices vs the cached faces in the test box. A vertex facing into a face is traced along its step (twice its
// length, from the previous position) or, failing that, from the mesh centre; a hit is a contact at the face's
// penetration depth.
void Asura_Physics_RigidBodyInstance::TestForNewContacts_ObjectVertices()
{
    const Asura_Physics_EnvironmentCache_Face *pxFace = m_xEnvironmentCache.GetFaceList();
    if (!pxFace)
        return;
    while (pxFace) {
        const Asura_AVector3 &xVertex0 = Asura_Physics_Environment::GetFaceVertex(pxFace->m_uFaceID, 0);
        const Asura_AVector3 &xVertex1 = Asura_Physics_Environment::GetFaceVertex(pxFace->m_uFaceID, 1);
        const Asura_AVector3 &xVertex2 = Asura_Physics_Environment::GetFaceVertex(pxFace->m_uFaceID, 2);
        if (!Asura_Physics_Environment::DoesFaceIntersectAABB(xVertex0, xVertex1, xVertex2, m_xBoundingBox)) {
            pxFace = pxFace->m_pxNext;
            continue;
        }
        {
            Asura_AVector3 xNormal = (xVertex1 - xVertex0) ^ (xVertex2 - xVertex0);
            xNormal.Normalise();
            for (unsigned int u = 0; u < m_pxDefinition->m_pxObjectMesh->GetNumberOfVertices(); u++) {
                Asura_AVector3 xVertexNormal = m_pxDefinition->m_pxObjectMesh->GetVertexNormal(u) * m_xInstanceOrientation;
                if (xVertexNormal * xNormal < -0.1f) {
                    const Asura_AVector3 &xVertex = m_pxObjectVertexPosition[u];
                    Asura_AVector3 xStart(m_pxObjectVertexPrevPosition[u]);
                    Asura_AVector3 xStep = xVertex - xStart;
                    xStart -= xStep;
                    float fLength = 2.0f * xStep.NormaliseReturningMagnitude();
                    bool bFrontFacing;
                    float fLambda;
                    float fDepth;
                    if (0.0f != fLength && (fDepth = -(xVertex - xVertex0) * xNormal) >= 0.0f &&
                        Asura_Physics_System::RayIntersectsTri(xStart, xStep, xVertex0, xVertex1, xVertex2, bFrontFacing,
                                                               fLambda, 0.0f) &&
                        bFrontFacing && fLambda >= 0.0f && fLambda <= fLength) {
                        Asura_AVector3 xContact(xVertex);
                        AddEnvironmentCollisionReport(pxFace->m_uFaceID, xNormal);
                        AddContactPosition(xContact, xNormal, fDepth);
                    } else {
                        const Asura_AVector3 &xPosition = m_pxObjectVertexPosition[u];
                        float fPenetration = -(xPosition - xVertex0) * xNormal;
                        if (fPenetration >= 0.0f) {
                            const Asura_AVector3 &xCentre = GetCollisionMeshCentre();
                            Asura_AVector3 xRay = xPosition - xCentre;
                            float fRayLength = xRay.NormaliseReturningMagnitude();
                            if (0.0f != fRayLength &&
                                Asura_Physics_System::RayIntersectsTri(xCentre, xRay, xVertex0, xVertex1, xVertex2,
                                                                       bFrontFacing, fLambda, 0.0f) &&
                                bFrontFacing && fLambda >= 0.0f && fLambda <= fRayLength) {
                                Asura_AVector3 xContact(xPosition);
                                AddEnvironmentCollisionReport(pxFace->m_uFaceID, xNormal);
                                AddContactPosition(xContact, xNormal, fPenetration);
                            }
                        }
                    }
                }
            }
        }
        pxFace = pxFace->m_pxNext;
    }
}
#pragma dont_inline reset

// Body edges vs the cached environment edges in the test box. An environment edge through the triangle of a body edge
// and the centre of mass, with a positive gap along their common normal (turned away from the body edge's outward
// normal), is a contact on the body edge.
void Asura_Physics_RigidBodyInstance::TestForNewContacts_Edges()
{
    Asura_AVector3 xCentre(m_xCentreOfMass);
    const Asura_Physics_RigidBody_ObjectMesh *pxObjectMesh = m_pxDefinition->m_pxObjectMesh;
    for (unsigned int u = 0; u < pxObjectMesh->GetNumberOfEdges(); u++) {
        const Asura_Physics_RigidBody_ObjectEdge &xObjectEdge = pxObjectMesh->GetEdge(u);
        const Asura_AVector3 &xObjectStart = m_pxObjectVertexPosition[xObjectEdge.GetFirstVertexIndex()];
        const Asura_AVector3 &xObjectEnd = m_pxObjectVertexPosition[xObjectEdge.GetSecondVertexIndex()];
        const Asura_Physics_EnvironmentCache_Edge *pxEdge = m_xEnvironmentCache.GetEdgeList();
        while (pxEdge) {
            const Asura_AVector3 &xEdgeStart = Asura_Physics_Environment::GetVertex(pxEdge->m_uEdgeVertex0ID);
            const Asura_AVector3 &xEdgeEnd = Asura_Physics_Environment::GetVertex(pxEdge->m_uEdgeVertex1ID);
            if (!Asura_Physics_Environment::DoesEdgeIntersectAABB(xEdgeStart, xEdgeEnd, m_xBoundingBox)) {
                pxEdge = pxEdge->m_pxNext;
                continue;
            }
            Asura_AVector3 xEdgeDirection = xEdgeEnd - xEdgeStart;
            float fEdgeLength = xEdgeDirection.NormaliseReturningMagnitude();
            bool bFrontFacing;
            float fLambda;
            if (Asura_Physics_System::RayIntersectsTri(xEdgeStart, xEdgeDirection, xObjectStart, xObjectEnd, xCentre,
                                                       bFrontFacing, fLambda, 0.0f)) {
                if (fLambda >= 0.0f && fLambda <= fEdgeLength) {
                    float fObjectParameter;
                    float fEdgeParameter;
                    if (Asura_Physics_System::SmallestVectorBetweenTwoLines(xObjectStart, xObjectEnd, xEdgeStart, xEdgeEnd,
                                                                            fObjectParameter, fEdgeParameter)) {
                        Asura_AVector3 xOnEdge = xEdgeStart + (xEdgeEnd - xEdgeStart) * fEdgeParameter;
                        Asura_AVector3 xOnObject = xObjectStart + (xObjectEnd - xObjectStart) * fObjectParameter;
                        Asura_AVector3 xNormal = (xEdgeEnd - xEdgeStart) ^ (xObjectEnd - xObjectStart);
                        xNormal.Normalise();
                        Asura_AVector3 xEdgeNormal = xObjectEdge.GetNormal() * m_xInstanceOrientation;
                        if (xNormal * xEdgeNormal > 0.0f)
                            xNormal = -xNormal;
                        float fPenetration = (xOnEdge - xOnObject) * xNormal;
                        if (fPenetration > 0.0f)
                            AddContactPosition(xOnObject, xNormal, fPenetration);
                    }
                }
            }
            pxEdge = pxEdge->m_pxNext;
        }
    }
}

// A corner of one of the body's faces, in world space.
inline const Asura_AVector3 Asura_Physics_RigidBodyInstance::GetPositionOnInstanceFace(unsigned int uFace, unsigned int uVertex)
{
    return m_pxObjectVertexPosition[GetDefinition()->m_pxObjectMesh->GetVertexIndexOnFace(uFace, uVertex)];
}

// A face's normal, in world space.
inline void Asura_Physics_RigidBodyInstance::GetInstanceFaceNormal(Asura_AVector3 &xNormal, const unsigned int uFace)
{
    xNormal = GetDefinition()->m_pxObjectMesh->GetFaceNormal(uFace) * m_xInstanceOrientation;
}

// Cached environment vertices inside the test box and behind every body face: contact at the vertex along the nearest
// face's inward normal.
void Asura_Physics_RigidBodyInstance::TestForNewContacts_EnvironmentVertices()
{
    const Asura_Physics_EnvironmentCache_Vertex *pxVertex = m_xEnvironmentCache.GetVertexList();
    const Asura_Physics_RigidBody_ObjectMesh *pxMesh = m_pxDefinition->m_pxObjectMesh;
    while (pxVertex) {
        const Asura_AVector3 &xVertex = Asura_Physics_Environment::GetVertex(pxVertex->m_uVertexID);
        if (!m_xBoundingBox.Contains(*(const Asura_Vector_3 *)&xVertex)) {
            pxVertex = pxVertex->m_pxNext;
            continue;
        }
        bool bPenetration = true;
        float fPenetration = 1e+30f;
        unsigned int uNearestFace = 0;
        for (unsigned int i = 0; i < pxMesh->GetNumberOfFaces(); i++) {
            Asura_AVector3 xFaceNormal;
            GetInstanceFaceNormal(xFaceNormal, i);
            Asura_AVector3 xFaceVertex = GetPositionOnInstanceFace(i, 0);
            float fLeastPenetration = (xFaceVertex - xVertex) * xFaceNormal;
            if (fLeastPenetration < 0.0f) {
                bPenetration = false;
                break;
            }
            if (fPenetration > fLeastPenetration) {
                fPenetration = fLeastPenetration;
                uNearestFace = i;
            }
        }
        if (bPenetration) {
            Asura_AVector3 xFaceNormal;
            GetInstanceFaceNormal(xFaceNormal, uNearestFace);
            Asura_AVector3 xContact(xVertex);
            AddContactPosition(xContact, -xFaceNormal, fPenetration);
        }
        pxVertex = pxVertex->m_pxNext;
    }
}

#pragma dont_inline on
// Impulses for one contact cluster (up to 15 points). Each point's normal velocity is brought to the bounce velocity
// over ten passes (one for a single point); then friction from the average contact point and a cut in spin about the
// normal. Tiny velocities zeroed. Plain actors are left alone.
void Asura_Physics_RigidBodyInstance::CalculateCollisionResponses(const Asura_Physics_ContactCluster *pxCluster,
                                                                  bool bInelastic)
{
    if (IsActor() && !GetActorMoveAsVehicle())
        return;
    Asura_AVector3 xCentre;
    if (IsActor() && GetActorMoveAsVehicle()) {
        CalculateRenderingPosition();
        xCentre = m_xInstancePosition;
    } else {
        xCentre = m_xCentreOfMass;
    }
    float fFrictionScale = Asura_Maths::Min(m_fFriction, 1.0f);
    const Asura_AVector3 &xNormal = pxCluster->GetContactNormal();
    unsigned int uNumberOfContacts = Asura_Maths::Min(pxCluster->GetNumberOfContacts(), 15u);
    VelocityContact axContacts[15];
    Asura_AVector3 xAverageContact;
    xAverageContact.Zero();
    float fNumberColliding = 0.0f;
    float fTotalImpulse = 0.0f;
    Asura_AMatrix3x3 xInvInertiaTensor(GetInvInertiaTensorDiagonal());
    for (unsigned int i = 0; i < uNumberOfContacts; i++) {
        VelocityContact &xContact = axContacts[i];
        xContact.m_xRel = pxCluster->GetContactPosition(i) - xCentre;
        Asura_AVector3 xAngular = xContact.m_xRel ^ xNormal;
        xAngular = xAngular * xInvInertiaTensor;
        xAngular = xAngular ^ xContact.m_xRel;
        float fDenominator = GetInvMass(true) + xAngular * xNormal;
        xContact.m_fInvNormalDenom = fDenominator;
        if (0.0f != fDenominator)
            xContact.m_fInvNormalDenom = 1.0f / xContact.m_fInvNormalDenom;
        Asura_AVector3 xVelocity;
        CalculateVelocityOfRelativePointOnBody(xContact.m_xRel, xVelocity);
        float fNormalSpeed = xVelocity * xNormal;
        if (fNormalSpeed < 0.0f) {
            float fElasticity = bInelastic ? 0.0f : GetElasticity();
            if (fNormalSpeed > -0.01f)
                fElasticity = 0.0f;
            xContact.m_fRequiredNormalSpeed = -fNormalSpeed * fElasticity;
            fTotalImpulse += xContact.m_fInvNormalDenom * (-fNormalSpeed * (1.0f + fElasticity));
            xAverageContact += pxCluster->GetContactPosition(i);
            fNumberColliding += 1.0f;
        } else {
            xContact.m_fRequiredNormalSpeed = fNormalSpeed;
        }
    }
    unsigned int uNumberOfPasses = 10;
    if (uNumberOfContacts == 1)
        uNumberOfPasses = 1;
    for (unsigned int uPass = 0; uPass < uNumberOfPasses; uPass++) {
        for (unsigned int i = 0; i < uNumberOfContacts; i++) {
            VelocityContact &xContact = axContacts[i];
            Asura_AVector3 xVelocity;
            CalculateVelocityOfRelativePointOnBody(xContact.m_xRel, xVelocity);
            float fNormalSpeed = xVelocity * xNormal;
            if (xContact.m_fInvNormalDenom > 0.0f) {
                float fDelta = xContact.m_fRequiredNormalSpeed - fNormalSpeed;
                Asura_AVector3 xImpulse = xNormal * (fDelta * xContact.m_fInvNormalDenom);
                ApplyImpulseAtRelativePosition(xContact.m_xRel, xImpulse);
            }
        }
    }
    if (m_xAngularVelocity.Magnitude() < 0.0001f)
        m_xAngularVelocity.Zero();
    if (0.0f != fNumberColliding) {
        xAverageContact /= fNumberColliding;
        fTotalImpulse /= fNumberColliding;
        Asura_AVector3 xVelocity = CalculateVelocityOfPointOnBody(xAverageContact);
        Asura_AVector3 xRel = xAverageContact - xCentre;
        Asura_AVector3 xTangent = xVelocity - xNormal * (xVelocity * xNormal);
        float fTangentSpeed = xTangent.NormaliseReturningMagnitude();
        if (fTangentSpeed > 0.0001f) {
            Asura_AVector3 xAngular = xRel ^ xTangent;
            xAngular = xAngular * xInvInertiaTensor;
            xAngular = xAngular ^ xRel;
            float fImpulse = fTangentSpeed / (GetInvMass(true) + xAngular * xTangent);
            fImpulse = Asura_Maths::Min(fImpulse, Asura_Maths::Abs(fTotalImpulse) * GetFriction());
            Asura_AVector3 xImpulse = -xTangent * fImpulse;
            ApplyImpulseAtRelativePosition(xRel, xImpulse);
            m_xAngularVelocity =
                m_xAngularVelocity - xNormal * (0.1f * (fFrictionScale * (m_xAngularVelocity * xNormal)));
        }
    }
    if (m_xAngularVelocity.Magnitude() < 0.0001f)
        m_xAngularVelocity.Zero();
    if (m_xLinearVelocity.Magnitude() < 0.0001f)
        m_xLinearVelocity.Zero();
}
#pragma dont_inline reset

// Impulses for every contact of every cluster at once (up to 50); each point brought to its bounce velocity along its
// normal over ten passes (one for a single point). Tiny velocities zeroed. Plain actors are left alone.
void Asura_Physics_RigidBodyInstance::CalculateAllCollisionResponses(bool bInelastic)
{
    if (IsActor() && !GetActorMoveAsVehicle())
        return;
    Asura_AVector3 xCentre;
    if (IsActor() && GetActorMoveAsVehicle()) {
        CalculateRenderingPosition();
        xCentre = m_xInstancePosition;
    } else {
        xCentre = m_xCentreOfMass;
    }
    VelocityContact axContacts[50];
    unsigned int uNumberOfContacts = 0;
    for (const Asura_Physics_ContactCluster *pxCluster = m_xContactClusterList.GetFirstCluster(); pxCluster;
         pxCluster = pxCluster->GetNextCluster()) {
        Asura_AMatrix3x3 xInvInertiaTensor(GetInvInertiaTensorDiagonal());
        const Asura_AVector3 &xNormal = pxCluster->GetContactNormal();
        unsigned int uClusterContacts = pxCluster->GetNumberOfContacts();
        for (unsigned int i = 0; i < uClusterContacts; i++) {
            unsigned int uIndex = i + uNumberOfContacts;
            if (uIndex >= 50) {
                uNumberOfContacts = 50;
                break;
            }
            VelocityContact &xContact = axContacts[uIndex];
            xContact.m_xNormal = xNormal;
            xContact.m_xRel = pxCluster->GetContactPosition(i) - xCentre;
            Asura_AVector3 xAngular = xContact.m_xRel ^ xNormal;
            xAngular = xAngular * xInvInertiaTensor;
            xAngular = xAngular ^ xContact.m_xRel;
            float fDenominator = GetInvMass(true) + xAngular * xNormal;
            xContact.m_fInvNormalDenom = fDenominator;
            if (0.0f != fDenominator)
                xContact.m_fInvNormalDenom = 1.0f / xContact.m_fInvNormalDenom;
            Asura_AVector3 xVelocity;
            CalculateVelocityOfRelativePointOnBody(xContact.m_xRel, xVelocity);
            float fNormalSpeed = xVelocity * xNormal;
            if (fNormalSpeed < 0.0f) {
                float fElasticity = bInelastic ? 0.0f : GetElasticity();
                if (fNormalSpeed > -0.01f)
                    fElasticity = 0.0f;
                xContact.m_fRequiredNormalSpeed = -fNormalSpeed * fElasticity;
            } else {
                xContact.m_fRequiredNormalSpeed = fNormalSpeed;
            }
        }
        if (uNumberOfContacts >= 50)
            break;
        uNumberOfContacts += pxCluster->GetNumberOfContacts();
    }
    unsigned int uNumberOfPasses = 10;
    if (uNumberOfContacts == 1)
        uNumberOfPasses = 1;
    for (unsigned int uPass = 0; uPass < uNumberOfPasses; uPass++) {
        for (unsigned int i = 0; i < uNumberOfContacts; i++) {
            VelocityContact &xContact = axContacts[i];
            Asura_AVector3 xVelocity;
            CalculateVelocityOfRelativePointOnBody(xContact.m_xRel, xVelocity);
            float fNormalSpeed = xVelocity * xContact.m_xNormal;
            if (xContact.m_fInvNormalDenom > 0.0f) {
                float fDelta = xContact.m_fRequiredNormalSpeed - fNormalSpeed;
                float fImpulse = fDelta * xContact.m_fInvNormalDenom;
                Asura_AVector3 xImpulse = xContact.m_xNormal * fImpulse;
                ApplyImpulseAtRelativePosition(xContact.m_xRel, xImpulse);
            }
        }
    }
    if (m_xAngularVelocity.Magnitude() < 0.0001f)
        m_xAngularVelocity.Zero();
    if (m_xLinearVelocity.Magnitude() < 0.0001f)
        m_xLinearVelocity.Zero();
}

// Pushes the centre of mass out along each cluster's normal (half the penetration + 0.2 mm), then up to nine more
// passes for an actor or a deep penetration.
void Asura_Physics_RigidBodyInstance::RelaxPositionConstraints()
{
    float fMaxPenetration = 0.0f;
    bool bRelaxed = true;
    for (const Asura_Physics_ContactCluster *pxCluster = m_xContactClusterList.GetFirstCluster(); pxCluster;
         pxCluster = pxCluster->GetNextCluster()) {
        float fPenetration = pxCluster->GetPlanePenetrationConstant() - m_xCentreOfMass * pxCluster->GetContactNormal();
        if (fPenetration > 0.0f) {
            bRelaxed = false;
            Asura_AVector3 xPush = pxCluster->GetContactNormal() * (0.0002f + fPenetration) * 0.5f;
            m_xCentreOfMass += xPush;
            fMaxPenetration = Asura_Maths::Max(fPenetration, fMaxPenetration);
        }
    }
    if (bRelaxed)
        return;
    if (!m_bActor && fMaxPenetration < 0.05f)
        return;
    {
        for (unsigned int uIterations = 9; uIterations; uIterations--) {
            bRelaxed = true;
            for (const Asura_Physics_ContactCluster *pxCluster = m_xContactClusterList.GetFirstCluster(); pxCluster;
                 pxCluster = pxCluster->GetNextCluster()) {
                float fPenetration =
                    pxCluster->GetPlanePenetrationConstant() - m_xCentreOfMass * pxCluster->GetContactNormal();
                if (fPenetration > 0.0f) {
                    bRelaxed = false;
                    Asura_AVector3 xPush = pxCluster->GetContactNormal() * (0.0002f + fPenetration) * 0.5f;
                    m_xCentreOfMass += xPush;
                }
            }
            if (bRelaxed)
                break;
        }
    }
}

// Joins the cluster if the normal matches and there's room: the plane constant takes the deepest point, and a
// position not already held is added.
inline bool Asura_Physics_ContactCluster::AddContactPosition(const Asura_AVector3 &xPosition, const Asura_AVector3 &xNormal,
                                                             const Asura_AVector3 &xBodyPosition, float fPenetration)
{
    if (m_uNumberOfContacts) {
        if (!xNormal.ApproximatelyEquals(m_xNormal, 1e-06f))
            return false;
        if (m_uNumberOfContacts >= 15)
            return false;
    } else {
        m_xNormal = xNormal;
    }
    m_fPlanePenetrationConstant = Asura_Maths::Max(m_fPlanePenetrationConstant, fPenetration + xBodyPosition * m_xNormal);
    bool bNewPosition = true;
    for (unsigned int i = 0; i < m_uNumberOfContacts; i++) {
        if (m_axContactPositions[i].ApproximatelyEquals(xPosition, 1e-06f)) {
            bNewPosition = false;
            break;
        }
    }
    if (bNewPosition)
        m_axContactPositions[m_uNumberOfContacts++] = xPosition;
    return true;
}

// Adds the position to the first cluster that takes it, or to a new cluster at the head of the list.
inline void Asura_Physics_ContactCluster_List::AddContactPosition(const Asura_AVector3 &xPosition,
                                                                  const Asura_AVector3 &xNormal,
                                                                  const Asura_AVector3 &xBodyPosition, float fPenetration)
{
    Asura_Physics_ContactCluster *pxCluster = m_pxClusterHead;
    if (pxCluster) {
        while (pxCluster) {
            if (pxCluster->AddContactPosition(xPosition, xNormal, xBodyPosition, fPenetration))
                return;
            pxCluster = pxCluster->m_pxNextCluster;
        }
        pxCluster = Asura_Physics_ContactCluster::Create();
        pxCluster->AddContactPosition(xPosition, xNormal, xBodyPosition, fPenetration);
        pxCluster->m_pxNextCluster = m_pxClusterHead;
        m_pxClusterHead = pxCluster;
    } else {
        pxCluster = Asura_Physics_ContactCluster::Create();
        pxCluster->AddContactPosition(xPosition, xNormal, xBodyPosition, fPenetration);
        m_pxClusterHead = pxCluster;
    }
}

// A contact of the body: floor contact when the normal is against gravity, and it has hit something.
void Asura_Physics_RigidBodyInstance::AddContactPosition(const Asura_AVector3 &xPosition, const Asura_AVector3 &xNormal,
                                                         float fPenetration)
{
    if (xNormal * GetGravityDirection() < -0.70710677f) {
        m_bIsInContactWithFloor = true;
        m_bIsSupported = true;
    }
    m_bHasHitSomething = true;
    m_xContactClusterList.AddContactPosition(xPosition, xNormal, m_xCentreOfMass, fPenetration);
}

// First physics update of a frame: floor contact becomes last frame's, obstruction flags clear.
void Asura_Physics_RigidBodyInstance::ClearObstructionFlags()
{
    if (Asura_Physics_System::IsFirstUpdateThisFrame()) {
        m_bHasHitSomething = false;
        m_bHasHitAnObject = false;
        m_bIsSupported = false;
        m_bWasInContactWithFloor = m_bIsInContactWithFloor;
        m_bIsInContactWithFloor = false;
    }
}

#pragma dont_inline on

// Axially aligned: keeps the identity orientation. Y-locked: stays upright about its heading. Self-righting: may only
// lean so far from upright.
void Asura_Physics_RigidBodyInstance::HandleOrientationConstraints()
{
    if (m_bAxiallyAligned) {
        m_xInstanceOrientation.Identity();
    } else if (m_bLockYAxisToBeVertical) {
        Asura_AVector3 xUp(0.0f, 1.0f, 0.0f);
        Asura_AVector3 xForward = m_xInstanceOrientation.GetColumn3();
        xForward.SetY(0.0f);
        float fMagnitude = xForward.NormaliseReturningMagnitude();
        Asura_AVector3 xRight;
        if (fMagnitude > 0.0f) {
            xRight = xUp ^ xForward;
        } else {
            xRight = m_xInstanceOrientation.GetColumn1();
            xRight.SetY(0.0f);
            xRight.Normalise();
            xForward = xRight ^ xUp;
        }
        m_xInstanceOrientation.SetColumn1(xRight);
        m_xInstanceOrientation.SetColumn2(xUp);
        m_xInstanceOrientation.SetColumn3(xForward);
    } else if (m_bSelfRighting) {
        Asura_AVector3 xUp(0.0f, 1.0f, 0.0f);
        Asura_AVector3 xCurrentUp = m_xInstanceOrientation.GetColumn2();
        Asura_Quat xQuat;
        xQuat.RotationFromAToB(xUp, xCurrentUp);
        Asura_AMatrix3x3 xUndo;
        xQuat.ToMatrix(xUndo);
        xUndo.Transpose();
        xQuat.x = Asura_Maths::ClampToRange(xQuat.x, -0.1950903f, 0.1950903f);
        xQuat.y = Asura_Maths::ClampToRange(xQuat.y, -0.1950903f, 0.1950903f);
        xQuat.z = Asura_Maths::ClampToRange(xQuat.z, -0.1950903f, 0.1950903f);
        xQuat.w = Asura_Maths::Sqrt(1.0f - (xQuat.x * xQuat.x + xQuat.y * xQuat.y + xQuat.z * xQuat.z));
        Asura_AMatrix3x3 xLimited;
        xQuat.ToMatrix(xLimited);
        m_xInstanceOrientation = m_xInstanceOrientation * xUndo * xLimited;
    }
}
#pragma dont_inline reset

// Broadphase box: the swept vertices (instance position recomputed from the centre of mass), or for a sphere proxy the
// swept centre grown by the radius. The environment cache follows when asked.
void Asura_Physics_RigidBodyInstance::SetCollisionTestAABB(bool bUpdateEnvCache)
{
    m_xBoundingBox.Reset();
    if (GetDefinition()) {
        if (m_eCollisionProxy >= COLLISION_PROXY_SPHERE && m_eCollisionProxy <= COLLISION_PROXY_SPHERESTACK) {
            m_xBoundingBox.Set(Asura_Vector_3(m_xCentreOfMass));
            m_xBoundingBox.Set(Asura_Vector_3(m_xPreviousCentreOfMass));
            m_xBoundingBox.Grow(m_pxDefinition->GetMaximumRadius());
        } else {
            CalculateRenderingPosition();
            unsigned int uNumberOfVertices = m_pxDefinition->m_pxObjectMesh->GetNumberOfVertices();
            for (unsigned int i = 0; i < uNumberOfVertices; i++) {
                m_pxObjectVertexPosition[i] =
                    m_pxDefinition->m_pxObjectMesh->GetVertexPosition(i) * m_xInstanceOrientation + m_xInstancePosition;
                m_xBoundingBox.Set(Asura_Vector_3(m_pxObjectVertexPosition[i]));
                if (m_bPrevPositionValid)
                    m_xBoundingBox.Set(Asura_Vector_3(m_pxObjectVertexPrevPosition[i]));
            }
        }
        if (bUpdateEnvCache)
            m_xEnvironmentCache.Update(m_xBoundingBox, 0.1f);
    }
}

// The instance position from the centre of mass.
void Asura_Physics_RigidBodyInstance::CalculateRenderingPosition() const
{
    if (m_pxDefinition)
        m_xInstancePosition = m_xCentreOfMass - m_pxDefinition->GetOBBCentreOffset() * m_xInstanceOrientation;
}

// Never for a static body; always with a rest frame, an awake partner or under a second motionless.
bool Asura_Physics_RigidBodyInstance::IsWideAwake() const
{
    if (m_bStatic)
        return false;
    if (m_pxRestFrame)
        return true;
    return m_bHasAwakePartner || m_fTimeMotionless < 1.0f;
}

// Barely moving (5 mm and 0.05 rad a step) -> gathers motionless time; once no longer wide awake it sleeps with
// momentum and cached data cleared.
void Asura_Physics_RigidBodyInstance::CheckSleepStatus()
{
    if (m_bAsleep)
        return;
    if ((m_xCentreOfMass - m_xPreviousCentreOfMass).Magnitude() < 0.005f && m_xAngularVelocity.Magnitude() < 0.05f)
        m_fTimeMotionless += Asura_Physics_System::GetTimeSlice();
    else
        m_fTimeMotionless = 0.0f;
    if (!IsWideAwake()) {
        ZeroMomentum();
        FlushCachedData();
        m_bAsleep = true;
    }
}

// The box's projection on an axis: its centre and half extent.
void Asura_Physics_RigidBodyInstance::GetCentreAndHalfExtentAlongAxis(const Asura_AVector3 &xAxis, float &fCentre,
                                                                      float &fHalfExtent) const
{
    fHalfExtent = Asura_Maths::Abs(xAxis * m_xInstanceOrientation.GetColumn1()) * m_pxDefinition->GetOBBHalfExtentsX() +
                  Asura_Maths::Abs(xAxis * m_xInstanceOrientation.GetColumn2()) * m_pxDefinition->GetOBBHalfExtentsY() +
                  Asura_Maths::Abs(xAxis * m_xInstanceOrientation.GetColumn3()) * m_pxDefinition->GetOBBHalfExtentsZ();
    fCentre = m_xCentreOfMass * xAxis;
}

void Asura_Physics_RigidBodyInstance::SetIgnore(bool bIgnore)
{
    m_bIgnore = bIgnore;
    if (bIgnore)
        FlushCachedData();
    if (m_bStatic)
        Asura_Physics_System::NotifyOfChangeToStaticObjects();
}

// Gives the body its own rest frame (leaving any it was linked to), or destroys the one it owns.
void Asura_Physics_RigidBodyInstance::SetUseAsRestFrame(bool bUseAsRestFrame)
{
    if (bUseAsRestFrame) {
        if (!m_bOwnsRestFrame) {
            UnlinkFromRestFrame();
            m_pxRestFrame = Asura_Physics_RestFrame::Create(this);
            m_bOwnsRestFrame = true;
        }
    } else if (m_bOwnsRestFrame) {
        Asura_Physics_RestFrame::Destroy(m_pxRestFrame);
        m_pxRestFrame = 0;
        m_bOwnsRestFrame = false;
    }
}

void Asura_Physics_RigidBodyInstance::LinkToRestFrame(Asura_Physics_RestFrame *pxRestFrame)
{
    if (m_pxRestFrame != pxRestFrame) {
        UnlinkFromRestFrame();
        pxRestFrame->Link();
        m_pxRestFrame = pxRestFrame;
    }
}

void Asura_Physics_RigidBodyInstance::UnlinkFromRestFrame()
{
    if (m_pxRestFrame && !HasOwnRestFrame()) {
        m_pxRestFrame->Unlink();
        m_pxRestFrame = 0;
    }
}

// Carries the body with the rest frame it stands on for this step, then leaves it.
void Asura_Physics_RigidBodyInstance::MoveWithRestFrame()
{
    if (!m_pxRestFrame || HasOwnRestFrame())
        return;
    m_pxRestFrame->TransformPosition(m_xCentreOfMass);
    m_pxRestFrame->TransformOrientation(m_xInstanceOrientation);
    UnlinkFromRestFrame();
}

// Whether the other body (or this one) owns the rest frame this body uses.
bool Asura_Physics_RigidBodyInstance::HasRestFrameFrom(const Asura_Physics_RigidBodyInstance *pxOther) const
{
    if (pxOther == this && m_bOwnsRestFrame)
        return true;
    if (!m_bOwnsRestFrame && m_pxRestFrame && pxOther && pxOther->m_bOwnsRestFrame &&
        pxOther->m_pxRestFrame == m_pxRestFrame)
        return true;
    return false;
}

const Asura_Physics_RestFrame *Asura_Physics_RigidBodyInstance::GetOwnedRestFrame() const
{
    if (m_bOwnsRestFrame)
        return m_pxRestFrame;
    return 0;
}

bool Asura_Physics_RigidBodyInstance::HasMatchingRestFrame(const Asura_Physics_RestFrame *pxRestFrame) const
{
    bool bMatching = false;
    if (pxRestFrame && pxRestFrame == m_pxRestFrame)
        bMatching = true;
    return bMatching;
}

void Asura_Physics_RigidBodyInstance::ClearCollisionReports()
{
    m_pxObjectCollisionReports = 0;
    m_pxEnvironmentCollisionReports = 0;
}

// Records a hit on another body once per body per step (if this body reports object collisions and isn't static).
void Asura_Physics_RigidBodyInstance::AddObjectCollisionReport(const Asura_Physics_RigidBodyInstance *xCollidee)
{
    m_bHasHitSomething = true;
    m_bHasHitAnObject = true;
    bool bReport = false;
    if (m_bReportObjectCollisions && !m_bStatic)
        bReport = true;
    if (!bReport)
        return;
    for (const Asura_Physics_ObjectCollisionReport *pxReport = m_pxObjectCollisionReports; pxReport;
         pxReport = pxReport->m_pxNextReport) {
        if (pxReport->m_iPhysicsHandle == xCollidee->m_iHandle)
            return;
    }
    Asura_Physics_ObjectCollisionReport *pxReport =
        (Asura_Physics_ObjectCollisionReport *)g_xObjectCollisionReportsPool.Allocate();
    if (pxReport) {
        pxReport->m_uEntityGuid = xCollidee->m_uEntityGuid;
        pxReport->m_iPhysicsHandle = xCollidee->m_iHandle;
        pxReport->m_pxNextReport = m_pxObjectCollisionReports;
        m_pxObjectCollisionReports = pxReport;
    }
}

// Records a hit on an environment face once per face per step (if this body reports environment collisions and isn't
// static).
void Asura_Physics_RigidBodyInstance::AddEnvironmentCollisionReport(unsigned int uFaceID, const Asura_AVector3 &xNormal)
{
    m_bHasHitSomething = true;
    bool bReport = false;
    if (m_bReportEnvironmentCollisions && !m_bStatic)
        bReport = true;
    if (!bReport)
        return;
    for (const Asura_Physics_EnvironmentCollisionReport *pxReport = m_pxEnvironmentCollisionReports; pxReport;
         pxReport = pxReport->m_pxNextReport) {
        if (uFaceID == pxReport->m_uFaceID)
            return;
    }
    Asura_Physics_EnvironmentCollisionReport *pxReport =
        (Asura_Physics_EnvironmentCollisionReport *)g_xEnvironmentCollisionReportsPool.Allocate();
    if (pxReport) {
        pxReport->m_uFaceID = uFaceID;
        pxReport->m_xNormal = xNormal;
        pxReport->m_pxNextReport = m_pxEnvironmentCollisionReports;
        m_pxEnvironmentCollisionReports = pxReport;
    }
}

unsigned short Asura_Physics_EnvironmentCollisionReport::GetPolyFlags() const
{
    return Asura_Physics_Environment::GetFaceFlags(m_uFaceID);
}
