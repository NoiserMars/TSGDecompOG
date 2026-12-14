#ifndef ASURA_PHYSICS_RIGIDBODY_H
#define ASURA_PHYSICS_RIGIDBODY_H

// Asura_Physics_RigidBody.h (October 24, 2026, batch as198). Original header name from the prototype file tables;
// the accessors below carry decl_file Asura_Physics_RigidBody.h. Asura_Physics_RigidBodyInstance = prototype class DIE
// 0xb23ca, 340 bytes.
// Retail layout checks (this batch), WEAK accessors: GetOrientation 0x8011f470 (+0), GetOwnGravityDirection 0x8011fcf0
// (+72), GetForceEffect 0x80120080 (+84), GetCentreOfMass 0x80121c80 and GetCollisionMeshCentre 0x8011f4c0 (+156).
// Flag word +188: IsAsleep bit 0, IsStatic 4, IsExternallyControlled 5, IsActor 6, GetActorMoveAsVehicle 7,
// GetActorDontPushActors 8, HasOwnRestFrame 9. GetGravityScale 0x8011fcb0 (+192), GetElasticity / GetFriction /
// GetDrag / GetAngularDrag (+196..+208), GetCollisionProxy 0x80121a20 (+212), GetDefinition 0x8011ca30 (+216),
// WakeUp's m_fTimeMotionless (+292), GetHandle / GetHandleToIgnore (+296 / +300). The conveyor's Update reads
// +0..+32, +144..+164, +188 and +292.
// Inline bodies:
//   GetOrientation: retail WEAK `blr`.
//   GetCentreOfMass: prototype lines 144..145, WEAK 0x80100810.
//   GetRenderingPosition: prototype lines 135..140, WEAK 0x801009c8 (CalculateRenderingPosition at 137, position at
//   139); Darts WEAK 0x801433f0.
//   WakeUp: prototype lines 180..187, WEAK 0x80111034 (static test returns at 183 with `bnelr`, asleep bit at 185,
//   motionless time at 186); retail WEAK 0x80121c10 is the same code.
// Out of line: GetHalfExtents (retail 0x8011ed30), CalculateRenderingPosition (0x80126b70), SetPosition (0x80121e40,
// prototype parameter xNewPosition).
// RECOVERY DEBT:
//   Retail's flag word differs from the prototype after bit 12 (retail GetActorsDontPushMe reads bit 13,
//   GetIgnoreDynamicObjects bit 18; prototype has m_bAxiallyAligned at 13, m_bIgnoreDynamicObjects at 17), so only
//   bits 0..9 are declared, 1..3 by prototype name only.
//   Storage after +300 not declared (prototype m_uEntityGuid, collision report lists, m_fInvMass, island, rest frame,
//   contact cluster list, collision groups; AvP adds more), nor the retail size.
//   Rest of the AvP / prototype interface.
//   Is m_xInstancePosition mutable? CalculateRenderingPosition is const and refreshes it.
#include "Asura_AMatrix3x3.h"
#include "Asura_AVector3.h"
#include "Asura_Bounding_Box.h"
#include "Asura_Physics_EnvironmentCache.h"
#include "Asura_Physics_ContactCluster.h"

class Asura_Physics_RigidBodyDefinition;
class Asura_Physics_ObjectCollisionReport;
class Asura_Physics_EnvironmentCollisionReport;
class Asura_Physics_Island;
class Asura_Physics_RestFrame;
template<class T> class Asura_TrackingHandlePool;

class Asura_Physics_RigidBodyInstance {                   // DIE 0xb23ca
public:
    enum COLLISION_PROXY {                                // DIE 0xb2c9e
        COLLISION_PROXY_OBB = 0,
        COLLISION_PROXY_SPHERE = 1,
        COLLISION_PROXY_SPHERESTACK = 2,
        COLLISION_PROXY_POLYGONAL = 3
    };

