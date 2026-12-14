// Physics objects, the game's handle on a rigid body. Each comes from a pooled factory and owns one rigid body
// instance (dynamic, actor, externally controlled or static). Position, orientation, velocities and physical
// properties are forwarded to it, converted between the game's vectors / matrices and the physics system's aligned
// ones.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_MempoolFactory_Template.h"
#include "Asura_Physics_Object.h"
#include "Asura_Physics_RigidBody.h"
#include "Asura_Physics_RigidBodyDefinition.h"
#include "Asura_Physics_System.h"
#include "Asura_AMatrix3x3.h"
#include "Asura_Maths.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// The pool node destructor, defined here as in Asura_Shard_System.cpp.
template <class T> inline Asura_TrackingHandlePool_Node<T>::~Asura_TrackingHandlePool_Node()
{
    delete[] m_pxElementPool;
    delete m_pxHandleList;
    delete m_pxNextNode;
}

inline Asura_Physics_RigidBodyInstance *Asura_Physics_RigidBodyInstance::GetInstancePointer(int iHandle)
{
    return s_xInstancePool.GetPointer(iHandle);
}

inline Asura_AMatrix3x3::Asura_AMatrix3x3(const Asura_Matrix_3x3 &xMatrix)
{
    FromMat3(xMatrix);
}

static unsigned short (*g_pfnDefaultFlagsOfPolysToIgnoreCallback)();

Asura_MempoolFactory_Template<Asura_Physics_Object> Asura_Physics_Object::s_xFactory(16);

// Releases every physics object.
void Asura_Physics_Object::Reset()
{
    s_xFactory.Reset();
}

void Asura_Physics_Object::SetDefaultFlagsOfPolysToIgnoreCallback(unsigned short (*pfnCallback)())
{
    g_pfnDefaultFlagsOfPolysToIgnoreCallback = pfnCallback;
}

// Takes an object from the pool and gives it a rigid body of the type's kind (none for an unknown type), at the origin
// with identity orientation and the default ignored polygon flags.
Asura_Physics_Object *Asura_Physics_Object::Create(ASURA_PHYSICS_OBJECT_TYPE eType)
{
    int iHandle = s_xFactory.CreateInstance();

    if (iHandle == -1)
        return 0;

    Asura_Physics_Object *pxObject = s_xFactory.GetInstancePointer(iHandle);

    pxObject->m_eType = eType;
    pxObject->m_iHandle = iHandle;
    pxObject->m_pxCollisionObject = 0;

    switch (eType) {
    case ASURA_PHYSICS_OBJECT_ACTOR: {
        pxObject->m_iRigidBodyHandle = Asura_Physics_RigidBodyInstance::CreateDynamicInstance();

        Asura_Physics_RigidBodyInstance *pxInstance =
            Asura_Physics_RigidBodyInstance::GetInstancePointer(pxObject->m_iRigidBodyHandle);

        pxInstance->m_bActor = true;
        pxInstance->m_bAxiallyAligned = true;

        pxInstance->m_fFriction = 0.0f;
        break;
    }

    case ASURA_PHYSICS_OBJECT_DYNAMIC:
        pxObject->m_iRigidBodyHandle = Asura_Physics_RigidBodyInstance::CreateDynamicInstance();
        break;

    case ASURA_PHYSICS_OBJECT_EXTERNALCONTROL:
        pxObject->m_iRigidBodyHandle = Asura_Physics_RigidBodyInstance::CreateExternallyControlledInstance();
        break;

    case ASURA_PHYSICS_OBJECT_STATIC:
        pxObject->m_iRigidBodyHandle = Asura_Physics_RigidBodyInstance::CreateStaticInstance();
        break;

    default:
        pxObject->m_iRigidBodyHandle = -1;
        break;
    }

    if (pxObject->m_iRigidBodyHandle != -1)
        pxObject->m_pxRigidBodyInstance =
            Asura_Physics_RigidBodyInstance::GetInstancePointer(pxObject->m_iRigidBodyHandle);
    else
        pxObject->m_pxRigidBodyInstance = 0;

    pxObject->m_pxRigidBodyInstance->SetIgnore(false);

    pxObject->SetPosition(Asura_Maths::ZeroVector3);
    pxObject->SetOrientation(Asura_Maths::IdentityMatrix3x3);

    if (g_pfnDefaultFlagsOfPolysToIgnoreCallback)
        pxObject->SetFlagsOfPolysToIgnore(g_pfnDefaultFlagsOfPolysToIgnoreCallback());

    return pxObject;
}

