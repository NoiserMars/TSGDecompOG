#ifndef AXON_PROJECT_ROUTE_MANAGER_H
#define AXON_PROJECT_ROUTE_MANAGER_H

class Asura_Vector_3;
class Asura_Mempool;
class Asura_AI_Navigation_Handler;
class Asura_AI_NavVertex;
// AI route-finding support. Route memory pools and the A* callbacks (goal tests, cost estimates, link-flag
// tests), plus the current AI pos, destination, threat and mob centre.
class Axon_Project_Route_Manager {
public:
    static void InitialiseRouteMempool();
    static void ShutdownRouteMempool();
    static void *AllocateMemory(int iRouteLength, int &iAllocatedSize);
    static void DeallocateMemory(void *pvMemory);
    static Asura_AI_Navigation_Handler *GetCurrentNavHandler();
    static void SetAIPosition(const Asura_Vector_3 &xPosition);
    static void SetRouteDestination(const int iDestinationWaypoint);
    static void SetThreatPositionAndRequiredRange(const Asura_Vector_3 &xThreatPosition, const float fRequiredRange);
    static void SetMobRequiredRangeSq(const float fRangeSq);
    static void SetFollowActorRequiredRangeSq(const float fRangeSq);
    static bool AwayFromThreatGoalAchievedFunction(const int iWaypoint);
    static float AwayFromThreatGoalCostEstimate(const int iWaypoint);
    static float AwayFromTraversalCostFunction(const int iWaypoint, const int iLink);
    static bool GoalAchievedFunction(const int iWaypoint);
    static bool FollowActorGoalAchievedFunction(const int iWaypoint);
    static bool MobRangedGoalAchievedFunction(const int iWaypoint);
    static float GoalCostEstimateFunction(const int iWaypoint);
    static bool LinkFlagsTestFunction(const unsigned short usLinkFlags, const unsigned int uActorFlags);
    static bool LardLadLinkFlagsTestFunction(const unsigned short usLinkFlags, const unsigned int uActorFlags);
    static void ResetAIPosition();
    static void ResetRouteDestination();
    static void ResetThreatPositionAndRequiredRange();
    static bool IsInCurrentOrNeighbouringWaypoint(const Asura_Vector_3 &xPosition, unsigned short &uCurrentWaypoint);
    static void UpdateCurrentWaypoint(const Asura_Vector_3 &xPosition, unsigned short &uCurrentWaypoint);
    static bool CanStoreRespawnLocation(const Asura_Vector_3 &xPosition, unsigned short &uCurrentWaypoint);
    static void RemoveRedundantWaypointsFromRoute(unsigned short *pxRouteMemory, int &iRouteLength);
    static void MarkWaypointAsBlocked(const unsigned short usWaypoint);
    static bool AtTargetPosition(const Asura_Vector_3 &xPosition, const Asura_Vector_3 &xTargetPosition, const float fRange,
                                 const bool bIgnoreHeight);
    static void UpdateMobCentre();
    static bool PathStaysInWaypointSpace(const unsigned short usStartWaypoint, const Asura_AI_NavVertex *pxStartVertex,
                                         const unsigned short usEndWaypoint, const Asura_AI_NavVertex *pxEndVertex,
                                         const float fRadiusModifier);

    static Asura_Vector_3 s_xDestinationWaypointPosition;
    static Asura_Vector_3 s_xAIPosition;
    static Asura_Vector_3 s_xThreatPosition;
    static Asura_Vector_3 s_xMobCentre;
    static int s_iDestinationWaypointIndex;                    // -1 when there is none
    static int s_iLargestRouteLength;                          // 64 waypoints
    static int s_iNumLongMempools;                             // 8
    static int s_iNumMediumMempools;                           // 8
    static int s_iNumShortMempools;                            // 30
    static unsigned int s_uRouteWaypointWeightAddition;        // 3
    static bool s_bEnableWaypointWeights;                      // on by default
    static float s_fRequiredRange;
    static float s_fFollowActorRequiredRangeSq;
    static float s_fMobRequiredRangeSq;
    static Asura_AI_Navigation_Handler *s_pxNavHandler;
    static Asura_Mempool *s_pxLongRouteMempool;
    static Asura_Mempool *s_pxMediumRouteMempool;
    static Asura_Mempool *s_pxShortRouteMempool;
    static Asura_Mempool *s_pxPreAllocatedRouteMempool;
    static void *s_pxPreAllocatedRouteBuffer;
};

#endif