    const Asura_AMatrix3x3 &GetOrientation() const { return m_xInstanceOrientation; }
    const Asura_AVector3 &GetCentreOfMass() const { return m_xCentreOfMass; }
    Asura_AVector3 GetHalfExtents() const;
    Asura_Physics_RigidBodyDefinition *GetDefinition() const { return m_pxDefinition; }
    int GetHandle() const { return m_iHandle; }
    int GetHandleToIgnore() const { return m_iHandleToIgnore; }
    const Asura_AVector3 &GetCollisionMeshCentre() const { return m_xCentreOfMass; }
    bool HasMatchingRestFrame(const Asura_Physics_RestFrame *pxRestFrame) const;
    COLLISION_PROXY GetCollisionProxy() const { return m_eCollisionProxy; }
    unsigned int GetCollisionGroups() const { return m_uCollisionGroupsBelongedTo; }
    unsigned int GetCollisionGroupsToCollideWith() const { return m_uCollisionGroupsToCollideWith; }
    unsigned int GetAssociatedEntityGuid() const { return m_uEntityGuid; }
    bool CollisionGroupsAllowCollision(const Asura_Physics_RigidBodyInstance *pxOtherInstance) const
    {
        return !(m_uCollisionGroupsToCollideWith & pxOtherInstance->m_uCollisionGroupsBelongedTo)
                   ? false
                   : (m_uCollisionGroupsBelongedTo & pxOtherInstance->m_uCollisionGroupsToCollideWith) != 0;
    }
    const Asura_AVector3 &GetRenderingPosition() const
    {
        CalculateRenderingPosition();

        return m_xInstancePosition;
    }
    void SetPosition(const Asura_AVector3 &xNewPosition);
    bool IsStatic() const { return m_bStatic; }
    bool IsAsleep() const { return m_bAsleep; }
    bool IsIgnore() const { return m_bIgnore; }
    bool GetActorMoveAsVehicle() const { return m_bActor_MoveAsVehicle; }
    bool GetUseOwnGravityDirection() const { return m_bUseOwnGravityDirection; }
    bool GetIgnoreDynamicObjects() const { return m_bIgnoreDynamicObjects; }
    bool GetActorsDontPushMe() const { return m_bActorsDontPushMe; }
    const Asura_Bounding_Box &GetBroadphaseAABB() const { return m_xBoundingBox; }
    // Clears the asleep flag and the time spent motionless; a static body never wakes.
    void WakeUp()
    {
        if (IsStatic()) return;

        m_bAsleep = false;
        m_fTimeMotionless = 0.0f;
    }
    void CalculateRenderingPosition() const;
    float GetGravityScale() const;
    // Inverse mass. If asked, a static or externally controlled body counts as immovable (0).
    float GetInvMass(bool bReturnEffectiveValue) const
    {
        return (bReturnEffectiveValue && (m_bStatic || m_bExternallyControlled)) ? 0.0f : m_fInvMass;
    }
    float GetElasticity() const { return m_fElasticity; }
    float GetFriction() const { return m_fFriction; }
    const Asura_AMatrix3x3 &GetInvInertiaTensorDiagonal() const;
    bool IsWideAwake() const;
    void GetCentreAndHalfExtentAlongAxis(const Asura_AVector3 &xAxis, float &fCentre, float &fHalfExtent) const;
    void LinkToRestFrame(Asura_Physics_RestFrame *pxRestFrame);
    void AddObjectCollisionReport(const Asura_Physics_RigidBodyInstance *xCollidee);
    // The velocity of a point given relative to the centre of mass.
    void CalculateVelocityOfRelativePointOnBody(const Asura_AVector3 &xRelativePosition, Asura_AVector3 &xVelocity) const
    {
        xVelocity = m_xLinearVelocity + (m_xAngularVelocity ^ xRelativePosition);
    }
    // Applies an impulse at a point given relative to the centre of mass.
    void ApplyImpulseAtRelativePosition(const Asura_AVector3 &xRel, const Asura_AVector3 &xImpulse)
    {
        m_xLinearVelocity += xImpulse * GetInvMass(true);
        m_xAngularVelocity += (xRel ^ xImpulse) * GetInvInertiaTensorDiagonal();
    }
    bool HasRestFrameFrom(const Asura_Physics_RigidBodyInstance *pxOther) const;
    // Handle -> instance, or null. Defined in the files that use it (they include Asura_mempool.h).
    static inline Asura_Physics_RigidBodyInstance *GetInstancePointer(int iHandle);
    // A corner of one of the body's faces, and a face's normal, in world space.
    inline const Asura_AVector3 GetPositionOnInstanceFace(unsigned int uFace, unsigned int uVertex);
    inline void GetInstanceFaceNormal(Asura_AVector3 &xNormal, const unsigned int uFace);
    static Asura_TrackingHandlePool<Asura_Physics_RigidBodyInstance> s_xInstancePool;