// Moves the rigid body to the type's list and sets its kind. Becoming dynamic: gets a mass if it had none, and wakes.
// Becoming static: sleeps. Leaving or joining the static objects is flagged to the physics system.
void Asura_Physics_Object::ChangeType(ASURA_PHYSICS_OBJECT_TYPE eType)
{
    if (m_eType == eType)
        return;

    bool bStaticObjectsChanged = m_eType == ASURA_PHYSICS_OBJECT_STATIC || eType == ASURA_PHYSICS_OBJECT_STATIC;

    m_eType = eType;

    m_pxRigidBodyInstance->m_bActor = eType == ASURA_PHYSICS_OBJECT_ACTOR;
    m_pxRigidBodyInstance->m_bStatic = eType == ASURA_PHYSICS_OBJECT_STATIC;
    m_pxRigidBodyInstance->m_bExternallyControlled = eType == ASURA_PHYSICS_OBJECT_EXTERNALCONTROL;

    m_pxRigidBodyInstance->FlushCachedData();
    m_pxRigidBodyInstance->m_xJumpVelocity.Zero();

    m_pxRigidBodyInstance->RemoveFromCurrentList();

    switch (eType) {
    default:
        m_pxRigidBodyInstance->AddToList(&Asura_Physics_RigidBodyInstance::GetDynamicList());

        if (m_pxRigidBodyInstance->GetInvMass(true) == 0.0f)
            m_pxRigidBodyInstance->SetInvMass(1.0f);

        m_pxRigidBodyInstance->WakeUp();
        break;

    case ASURA_PHYSICS_OBJECT_EXTERNALCONTROL:
        m_pxRigidBodyInstance->AddToList(&Asura_Physics_RigidBodyInstance::GetExternallyControlledList());

        m_pxRigidBodyInstance->WakeUp();
        break;

    case ASURA_PHYSICS_OBJECT_STATIC:
        m_pxRigidBodyInstance->AddToList(&Asura_Physics_RigidBodyInstance::GetStaticList());

        m_pxRigidBodyInstance->m_bAsleep = true;
        break;
    }

    m_pxRigidBodyInstance->CalculateInvInertiaTensorDiagonal();

    if (bStaticObjectsChanged)
        Asura_Physics_System::s_bStaticObjectsChanged = true;
}

// Destroys the object's rigid body and returns the object to the pool.
void Asura_Physics_Object::Destroy(Asura_Physics_Object *pxObject)
{
    if (!pxObject)
        return;

    if (pxObject->m_iRigidBodyHandle != -1)
        Asura_Physics_RigidBodyInstance::Destroy(pxObject->GetHandle());

    s_xFactory.DestroyInstance(pxObject->m_iHandle);
}

// The rigid body's rendering position.
Asura_Vector_3 *Asura_Physics_Object::GetPosition() const
{
    m_xPosition = m_pxRigidBodyInstance->GetRenderingPosition();

    return &m_xPosition;
}

// The rigid body's orientation; an axially aligned body keeps the object's own.
Asura_Matrix_3x3 *Asura_Physics_Object::GetOrientation() const
{
    if (m_pxRigidBodyInstance->m_bAxiallyAligned)
        return &m_xOrientation;

    m_pxRigidBodyInstance->GetOrientation().ToMat3(m_xOrientation);

    return &m_xOrientation;
}

// Centre-of-mass movement over the last physics step, per second.
const Asura_Vector_3 &Asura_Physics_Object::GetLinImpulse() const
{
    static Asura_Vector_3 xVel;

    xVel = m_pxRigidBodyInstance->m_xCentreOfMass - m_pxRigidBodyInstance->m_xPreviousCentreOfMass;
    xVel /= Asura_Physics_System::s_fPhysicsTime;

    return xVel;
}

const Asura_Bounding_Box &Asura_Physics_Object::GetBoundingBox() const
{
    return m_pxRigidBodyInstance->m_xBoundingBox;
}

