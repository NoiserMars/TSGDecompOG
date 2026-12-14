#ifndef ASURA_PHYSICS_OBJECT_H
#define ASURA_PHYSICS_OBJECT_H
#include "Asura_AVector3.h"
#include "Asura_Matrix_3x3.h"
class Asura_Matrix_3x3;
class Asura_Euler_3;
class Asura_Collision_Object;
class Asura_Physics_RigidBodyInstance;
class Asura_AVector3;
class Asura_Bounding_Box;
class Asura_Physics_RestFrame;
template<class T> class Asura_MempoolFactory_Template;

// Physics object movement type: static, actor, dynamic, or under external control.
enum ASURA_PHYSICS_OBJECT_TYPE {
    ASURA_PHYSICS_OBJECT_STATIC, ASURA_PHYSICS_OBJECT_ACTOR,
    ASURA_PHYSICS_OBJECT_DYNAMIC, ASURA_PHYSICS_OBJECT_EXTERNALCONTROL
};

// Collision report against another object: physics handle and entity hit, next report.
class Asura_Physics_ObjectCollisionReport {
    friend class Asura_Physics_RigidBodyInstance;
    int m_iPhysicsHandle;                                  // 0x0
public:
    int GetPhysicsHandle() const { return m_iPhysicsHandle; }
    unsigned int GetEntityGuid() const { return m_uEntityGuid; }
    Asura_Physics_ObjectCollisionReport *GetNextReport() const { return m_pxNextReport; }
    unsigned int m_uEntityGuid;                            // 0x4
    Asura_Physics_ObjectCollisionReport *m_pxNextReport;   // 0x8
};
typedef char AsuraPhysicsObjectCollisionReportSize[sizeof(Asura_Physics_ObjectCollisionReport) == 12 ? 1 : -1];

//-----------------------------------------------------------------------------
// Purpose: Physics object.
//-----------------------------------------------------------------------------
// Type, collision proxy, position and orientation, physical properties (gravity scale, elasticity, friction, drag,
// inverse mass), ignored polygon flags, collision groups and reports. Only the first member of its storage is
// declared.
// One environment polygon a physics object hit this frame, chained to the next.
class Asura_Physics_EnvironmentCollisionReport {
public:
    unsigned int GetFaceID() const { return m_uFaceID; }
    const Asura_AVector3 &GetFaceNormal() const { return m_xNormal; }
    unsigned short GetPolyFlags() const;
    const Asura_Physics_EnvironmentCollisionReport *GetNextReport() const { return m_pxNextReport; }
    Asura_AVector3 m_xNormal;                                         // 0x00 polygon normal
    unsigned int m_uFaceID;                                           // 0x0C
    const Asura_Physics_EnvironmentCollisionReport *m_pxNextReport;   // 0x10
};