    static int CreateDynamicInstance();
    static int CreateStaticInstance();
    static int CreateExternallyControlledInstance();
    static void Destroy(int iHandle);
    void FlushCachedData();
    bool IsActor() const { return m_bActor; }
    bool IsExternallyControlled() const { return m_bExternallyControlled; }
    // Neither static nor externally controlled.
    bool IsDynamic() const { return !(m_bStatic || m_bExternallyControlled); }
    float GetDrag() const { return m_fDrag; }
    float GetAngularDrag() const { return m_fAngularDrag; }
    bool HasContacts() const;
    unsigned int GetSupportFeature(Asura_AVector3 *pxSupportPoints, const Asura_AVector3 &xAxis) const;
    void SetOrientation(const Asura_AMatrix3x3 &xNewOrientation);
    void TeleportTo(const Asura_AVector3 &xNewPosition);
    void SetIgnore(bool bIgnore);
    void SetInvMass(float fInvMass);
    void SetGravityScale(float fGravityScale);
    void GetVelocitiesOfBody(Asura_AVector3 &xLinearVelocity, Asura_AVector3 &xAngularVelocity) const;
    void SetVelocitiesOfBody(const Asura_AVector3 &xLinearVelocity, const Asura_AVector3 &xAngularVelocity);
    void SetAngularVelocityOfBody(const Asura_AVector3 &xAngularVelocity);
    void SetLinearVelocityOfBody(const Asura_AVector3 &xLinearVelocity);
    void ZeroMomentum();
    void InitialiseFromDefinition();
    void SetUseAsRestFrame(bool bUseAsRestFrame);
    bool HasRestFrame() const { return m_pxRestFrame != 0; }
    const Asura_Physics_RestFrame *GetOwnedRestFrame() const;
    // Takes the body out of the list it is in.
    void RemoveFromCurrentList()
    {
        if (m_pxNextInstance)
            m_pxNextInstance->m_ppxPrevInstanceNextPointer = m_ppxPrevInstanceNextPointer;
        if (m_ppxPrevInstanceNextPointer)
            *m_ppxPrevInstanceNextPointer = m_pxNextInstance;
    }
    // Puts the body at the head of a list.
    void AddToList(Asura_Physics_RigidBodyInstance **ppxList)
    {
        if (*ppxList)
            (*ppxList)->m_ppxPrevInstanceNextPointer = &m_pxNextInstance;
        m_pxNextInstance = *ppxList;
        m_ppxPrevInstanceNextPointer = ppxList;
        *ppxList = this;
    }
    Asura_Physics_RigidBodyInstance *GetNextInstance() const { return m_pxNextInstance; }
    static Asura_Physics_RigidBodyInstance *&GetDynamicList() { return s_pxDynamicList; }
    static Asura_Physics_RigidBodyInstance *&GetExternallyControlledList() { return s_pxExternallyControlledList; }
    static Asura_Physics_RigidBodyInstance *&GetStaticList() { return s_pxStaticList; }
    unsigned short GetFlagsOfPolysToIgnore() const { return m_xEnvironmentCache.GetFlagsOfPolysToIgnore(); }
    // A change of the ignored polygon flags empties the environment cache.
    void SetFlagsOfPolysToIgnore(const unsigned short usFlags)
    {
        if (usFlags != m_xEnvironmentCache.GetFlagsOfPolysToIgnore()) {
            m_xEnvironmentCache.SetFlagsOfPolysToIgnore(usFlags);
            m_xEnvironmentCache.Flush();
        }
    }
    void SetCollisionProxy(COLLISION_PROXY eCollisionProxy)
    {
        m_eCollisionProxy = eCollisionProxy;
        CalculateInvInertiaTensorDiagonal();
        SetCollisionTestAABB(false);
    }

