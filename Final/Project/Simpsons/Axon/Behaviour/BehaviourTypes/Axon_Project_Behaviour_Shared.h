#ifndef AXON_PROJECT_BEHAVIOUR_SHARED_H
#define AXON_PROJECT_BEHAVIOUR_SHARED_H
// Shared AI behaviours: get to a position, get away from one, get to a new guard point.
#include "Axon_BehaviourViews.h"
class Asura_Attractor_Compiled;

// Gets a guard to its next guard point. The guard reads the reached point when it finishes.
class Axon_Project_Behaviour_Shared_GetToNewGuardPoint : public Axon_Project_Behaviour {
public:
    Axon_Project_Behaviour_Shared_GetToNewGuardPoint(Axon_Project_Brain *pxBrain);
    virtual ~Axon_Project_Behaviour_Shared_GetToNewGuardPoint();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual bool Activate();
    virtual void Deactivate();
    virtual void PerFrameUpdate(float) {}
    virtual void Update(float fTimeslice);
    unsigned int m_uCurrentGuardPoint;          // 0x1C
    unsigned int m_uPreviousGuardPoint;         // 0x20
    unsigned int m_uNextGuardPoint;             // 0x24
};

// Gets an AI actor to a position or target along a waypoint route, jumps and ladders included.
// HandleMessage takes the target-reached threshold from the movement message's range.
class Axon_Project_Behaviour_Shared_GetToPosition : public Axon_Project_Behaviour {
public:
    enum State {
        UNSET, BEGINNING_ROUTE, EN_ROUTE, MOVING_TO_DESTINATION, IN_FINAL_WAYPOINT, AT_DESTINATION, START_JUMP, JUMPING,
        HEADING_TO_JUMP_NODE, HEADING_TO_LADDER_NODE, GETON_LADDER, CLIMBING_LADDER
    };
    Axon_Project_Behaviour_Shared_GetToPosition(Axon_Project_Brain *pxBrain);
    virtual ~Axon_Project_Behaviour_Shared_GetToPosition();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual bool Activate();
    virtual void Deactivate();
    virtual void Pause() {}
    virtual void Unpause() {}
    virtual void PerFrameUpdate(float fTimeslice);
    virtual void Update(float fTimeslice);
    virtual bool SetRoute();
    virtual void MoveAlongRoute(const float fTimeslice);
    // Stores the ladder attractor's ID when the collected attractor is a ladder.
    static inline void _LadderAttractor_Callback(void *pvThis, const Asura_Attractor_Compiled *const pxAttractor);
    // Picks where to go inside the final waypoint: the final destination if it's in the waypoint, else the
    // waypoint's centre, or a random point to one side of it when spreading out.
    void EnteredFinalWaypoint();
    // Length of the route still to follow.
    float GetRouteLength() const;
    // Plans a new route to a new destination.
    bool RefreshRoute(const Asura_Vector_3 &xNewDest);
    void ResetRouteFollowingParameters(const bool bStandingStill);
    // True if the starting waypoint works with LardLad links. If not, moves the start to a neighbour that does, or
    // flags an error.
    bool CheckStartingWaypointForLardLadLinks();
    // Removes the route's waypoint weights and frees the route.
    inline void FreeRouteMemory();
    // Sets the destination being walked to and tells the brain.
    inline void SetCurrentDestination(const Asura_Vector_3 &xDestination);