// An externally controlled body is placed; any other body is teleported.
void Asura_Physics_Object::SetPosition(const Asura_Vector_3 &xPosition)
{
    if (m_pxRigidBodyInstance->IsExternallyControlled())
        m_pxRigidBodyInstance->SetPosition(xPosition);
    else
        m_pxRigidBodyInstance->TeleportTo(xPosition);
}

void Asura_Physics_Object::TeleportTo(const Asura_Vector_3 &xPosition)
{
    m_pxRigidBodyInstance->TeleportTo(xPosition);
}

// An axially aligned body keeps its orientation; the object remembers the one asked for.
void Asura_Physics_Object::SetOrientation(const Asura_Matrix_3x3 &xOrientation)
{
    if (m_pxRigidBodyInstance->m_bAxiallyAligned) {
        m_xOrientation = xOrientation;
    } else {
        Asura_AMatrix3x3 xTemp;
        xTemp.FromMat3(xOrientation);
        m_pxRigidBodyInstance->SetOrientation(xTemp);
    }
}

// Which axes the rigid body keeps upright: none, Y, all, or self righting.
void Asura_Physics_Object::SetAxisConstraint(AXIS_CONSTRAINT_ID eAxisConstraint)
{
    switch (eAxisConstraint) {
    case AXIS_CONSTRAINT_NONE:
    default:
        m_pxRigidBodyInstance->m_bAxiallyAligned = false;
        m_pxRigidBodyInstance->m_bLockYAxisToBeVertical = false;
        m_pxRigidBodyInstance->m_bSelfRighting = false;
        break;

    case AXIS_CONSTRAINT_Y_AXIS:
        m_pxRigidBodyInstance->m_bAxiallyAligned = false;
        m_pxRigidBodyInstance->m_bLockYAxisToBeVertical = true;
        m_pxRigidBodyInstance->m_bSelfRighting = false;
        break;

    case AXIS_CONSTRAINT_ALL_AXES:
        m_pxRigidBodyInstance->m_bAxiallyAligned = true;
        m_pxRigidBodyInstance->m_bLockYAxisToBeVertical = false;
        m_pxRigidBodyInstance->m_bSelfRighting = false;
        break;

    case AXIS_CONSTRAINT_SELF_RIGHTING:
        m_pxRigidBodyInstance->m_bAxiallyAligned = false;
        m_pxRigidBodyInstance->m_bLockYAxisToBeVertical = false;
        m_pxRigidBodyInstance->m_bSelfRighting = true;
    }
}

// Velocities are per second, the rigid body keeps them per physics step. An actor's velocity becomes its force effect.
void Asura_Physics_Object::SetLinVelocity(const Asura_Vector_3 &xLinVelocity)
{
    float fDeltaTime = Asura_Physics_System::s_fPhysicsTime;

    if (m_pxRigidBodyInstance->IsActor()) {
        m_pxRigidBodyInstance->m_xForceEffect = xLinVelocity * fDeltaTime;
    } else {
        Asura_AVector3 xScaledLinearVelocity(xLinVelocity);
        xScaledLinearVelocity *= fDeltaTime;

        m_pxRigidBodyInstance->SetLinearVelocityOfBody(xScaledLinearVelocity);
        m_pxRigidBodyInstance->WakeUp();
    }

    m_pxRigidBodyInstance->WakeUp();
}

void Asura_Physics_Object::SetAngVelocity(const Asura_Vector_3 &xAngularVelocity)
{
    float fDeltaTime = Asura_Physics_System::s_fPhysicsTime;

    Asura_AVector3 xScaledAngularVelocity(xAngularVelocity);
    xScaledAngularVelocity *= fDeltaTime;

    m_pxRigidBodyInstance->SetAngularVelocityOfBody(xScaledAngularVelocity);
    m_pxRigidBodyInstance->WakeUp();
}

void Asura_Physics_Object::SetVelocities(const Asura_Vector_3 &xLinVelocity, const Asura_Vector_3 &xAngVelocity)
{
    float fDeltaTime = Asura_Physics_System::s_fPhysicsTime;

    Asura_AVector3 xScaledAngularVelocity(xAngVelocity);
    Asura_AVector3 xScaledLinearVelocity(xLinVelocity);
    xScaledAngularVelocity *= fDeltaTime;
    xScaledLinearVelocity *= fDeltaTime;

    m_pxRigidBodyInstance->SetVelocitiesOfBody(xScaledLinearVelocity, xScaledAngularVelocity);
    m_pxRigidBodyInstance->WakeUp();
}