    static void Initialise();
    static void Reset();
    static void Shutdown();
    const Asura_AVector3 &GetGravityDirection() const;
    const Asura_AVector3 &GetOwnGravityDirection() const;
    void SetOwnGravityDirection(const Asura_AVector3 &xDirection);
    // A body without a mesh definition is ignored from then on.
    bool IsMeshDefinitionInvalid()
    {
        if (!m_pxDefinition)
            m_bIgnore = true;
        return !m_pxDefinition;
    }
    void MoveBase();
    void MoveActor();
    void TestForNewContacts();
    void ClearObstructionFlags();
    void CheckSleepStatus();
    Asura_Physics_Island *GetIsland() { return m_pxIsland; }
    void SetIsland(Asura_Physics_Island *pxIsland) { m_pxIsland = pxIsland; }
    void ClearCollisionReports();

    const Asura_AVector3 &GetForceEffect() const { return m_xForceEffect; }
    bool GetActorDontPushActors() const { return m_bActor_DontPushActors; }
    bool GetActorsSlideOffMe() const { return m_bActorsSlideOffMe; }
    bool GetActorIsSuperSlidy() const { return m_bActor_SuperSlidy; }
    bool GetActorShouldTreatSteepSlopesAsVertical() const { return m_bActor_TreatSteepSlopesAsVertical; }
    bool HasOwnRestFrame() const { return m_bOwnsRestFrame; }
    Asura_AVector3 CalculateVelocityOfPointOnBody(const Asura_AVector3 &xPosition) const;
    void InitialiseInstanceAfterCreation(int iHandle);
    void CalculateWorldInvInertiaTensor();
    void UnlinkFromRestFrame();
    void MoveWithRestFrame();
    void TestForNewContacts_SphereStack();
    void TestForNewContacts_ObjectVertices();
    void TestForNewContacts_EnvironmentVertices();
    void TestForNewContacts_Edges();
    void CalculateCollisionResponses(const Asura_Physics_ContactCluster *pxCluster, bool bInelastic);
    void CalculateAllCollisionResponses(bool bInelastic);
    void RelaxPositionConstraints();
    void AddContactPosition(const Asura_AVector3 &xPosition, const Asura_AVector3 &xNormal, float fPenetration);
    void HandleOrientationConstraints();
    void AddEnvironmentCollisionReport(unsigned int uFaceID, const Asura_AVector3 &xNormal);

    friend class Asura_Physics_Object;
    friend class Asura_Physics_System;
    friend class Asura_Physics_Pairing;

private:
    static void ResetAllCollisionReports();
    void SetCollisionTestAABB(bool bUpdateEnvCache);
    void CalculateInvInertiaTensorDiagonal();

    static Asura_Physics_RigidBodyInstance *s_pxDynamicList;
    static Asura_Physics_RigidBodyInstance *s_pxExternallyControlledList;
    static Asura_Physics_RigidBodyInstance *s_pxStaticList;

