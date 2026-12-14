#ifndef ASURA_DYNAMIC_OBJECT_H
#define ASURA_DYNAMIC_OBJECT_H

// Dynamics system blocks: moving, static, pushing and externally controlled collision volumes.
#include "Asura_Vector_3.h"
#include "Asura_Matrix_3x3.h"
#include "Asura_Bounding_Box.h"

class Asura_Collision_Object;
class Asura_Euler_3;

// Dynamics block kinds.
enum ASURA_DYNAMIC_BLOCK_TYPE {
    ASURA_DYNAMIC_BLOCK_NULL = -1,
    ASURA_DYNAMIC_BLOCK_DYNAMIC = 0,
    ASURA_DYNAMIC_BLOCK_STATIC = 1,
    ASURA_DYNAMIC_BLOCK_PUSHER = 2,
    ASURA_DYNAMIC_BLOCK_EXTERNAL_CONTROL = 3,
    ASURA_DYNAMIC_NUMBER_OF_BLOCK_TYPES = 4
};

//-----------------------------------------------------------------------------
// Purpose: Dynamics block base.
//-----------------------------------------------------------------------------
// Moved and collided by the dynamics system. Handle, pos, orientation, bounding box, collision object, contact
// flags. Derived blocks add movement.
class Asura_Dynamic_Object {
public:
    int GetHandle() const;
    int GetRawHandle() const;
    const Asura_Vector_3 &GetPosition() const;
    const Asura_Matrix_3x3 &GetOrientation() const;
    const Asura_Bounding_Box &GetBoundingBox() const;
    const Asura_Collision_Object *GetCollisionObject() const;
    float GetMaxDistanceAllowedInSingleMove() const;
    bool HasHitSomething() const;
    bool IsInContactWithFloor() const;
    bool WasInContactWithFloor() const;
    bool IsInContactWithNearlyFloor() const;
    bool IsInContactWithWall() const;
    bool WentUpStep() const;
    bool IsIgnore() const;
    bool CanClimbStairs() const;
    bool IsOnlyCollideWithEnvironment() const;
    bool IsPerPolyCollision() const;
    bool IsUsingRotatedBB() const;
    bool IsExcludedFromMainUpdate() const;
    bool IsBlockingWaypoints() const;
    bool IsInCollisionGroup1() const;
    bool FeelsGravity() const;
    unsigned short GetIgnorePolyFlags() const;
    virtual const Asura_Vector_3 &GetDisplacement() const;
    virtual const Asura_Vector_3 &GetLinImpulse() const;
    virtual const Asura_Vector_3 &GetLinVelocity() const;
    virtual ASURA_DYNAMIC_BLOCK_TYPE GetType() const;
    virtual float GetElasticity() const;
    virtual float GetDistanceLeftToMove() const;
    virtual int GetHandleToIgnore() const;
    void SetRawHandle(int iHandle);
    void SetPosition(const Asura_Vector_3 &xPosition);
    void SetOrientation(const Asura_Matrix_3x3 &xOrientation);
    void SetOrientationFromDir(const Asura_Vector_3 &xDirection);
    void SetOrientationFromEuler(const Asura_Euler_3 &xEuler);
    void SetCollisionObject(const Asura_Collision_Object *pxCollisionObject);
    void SetIgnore(bool bIgnore);
    void SetCanClimbStairs(bool bCanClimbStairs);
    void SetOnlyCollideWithEnvironment(bool bOnlyEnvironment);
    void SetBlockWaypoints(bool bBlockWaypoints);
    void SetExcludeFromMainUpdate(bool bExclude);
    void SetIsInContactWithFloor(bool bInContact);
    void SetAllInContactWithFloorFlags(bool bInContact);
    void SetIgnoreDontRenderPolys(bool bIgnore);
    void SetCollisionGroup1(bool bCollisionGroup1);
    void SetFeelsGravity(bool bFeelsGravity);
    void AddIgnorePolyFlags(unsigned short usFlags);
    void RemoveIgnorePolyFlags(unsigned short usFlags);
    virtual void SetLinImpulse(const Asura_Vector_3 &xImpulse);
    virtual void SetLinVelocity(const Asura_Vector_3 &xVelocity);
    virtual void SetDisplacement(const Asura_Vector_3 &xDisplacement);
    virtual void SetElasticity(float fElasticity);
    virtual void SetDistanceLeftToMove(float fDistance);
    virtual void SetUseRotatedBB(bool bUseRotatedBB);
    virtual void SetUsePerPolyCollision(bool bPerPolyCollision);
    virtual void SetHandleToIgnore(int iHandle);
    virtual void ResetMovement();
    void RecalculateAABB();

protected:
    Asura_Dynamic_Object();
    virtual ~Asura_Dynamic_Object() {}
    virtual void Initialise();

private:
    static unsigned short Project_GetDefaultIgnorePolyFlags();