void Asura_Physics_Object::GetVelocities(Asura_Vector_3 &xLinVelocity, Asura_Vector_3 &xAngVelocity) const
{
    float fDeltaTime = Asura_Physics_System::s_fPhysicsTime;

    Asura_AVector3 xUnscaledAngularVelocity;
    Asura_AVector3 xUnscaledLinearVelocity;

    m_pxRigidBodyInstance->GetVelocitiesOfBody(xUnscaledLinearVelocity, xUnscaledAngularVelocity);

    float fInverseDeltaTime = 1.0f / fDeltaTime;
    xUnscaledAngularVelocity *= fInverseDeltaTime;
    xUnscaledLinearVelocity *= fInverseDeltaTime;

    xLinVelocity = xUnscaledLinearVelocity;
    xAngVelocity = xUnscaledAngularVelocity;
}

void Asura_Physics_Object::SetHandleToIgnore(int iHandle)
{
    m_pxRigidBodyInstance->m_iHandleToIgnore = iHandle;
}

int Asura_Physics_Object::GetHandleToIgnore() const
{
    if (m_pxRigidBodyInstance)
        return m_pxRigidBodyInstance->m_iHandleToIgnore;

    return -1;
}

// A new collision object replaces the rigid body's definition.
void Asura_Physics_Object::SetCollisionObject(const Asura_Collision_Object *pxCollision)
{
    if (m_pxCollisionObject == pxCollision)
        return;

    m_pxCollisionObject = pxCollision;

    Asura_Physics_RigidBodyDefinition *pxDefinition = m_pxRigidBodyInstance->GetDefinition();
    if (pxDefinition)
        delete pxDefinition;

    m_pxRigidBodyInstance->m_pxDefinition = new Asura_Physics_RigidBodyDefinition(pxCollision);
    m_pxRigidBodyInstance->InitialiseFromDefinition();
}

Asura_Physics_Object::COLLISION_PROXY Asura_Physics_Object::GetCollisionProxy() const
{
    return (COLLISION_PROXY)m_pxRigidBodyInstance->GetCollisionProxy();
}

void Asura_Physics_Object::SetCollisionProxy(COLLISION_PROXY eProxyType)
{
    Asura_Physics_RigidBodyInstance::COLLISION_PROXY eInternalProxy =
        (Asura_Physics_RigidBodyInstance::COLLISION_PROXY)eProxyType;

    if (eInternalProxy != m_pxRigidBodyInstance->GetCollisionProxy()) {
        m_pxRigidBodyInstance->SetCollisionProxy(eInternalProxy);

        m_pxRigidBodyInstance->FlushCachedData();
    }
}

// Impulses don't move static or externally controlled bodies. Actor: goes to its jump velocity. Any other body: scaled
// to the physics step, to its linear velocity. Scaled by the inverse mass first unless the mass is ignored.
void Asura_Physics_Object::ApplyImpulse(const Asura_Vector_3 &xImpulse, bool bIgnoreMass)
{
    if (!m_pxRigidBodyInstance->IsDynamic())
        return;

    if (m_pxRigidBodyInstance->m_bActor) {
        Asura_AVector3 xScaledImpulse(xImpulse);
        if (!bIgnoreMass)
            xScaledImpulse *= m_pxRigidBodyInstance->GetInvMass(true);

        m_pxRigidBodyInstance->m_xJumpVelocity += xScaledImpulse;
    } else {
        Asura_AVector3 xScaledImpulse = Asura_AVector3(xImpulse) * Asura_Physics_System::GetTimeSlice();
        if (!bIgnoreMass)
            xScaledImpulse *= m_pxRigidBodyInstance->GetInvMass(true);

        m_pxRigidBodyInstance->m_xLinearVelocity += xScaledImpulse;

        m_pxRigidBodyInstance->WakeUp();
    }
}

void Asura_Physics_Object::GetActorJumpVelocity(Asura_Vector_3 &xVelocity) const
{
    xVelocity = m_pxRigidBodyInstance->m_xJumpVelocity;
}