    Asura_AMatrix3x3 m_xInstanceOrientation;                            // +0
    Asura_AMatrix3x3 m_xWorldInvInertiaTensor;                          // +36
    Asura_AVector3 m_xOwnGravityDirection;                              // +72
    Asura_AVector3 m_xForceEffect;                                      // +84
    Asura_AVector3 m_xInvInertiaTensorDiagonal;                         // +96
    Asura_AVector3 m_xAngularVelocity;                                  // +108
    Asura_AVector3 m_xLinearVelocity;                                   // +120
    Asura_AVector3 m_xJumpVelocity;                                     // +132
    mutable Asura_AVector3 m_xInstancePosition;                         // +144
    Asura_AVector3 m_xCentreOfMass;                                     // +156
    Asura_AVector3 m_xPreviousCentreOfMass;                             // +168
    Asura_Physics_RigidBodyInstance *m_pxNextInstance;                  // +180
    Asura_Physics_RigidBodyInstance **m_ppxPrevInstanceNextPointer;     // +184
    unsigned int m_bAsleep : 1;                                         // +188 bit 0
    unsigned int m_bIgnore : 1;                                         // +188 bit 1
    unsigned int m_bHasAwakePartner : 1;                                // +188 bit 2
    unsigned int m_bPrevPositionValid : 1;                              // +188 bit 3
    unsigned int m_bStatic : 1;                                         // +188 bit 4
    unsigned int m_bExternallyControlled : 1;                           // +188 bit 5
    unsigned int m_bActor : 1;                                          // +188 bit 6
    unsigned int m_bActor_MoveAsVehicle : 1;                            // +188 bit 7
    unsigned int m_bActor_DontPushActors : 1;                           // +188 bit 8
    unsigned int m_bOwnsRestFrame : 1;                                  // +188 bit 9
    unsigned int m_bReportObjectCollisions : 1;                         // +188 bit 10
    unsigned int m_bReportEnvironmentCollisions : 1;                    // +188 bit 11
    unsigned int m_bActorsSlideOffMe : 1;                               // +188 bit 12
    unsigned int m_bActorsDontPushMe : 1;                               // +188 bit 13
    unsigned int m_bAxiallyAligned : 1;                                 // +188 bit 14
    unsigned int m_bLockYAxisToBeVertical : 1;                          // +188 bit 15
    unsigned int m_bSelfRighting : 1;                                   // +188 bit 16
    unsigned int m_bIgnoreExternalControlObjects : 1;                   // +188 bit 17
    unsigned int m_bIgnoreDynamicObjects : 1;                           // +188 bit 18
    unsigned int m_bWasInContactWithFloor : 1;                          // +188 bit 19
    unsigned int m_bIsInContactWithFloor : 1;                           // +188 bit 20
    unsigned int m_bHasHitSomething : 1;                                // +188 bit 21
    unsigned int m_bHasHitAnObject : 1;                                 // +188 bit 22
    unsigned int m_bIsSupported : 1;                                    // +188 bit 23
    unsigned int m_bFeelsGravity : 1;                                   // +188 bit 24
    unsigned int m_bUseOwnGravityDirection : 1;                         // +188 bit 25
    unsigned int m_bActor_SuperSlidy : 1;                               // +188 bit 26
    unsigned int m_bActor_TreatSteepSlopesAsVertical : 1;               // +188 bit 27
    float m_fGravityScale;                                              // +192
    float m_fElasticity;                                                // +196
    float m_fFriction;                                                  // +200
    float m_fDrag;                                                      // +204
    float m_fAngularDrag;                                               // +208
    COLLISION_PROXY m_eCollisionProxy;                                  // +212
    Asura_Physics_RigidBodyDefinition *m_pxDefinition;                  // +216
    Asura_AVector3 *m_pxObjectVertexPosition;                           // +220
    Asura_AVector3 *m_pxObjectVertexPrevPosition;                       // +224
    Asura_Physics_EnvironmentCache m_xEnvironmentCache;                 // +228
    Asura_Bounding_Box m_xBoundingBox;                                  // +268
    float m_fTimeMotionless;                                            // +292
    int m_iHandle;                                                      // +296
    int m_iHandleToIgnore;                                              // +300
    unsigned int m_uEntityGuid;                                         // +304
    Asura_Physics_ObjectCollisionReport *m_pxObjectCollisionReports;    // +308
    Asura_Physics_EnvironmentCollisionReport *m_pxEnvironmentCollisionReports; // +312
    float m_fInvMass;                                                   // +316
    Asura_Physics_Island *m_pxIsland;                                   // +320
    Asura_Physics_RestFrame *m_pxRestFrame;                             // +324
    Asura_Physics_ContactCluster_List m_xContactClusterList;            // +328
    unsigned int m_uCollisionGroupsBelongedTo;                          // +332
    unsigned int m_uCollisionGroupsToCollideWith;                       // +336
};
typedef char AsuraPhysicsRigidBodyInstanceSize[sizeof(Asura_Physics_RigidBodyInstance) == 340 ? 1 : -1];

#endif
