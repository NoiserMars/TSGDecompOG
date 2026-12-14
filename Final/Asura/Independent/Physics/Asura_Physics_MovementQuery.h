#ifndef ASURA_PHYSICS_MOVEMENTQUERY_H
#define ASURA_PHYSICS_MOVEMENTQUERY_H

// Physics movement query. Sweeps a box (or sphere) from a start position along a displacement; reports how far it
// can move, where it ends and the last collision normal.
#include "Asura_AVector3.h"
#include "Asura_OBB.h"

// Query input: start, displacement, box, collision proxy, handle and polygon flags to ignore, what to collide with,
// collision groups.
class Asura_Physics_MovementQuery {
public:
    enum ASURA_PMQ_COLLISION_PROXY {
        ASURA_PMQCP_OBB,
        ASURA_PMQCP_SPHERE,
        ASURA_PMQCP_SPHERESTACK
    };

    Asura_Physics_MovementQuery(const Asura_AVector3 &xStartPosition, const Asura_AVector3 &xDisplacement,
                                const Asura_OBB &xOBB, ASURA_PMQ_COLLISION_PROXY eCollisionProxy,
                                unsigned short usFlagsToIgnore, bool bStopAtFirstCollision,
                                bool bCollideWithStaticObjects, bool bCollideWithExternalControlObjects,
                                bool bCollideWithActorObjects, bool bCollideWithEnvironment,
                                bool bCollideWithDynamicObjects, unsigned int uCollisionGroups,
                                unsigned int uCollisionGroupsToCollideWith);
    void SetStartPosition(const Asura_AVector3 &xStartPosition);
    const Asura_AVector3 &GetStartPosition() const;
    void SetDisplacement(const Asura_AVector3 &xDisplacement);
    const Asura_AVector3 &GetDisplacement() const;
    const Asura_OBB &GetOBB() const;
    ASURA_PMQ_COLLISION_PROXY GetCollisionProxy() const { return m_eCollisionProxy; }
    bool GetStopAtFirstCollision() const;
    unsigned short GetFlagsToIgnore() const;
    void SetHandleToIgnore(int iHandleToIgnore);
    int GetHandleToIgnore() const;
    bool GetCollideWithStaticObjects() const;
    bool GetCollideWithExternalControlObjects() const;
    bool GetCollideWithActorObjects() const;
    bool GetCollideWithEnvironment() const;
    bool GetCollideWithDynamicObjects() const;
    unsigned int GetCollisionGroups() const;
    unsigned int GetCollisionGroupsToCollideWIth() const;

    Asura_AVector3 m_xStartPosition;                      // 0x00
    Asura_AVector3 m_xDisplacement;                       // 0x0C
    Asura_OBB m_xOBB;                                     // 0x18
    ASURA_PMQ_COLLISION_PROXY m_eCollisionProxy;          // 0x54
    int m_iHandleToIgnore;                                // 0x58
    unsigned short m_usFlagsToIgnore;                     // 0x5C
    unsigned short m_bStopAtFirstCollision : 1;           // 0x5E
    unsigned short m_bCollideWithStaticObjects : 1;
    unsigned short m_bCollideWithExternalControlObjects : 1;
    unsigned short m_bCollideWithActorObjects : 1;
    unsigned short m_bCollideWithEnvironment : 1;
    unsigned short m_bCollideWithDynamicObjects : 1;
    unsigned int m_uCollisionGroups;                      // 0x60
    unsigned int m_uCollisionGroupsToCollideWith;         // 0x64
};
typedef char AsuraPhysicsMovementQuerySize[sizeof(Asura_Physics_MovementQuery) == 104 ? 1 : -1];

// Query result: allowed displacement, end position, last collision normal.
class Asura_Physics_MovementQuery_Results {
public:
    Asura_Physics_MovementQuery_Results(const Asura_Physics_MovementQuery &xInput);
    const Asura_AVector3 &GetEndPosition() const { return m_xEndPosition; }
    const Asura_AVector3 &GetAllowedDisplacement() const { return m_xAllowedDisplacement; }
    const Asura_AVector3 &GetLastCollisionNormal() const { return m_xLastCollisionNormal; }

    Asura_AVector3 m_xAllowedDisplacement;                // 0x00
    Asura_AVector3 m_xEndPosition;                        // 0x0C
    Asura_AVector3 m_xLastCollisionNormal;                // 0x18
};
typedef char AsuraPhysicsMovementQueryResultsSize[sizeof(Asura_Physics_MovementQuery_Results) == 36 ? 1 : -1];

#endif