    int m_iTypedHandle;                                  // 0x04
    Asura_Vector_3 m_xPosition;                          // 0x08
    Asura_Matrix_3x3 m_xOrientation;                     // 0x14
    Asura_Bounding_Box m_xBoundingBox;                   // 0x38
    float m_fMaxDistanceAllowedInSingleMove;             // 0x50
    const Asura_Collision_Object *m_pxCollisionObject;   // 0x54

protected:
    unsigned short m_bHasHitSomething : 1;               // 0x58
    unsigned short m_bIsInContactWithFloor : 1;
    unsigned short m_bWasInContactWithFloor : 1;
    unsigned short m_bIsInContactWithNearlyFloor : 1;
    unsigned short m_bIsInContactWithWall : 1;
    unsigned short m_bIgnore : 1;
    unsigned short m_bCanClimbStairs : 1;
    unsigned short m_bOnlyCollideWithEnvironment : 1;
    unsigned short m_bPerPolyCollision : 1;
    unsigned short m_bUseRotatedBB : 1;
    unsigned short m_bBlockWaypoints : 1;
    unsigned short m_bExcludeFromMainUpdate : 1;
    unsigned short m_bCollisionGroup1 : 1;
    unsigned short m_bFeelsGravity : 1;
    unsigned short m_bWentUpStep : 1;
    unsigned short m_usUnusedDynObjFlags : 1;
    unsigned short m_usIgnorePolyFlags;                  // 0x5A
};
typedef char AsuraDynamicObjectSize[sizeof(Asura_Dynamic_Object) == 0x5c ? 1 : -1];

inline unsigned short Asura_Dynamic_Object::GetIgnorePolyFlags() const
{
    return m_usIgnorePolyFlags;
}

// Freely moving block: velocity, impulse, collision normal, displacement, elasticity, and the distance left to move
// this step.
class Asura_Dynamic_DynamicObject : public Asura_Dynamic_Object {
public:
    Asura_Dynamic_DynamicObject();
    virtual const Asura_Vector_3 &GetDisplacement() const { return m_xDisplacement; }
    virtual const Asura_Vector_3 &GetLinImpulse() const { return m_xLinImpulse; }
    virtual const Asura_Vector_3 &GetLinVelocity() const { return m_xLinVelocity; }
    virtual ASURA_DYNAMIC_BLOCK_TYPE GetType() const { return ASURA_DYNAMIC_BLOCK_DYNAMIC; }
    virtual float GetElasticity() const { return m_fElasticity; }
    virtual float GetDistanceLeftToMove() const { return m_fDistanceLeftToMove; }
    virtual int GetHandleToIgnore() const { return m_iHandleToIgnore; }
    virtual void SetLinImpulse(const Asura_Vector_3 &xImpulse) { m_xLinImpulse = xImpulse; }
    virtual void SetLinVelocity(const Asura_Vector_3 &xVelocity) { m_xLinVelocity = xVelocity; }
    virtual void SetDisplacement(const Asura_Vector_3 &xDisplacement) { m_xDisplacement = xDisplacement; }
    virtual void SetElasticity(float fElasticity) { m_fElasticity = fElasticity; }
    virtual void SetDistanceLeftToMove(float fDistance) { m_fDistanceLeftToMove = fDistance; }
    virtual void SetHandleToIgnore(int iHandle) { m_iHandleToIgnore = iHandle; }
    virtual void ResetMovement();

protected:
    virtual void Initialise();

private:
    Asura_Vector_3 m_xLinVelocity;                       // 0x5C
    Asura_Vector_3 m_xLinImpulse;                        // 0x68
    Asura_Vector_3 m_xCollisionNormal;                   // 0x74
    Asura_Vector_3 m_xDisplacement;                      // 0x80
    float m_fDistanceLeftToMove;                         // 0x8C
    float m_fElasticity;                                 // 0x90
    int m_iHandleToIgnore;                               // 0x94
};
typedef char AsuraDynamicDynamicObjectSize[sizeof(Asura_Dynamic_DynamicObject) == 0x98 ? 1 : -1];

// Pushes the other blocks at its velocity; they don't move it.
class Asura_Dynamic_PusherObject : public Asura_Dynamic_Object {
public:
    Asura_Dynamic_PusherObject();
    virtual ASURA_DYNAMIC_BLOCK_TYPE GetType() const { return ASURA_DYNAMIC_BLOCK_PUSHER; }
    virtual const Asura_Vector_3 &GetLinVelocity() const { return m_xLinVelocity; }
    virtual void SetLinVelocity(const Asura_Vector_3 &xVelocity) { m_xLinVelocity = xVelocity; }
    virtual void ResetMovement();

protected:
    virtual void Initialise();

private:
    Asura_Vector_3 m_xLinVelocity;                       // 0x5C
};
typedef char AsuraDynamicPusherObjectSize[sizeof(Asura_Dynamic_PusherObject) == 0x68 ? 1 : -1];

// Block that never moves.
class Asura_Dynamic_StaticObject : public Asura_Dynamic_Object {
public:
    Asura_Dynamic_StaticObject();
    virtual ASURA_DYNAMIC_BLOCK_TYPE GetType() const { return ASURA_DYNAMIC_BLOCK_STATIC; }
    virtual void SetUseRotatedBB(bool bUseRotatedBB) { m_bUseRotatedBB = bUseRotatedBB; }
    virtual void SetUsePerPolyCollision(bool bPerPolyCollision) { m_bPerPolyCollision = bPerPolyCollision; }

protected:
    virtual void Initialise();
};

// Block moved directly by its owner.
class Asura_Dynamic_ExternalControlObject : public Asura_Dynamic_Object {
public:
    Asura_Dynamic_ExternalControlObject();
    virtual ASURA_DYNAMIC_BLOCK_TYPE GetType() const { return ASURA_DYNAMIC_BLOCK_EXTERNAL_CONTROL; }
    virtual void SetUseRotatedBB(bool bUseRotatedBB) { m_bUseRotatedBB = bUseRotatedBB; }
    virtual void SetUsePerPolyCollision(bool bPerPolyCollision) { m_bPerPolyCollision = bPerPolyCollision; }

protected:
    virtual void Initialise();
};

#endif