void Asura_Physics_Object::SetActorJumpVelocity(const Asura_Vector_3 &xVelocity)
{
    m_pxRigidBodyInstance->m_xJumpVelocity = xVelocity;
}

void Asura_Physics_Object::ZeroMomentum()
{
    m_pxRigidBodyInstance->ZeroMomentum();
}

bool Asura_Physics_Object::IsAsleep() const
{
    return m_pxRigidBodyInstance->IsAsleep();
}

void Asura_Physics_Object::WakeUp()
{
    m_pxRigidBodyInstance->WakeUp();
}

bool Asura_Physics_Object::IsIgnore() const
{
    return m_pxRigidBodyInstance->m_bIgnore;
}

void Asura_Physics_Object::SetIgnore(bool bIgnore)
{
    m_pxRigidBodyInstance->SetIgnore(bIgnore);
}

bool Asura_Physics_Object::FeelsGravity() const
{
    return m_pxRigidBodyInstance->m_bFeelsGravity;
}

// A body that stops feeling gravity loses its jump velocity.
void Asura_Physics_Object::SetFeelsGravity(bool bFeelsGravity)
{
    m_pxRigidBodyInstance->m_bFeelsGravity = bFeelsGravity;

    if (!bFeelsGravity)
        m_pxRigidBodyInstance->m_xJumpVelocity.Zero();
}

void Asura_Physics_Object::SetActorIsSuperSlidy(bool bSuperSlidy)
{
    m_pxRigidBodyInstance->m_bActor_SuperSlidy = bSuperSlidy;
}

void Asura_Physics_Object::SetActorMoveAsVehicle(bool bVehicle)
{
    m_pxRigidBodyInstance->m_bActor_MoveAsVehicle = bVehicle;
}

void Asura_Physics_Object::SetActorDontPushActors(bool bDontPushActors)
{
    m_pxRigidBodyInstance->m_bActor_DontPushActors = bDontPushActors;
}

void Asura_Physics_Object::SetActorsShouldSlideOffMe(bool bSlideOffMe)
{
    m_pxRigidBodyInstance->m_bActorsSlideOffMe = bSlideOffMe;
}

void Asura_Physics_Object::SetActorsDontPushMe(bool bActorsDontPushMe)
{
    m_pxRigidBodyInstance->m_bActorsDontPushMe = bActorsDontPushMe;
}

void Asura_Physics_Object::SetReportObjectCollisions(bool bReport)
{
    m_pxRigidBodyInstance->m_bReportObjectCollisions = bReport;
}

Asura_Physics_ObjectCollisionReport *Asura_Physics_Object::GetObjectCollisionReportList() const
{
    return m_pxRigidBodyInstance->m_pxObjectCollisionReports;
}

void Asura_Physics_Object::SetReportEnvironmentCollisions(bool bReport)
{
    m_pxRigidBodyInstance->m_bReportEnvironmentCollisions = bReport;
}

const Asura_Physics_EnvironmentCollisionReport *Asura_Physics_Object::GetEnvironmentCollisionReportList() const
{
    return m_pxRigidBodyInstance->m_pxEnvironmentCollisionReports;
}

void Asura_Physics_Object::SetAssociatedEntityGuid(unsigned int uGuid)
{
    m_pxRigidBodyInstance->m_uEntityGuid = uGuid;
}

float Asura_Physics_Object::GetGravityScale() const
{
    return m_pxRigidBodyInstance->GetGravityScale();
}

void Asura_Physics_Object::SetGravityScale(float fGravityScale)
{
    m_pxRigidBodyInstance->SetGravityScale(fGravityScale);
}

float Asura_Physics_Object::GetElasticity() const
{
    return m_pxRigidBodyInstance->m_fElasticity;
}

// Clamped to 0..1.
void Asura_Physics_Object::SetElasticity(float fElasticity)
{
    fElasticity = Asura_Maths::Max(0.0f, fElasticity);
    fElasticity = Asura_Maths::Min(1.0f, fElasticity);

    m_pxRigidBodyInstance->m_fElasticity = fElasticity;
}

// The rigid body keeps the fraction of velocity kept, the game asks for the fraction lost.
float Asura_Physics_Object::GetDrag() const
{
    return 1.0f - m_pxRigidBodyInstance->GetDrag();
}