    State m_eState;                             // 0x1C
    float m_fStateTimer;                        // 0x20
    Asura_Vector_3 m_xCurrentDestination;       // 0x24
    Asura_Vector_3 m_xFinalDestination;         // 0x30
    Asura_Vector_3 m_xSidewaysVector;           // 0x3C
    float m_fPathOffset;                        // 0x48
    unsigned short m_usCurrentWaypoint;         // 0x4C
    unsigned short m_usDestWaypoint;            // 0x4E
    unsigned short m_usStartWaypoint;           // 0x50
    unsigned int m_uTargetGuid;                 // 0x54
    Asura_Vector_3 m_xInitialTargetPosition;    // 0x58
    float m_fRouteRefreshalTimer;               // 0x64
    int m_iRouteLength;                         // 0x68
    int m_iRoutePositionIndex;                  // 0x6C
    unsigned short *m_pxRouteMemory;            // 0x70
    float m_fFollowActorRequiredRangeSq;        // 0x74 route goal when following an actor
    float m_fJumpWaitTimer;                     // 0x78
    float m_fUnableToMoveTimer;                 // 0x7C
    float m_fTargetRange4SecsAgo;               // 0x80
    Asura_Vector_3 m_xPosition4SecsAgo;         // 0x84
    float m_fTargetReachedThreshold;            // 0x90
    unsigned int m_uLadderAttractorID;          // 0x94 -1 when none
    union {
        unsigned int m_uGetToFlags;             // 0x98
        struct {
            unsigned int m_bStopAtEnd:1, m_bWalkDontRun:1, m_bMakingSharpTurn:1, m_bUseLardLadLinks:1,
                m_bFlee:1, m_bFollowActorRange:1, m_bCharAvoidDisabled:1, m_bStrafe:1,
                m_bRetryOldDestination:1, m_bWaypointWeightsAdded:1, m_bUseWaypointWeights:1,
                SpareBits_GetToFlags:21;
        };
    };
};

// Gets an AI actor away from a position along a waypoint route.
class Axon_Project_Behaviour_Shared_GetAwayFromPosition : public Axon_Project_Behaviour {
public:
    Axon_Project_Behaviour_Shared_GetAwayFromPosition(Axon_Project_Brain *pxBrain);
    virtual ~Axon_Project_Behaviour_Shared_GetAwayFromPosition();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual bool Activate();
    virtual void Deactivate();
    virtual void Pause() {}
    virtual void Unpause() {}
    virtual void PerFrameUpdate(float fTimeslice);
    virtual void Update(float fTimeslice);
    bool SetRoute();
    void MoveAlongRoute(const float fTimeslice);
    inline void ResetRouteFollowingParameters(const bool bStandingStill);
    inline void SetCurrentDestination(const Asura_Vector_3 &xDestination);
    enum State {
        UNSET, BEGINNING_ROUTE, EN_ROUTE, MOVING_TO_DESTINATION, IN_FINAL_WAYPOINT, AT_DESTINATION
    };

    State m_eState;                             // 0x1C
    Asura_Vector_3 m_xAwayFromPosition;         // 0x20
    Asura_Vector_3 m_xCurrentDestination;       // 0x2C
    Asura_Vector_3 m_xFinalDestination;         // 0x38
    float m_fRange;                             // 0x44
    unsigned short m_usCurrentWaypoint;         // 0x48
    unsigned int m_uTargetGuid;                 // 0x4C
    Asura_Vector_3 m_xInitialTargetPosition;    // 0x50
    float m_fRouteRefreshalTimer;               // 0x5C
    union {
        unsigned int m_uGetAwayFlags;     // 0x60
        struct {
            unsigned int m_bStopAtEnd:1, m_bWalkDontRun:1, m_bStrafe:1, m_bFlee:1,
                SpareBits_GetAwayFlags:28;
        };
    };
    int m_iRouteLength;                         // 0x64
    int m_iRoutePositionIndex;                  // 0x68
    unsigned short *m_pxRouteMemory;            // 0x6C
    float m_fUnableToMoveTimer;                 // 0x70
    float m_fTargetRange4SecsAgo;               // 0x74
    Asura_Vector_3 m_xPosition4SecsAgo;         // 0x78
};
typedef char AxonProjectBehaviourSharedGetAwayFromPositionSize[
    sizeof(Axon_Project_Behaviour_Shared_GetAwayFromPosition) == 132 ? 1 : -1];

// Shared dazed behaviour. The actor stays dazed until it recovers.
class Axon_Project_Behaviour_Shared_Dazed : public Axon_Project_Behaviour {
public:
    Axon_Project_Behaviour_Shared_Dazed(Axon_Project_Brain *pxBrain);
    virtual ~Axon_Project_Behaviour_Shared_Dazed();
};
typedef char AxonProjectBehaviourSharedDazedSize[sizeof(Axon_Project_Behaviour_Shared_Dazed) == 28 ? 1 : -1];

#endif