class Asura_Physics_Object {
public:
    enum AXIS_CONSTRAINT_ID {
        AXIS_CONSTRAINT_NONE, AXIS_CONSTRAINT_Y_AXIS, AXIS_CONSTRAINT_ALL_AXES, AXIS_CONSTRAINT_SELF_RIGHTING,
        NUM_AXIS_CONTRAINT_IDS
    };
    enum COLLISION_PROXY {
        COLLISION_PROXY_OBB, COLLISION_PROXY_SPHERE, COLLISION_PROXY_SPHERESTACK, COLLISION_PROXY_POLYGONAL
    };
    Asura_Physics_Object() {}
    static void Reset();
    static Asura_Physics_Object *Create(ASURA_PHYSICS_OBJECT_TYPE eType);
    static void Destroy(Asura_Physics_Object *pxObject);
    static void SetDefaultFlagsOfPolysToIgnoreCallback(unsigned short (*pfnCallback)());
    ASURA_PHYSICS_OBJECT_TYPE GetType() const { return m_eType; }
    void ChangeType(ASURA_PHYSICS_OBJECT_TYPE eType);
    int GetHandle() const { return m_iRigidBodyHandle; }
    Asura_Vector_3 *GetPosition() const;
    void SetPosition(const Asura_Vector_3 &xPosition);
    void TeleportTo(const Asura_Vector_3 &xPosition);
    Asura_Matrix_3x3 *GetOrientation() const;
    void SetOrientation(const Asura_Matrix_3x3 &xOrientation);
    void SetOrientationFromEuler(const Asura_Euler_3 &xEuler);
    void SetAxisConstraint(AXIS_CONSTRAINT_ID eAxisConstraint);
    COLLISION_PROXY GetCollisionProxy() const;
    void SetCollisionProxy(COLLISION_PROXY eProxyType);
    const Asura_Bounding_Box &GetBoundingBox() const;
    const Asura_Collision_Object *GetCollisionObject() const { return m_pxCollisionObject; }
    void SetCollisionObject(const Asura_Collision_Object *pxCollision);
    void SetLinVelocity(const Asura_Vector_3 &xLinVelocity);
    void SetAngVelocity(const Asura_Vector_3 &xAngularVelocity);
    void SetVelocities(const Asura_Vector_3 &xLinVelocity, const Asura_Vector_3 &xAngVelocity);
    void GetVelocities(Asura_Vector_3 &xLinVelocity, Asura_Vector_3 &xAngVelocity) const;
    void GetActorJumpVelocity(Asura_Vector_3 &xVelocity) const;
    void SetActorJumpVelocity(const Asura_Vector_3 &xVelocity);
    void ZeroMomentum();
    void ApplyImpulse(const Asura_Vector_3 &xImpulse, bool bIgnoreMass);
    bool IsAsleep() const;
    void WakeUp();
    bool IsIgnore() const;
    void SetIgnore(bool bIgnore);
    bool FeelsGravity() const;
    void SetFeelsGravity(bool bFeelsGravity);
    void SetActorIsSuperSlidy(bool bSuperSlidy);
    void SetActorMoveAsVehicle(bool bVehicle);
    void SetActorDontPushActors(bool bDontPushActors);
    void SetActorsShouldSlideOffMe(bool bSlideOffMe);
    void SetActorsDontPushMe(bool bActorsDontPushMe);
    void SetReportObjectCollisions(bool bReport);
    Asura_Physics_ObjectCollisionReport *GetObjectCollisionReportList() const;
    void SetReportEnvironmentCollisions(bool bReport);
    const Asura_Physics_EnvironmentCollisionReport *GetEnvironmentCollisionReportList() const;
    void SetAssociatedEntityGuid(unsigned int uGuid);
    unsigned int GetSupportFeature(Asura_AVector3 *pxSupportPoints, const Asura_AVector3 &xDirection) const;
    float GetGravityScale() const;
    void SetGravityScale(float fGravityScale);
    float GetElasticity() const;
    void SetElasticity(float fElasticity);
    float GetFriction() const;
    void SetFriction(float fFriction);
    float GetDrag() const;
    void SetDrag(float fDrag);
    float GetAngularDrag() const;
    void SetAngularDrag(float fAngularDrag);
    bool IsInContactWithFloor() const;
    bool HasHitSomething() const;
    bool IsSupported() const;
    void SetIgnoreDynamicObjects(bool bIgnore);
    void SetIgnoreExternalControlObjects(bool bIgnore);
    unsigned short GetFlagsOfPolysToIgnore() const;
    void SetFlagsOfPolysToIgnore(unsigned short usFlags);
    float GetInvMass(bool bFixedIsImmovable) const;
    void SetInvMass(float fInvMass);
    void SetUseAsRestFrame(bool bUseAsRestFrame);
    bool HasRestFrame() const;
    const Asura_Physics_RestFrame *GetOwnedRestFrame() const;
    void SetCollisionGroups(unsigned int uCollisionGroups);
    unsigned GetCollisionGroupsToCollideWith() const;
    void SetCollisionGroupsToCollideWith(unsigned uCollisionGroups);
    void SetHandleToIgnore(int iHandle);
    const Asura_Vector_3 &GetLinImpulse() const;
    int GetHandleToIgnore() const;

    static Asura_MempoolFactory_Template<Asura_Physics_Object> s_xFactory;

private:
    ASURA_PHYSICS_OBJECT_TYPE m_eType;                     // 0x00
    int m_iHandle;                                         // 0x04
    int m_iRigidBodyHandle;                                // 0x08
    Asura_Physics_RigidBodyInstance *m_pxRigidBodyInstance; // 0x0C
    const Asura_Collision_Object *m_pxCollisionObject;     // 0x10
    mutable Asura_Vector_3 m_xPosition;                    // 0x14
    mutable Asura_Matrix_3x3 m_xOrientation;               // 0x20
};
typedef char AsuraPhysicsObjectSize[sizeof(Asura_Physics_Object) == 68 ? 1 : -1];
#endif