void Asura_Physics_Object::SetDrag(float fDrag)
{
    fDrag = 1.0f - fDrag;
    fDrag = Asura_Maths::Max(0.0f, fDrag);
    fDrag = Asura_Maths::Min(1.0f, fDrag);

    m_pxRigidBodyInstance->m_fDrag = fDrag;
}

unsigned int Asura_Physics_Object::GetSupportFeature(Asura_AVector3 *pxSupportPoints,
                                                     const Asura_AVector3 &xDirection) const
{
    return m_pxRigidBodyInstance->GetSupportFeature(pxSupportPoints, xDirection);
}

float Asura_Physics_Object::GetAngularDrag() const
{
    return 1.0f - m_pxRigidBodyInstance->GetAngularDrag();
}

void Asura_Physics_Object::SetAngularDrag(float fAngularDrag)
{
    fAngularDrag = 1.0f - fAngularDrag;
    fAngularDrag = Asura_Maths::Max(0.0f, fAngularDrag);
    fAngularDrag = Asura_Maths::Min(1.0f, fAngularDrag);

    m_pxRigidBodyInstance->m_fAngularDrag = fAngularDrag;
}

float Asura_Physics_Object::GetFriction() const
{
    return m_pxRigidBodyInstance->m_fFriction;
}

// At least 0.
void Asura_Physics_Object::SetFriction(float fFriction)
{
    fFriction = Asura_Maths::Max(0.0f, fFriction);

    m_pxRigidBodyInstance->m_fFriction = fFriction;
}

bool Asura_Physics_Object::IsInContactWithFloor() const
{
    return m_pxRigidBodyInstance->m_bIsInContactWithFloor;
}

bool Asura_Physics_Object::HasHitSomething() const
{
    bool bHasHitSomething = false;
    if (m_pxRigidBodyInstance->m_bHasHitSomething || m_pxRigidBodyInstance->HasContacts())
        bHasHitSomething = true;
    return bHasHitSomething;
}

bool Asura_Physics_Object::IsSupported() const
{
    return m_pxRigidBodyInstance->m_bIsSupported;
}

void Asura_Physics_Object::SetIgnoreDynamicObjects(bool bIgnore)
{
    m_pxRigidBodyInstance->m_bIgnoreDynamicObjects = bIgnore;
}

void Asura_Physics_Object::SetIgnoreExternalControlObjects(bool bIgnore)
{
    m_pxRigidBodyInstance->m_bIgnoreExternalControlObjects = bIgnore;
}

unsigned short Asura_Physics_Object::GetFlagsOfPolysToIgnore() const
{
    return m_pxRigidBodyInstance->GetFlagsOfPolysToIgnore();
}

void Asura_Physics_Object::SetFlagsOfPolysToIgnore(unsigned short usFlags)
{
    m_pxRigidBodyInstance->SetFlagsOfPolysToIgnore(usFlags);
}

float Asura_Physics_Object::GetInvMass(bool bFixedIsImmovable) const
{
    return m_pxRigidBodyInstance->GetInvMass(bFixedIsImmovable);
}

void Asura_Physics_Object::SetInvMass(float fInvMass)
{
    m_pxRigidBodyInstance->SetInvMass(fInvMass);
}

void Asura_Physics_Object::SetUseAsRestFrame(bool bUseAsRestFrame)
{
    m_pxRigidBodyInstance->SetUseAsRestFrame(bUseAsRestFrame);
}

bool Asura_Physics_Object::HasRestFrame() const
{
    return m_pxRigidBodyInstance->HasRestFrame();
}

const Asura_Physics_RestFrame *Asura_Physics_Object::GetOwnedRestFrame() const
{
    return m_pxRigidBodyInstance->GetOwnedRestFrame();
}

void Asura_Physics_Object::SetCollisionGroups(unsigned int uCollisionGroups)
{
    m_pxRigidBodyInstance->m_uCollisionGroupsBelongedTo = uCollisionGroups;
}

unsigned Asura_Physics_Object::GetCollisionGroupsToCollideWith() const
{
    return m_pxRigidBodyInstance->GetCollisionGroupsToCollideWith();
}

void Asura_Physics_Object::SetCollisionGroupsToCollideWith(unsigned uCollisionGroups)
{
    m_pxRigidBodyInstance->m_uCollisionGroupsToCollideWith = uCollisionGroups;
}
