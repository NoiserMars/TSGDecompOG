#ifndef ASURA_AI_NAVIGATION_H
#define ASURA_AI_NAVIGATION_H

// AI navigation. Waypoint mesh (waypoints, connections, cover points), the A* route finder over it, and the static
// navigation system that owns the level's mesh.
#include "Asura_Vector_3.h"

class Asura_AABB_Tree;
class Asura_Bounding_Box;

// Declared here, not via Asura_Maths.h, so this header doesn't pull the maths file's statics into its users.
namespace Asura_Maths { extern Asura_Vector_3 ZeroVector3; }

// Waypoint link to a neighbouring waypoint.
class Asura_AI_NavConnection {
public:
    // Link length, stored in hundredths.
    float GetLength() const { float fLength = m_usLength; fLength *= 0.01f; return fLength; }
    Asura_AI_NavConnection() : m_usIndex(0), m_usFlags(0), m_usBlockCount(0), m_usLength(0)
    {
    }

    unsigned short m_usIndex;                           // 0x00 the waypoint this link leads to
    unsigned short m_usFlags;                           // 0x02 bit 0: blocked (MarkConnectionAsBlocked)
    unsigned short m_usBlockCount;                      // 0x04
    unsigned short m_usLength;                          // 0x06 the length in hundredths
};
typedef char AsuraAINavConnectionSize[sizeof(Asura_AI_NavConnection) == 8 ? 1 : -1];

// Names a connection by its waypoint + its index in that waypoint's connection list.
class Asura_AI_NavConnection_Index {
public:
    Asura_AI_NavConnection_Index() {}
    Asura_AI_NavConnection_Index(const Asura_AI_NavConnection_Index &xOther)
        : m_usWaypointIndex(xOther.m_usWaypointIndex), m_usConnectionIndex(xOther.m_usConnectionIndex)
    {
    }
    bool operator!=(const Asura_AI_NavConnection_Index &xOther) const
    {
        return m_usWaypointIndex != xOther.m_usWaypointIndex || m_usConnectionIndex != xOther.m_usConnectionIndex;
    }
    unsigned short m_usWaypointIndex;                   // 0x00
    unsigned short m_usConnectionIndex;                 // 0x02
};
typedef char AsuraAINavConnectionIndexSize[sizeof(Asura_AI_NavConnection_Index) == 4 ? 1 : -1];

// Cover point (position AI characters can take cover at) and its exit counts.
class Asura_AI_Coverpoint {
public:
    Asura_AI_Coverpoint() : m_xCentre(Asura_Maths::ZeroVector3), m_usFlags(0), m_ucShortExits(0), m_ucLongExits(0)
    {
    }

    Asura_Vector_3 m_xCentre;                           // 0x00
    unsigned short m_usFlags;                           // 0x0C
    unsigned char m_ucShortExits;                       // 0x0E
    unsigned char m_ucLongExits;                        // 0x0F
};
typedef char AsuraAICoverpointSize[sizeof(Asura_AI_Coverpoint) == 16 ? 1 : -1];

// Waypoint. A sphere in the level plus its links to neighbouring waypoints.
class Asura_AI_NavVertex {
public:
    Asura_AI_NavVertex() : m_xPosition(Asura_Maths::ZeroVector3), m_fRadius(0.0f), m_pxConnections(0),
                           m_ucNumConnections(0), m_ucZone(0), m_usFlags(0)
    {
    }

    Asura_Vector_3 m_xPosition;                         // 0x00
    float m_fRadius;                                    // 0x0C
    Asura_AI_NavConnection *m_pxConnections;            // 0x10
    unsigned char m_ucNumConnections;                   // 0x14
    unsigned char m_ucZone;                             // 0x15
    unsigned short m_usFlags;                           // 0x16
};
typedef char AsuraAINavVertexSize[sizeof(Asura_AI_NavVertex) == 24 ? 1 : -1];

// Cover points belonging to one waypoint.
class Asura_AI_PerVertexCoverpointData {
public:
    Asura_AI_PerVertexCoverpointData() : m_pusCoverpoints(0), m_usNumCoverpoints(0) {}

    unsigned short *m_pusCoverpoints;                   // 0x00
    unsigned short m_usNumCoverpoints;                  // 0x04
};
typedef char AsuraAIPerVertexCoverpointDataSize[sizeof(Asura_AI_PerVertexCoverpointData) == 8 ? 1 : -1];

// A* search node. Plain data, since the search arrays are malloc'd and freed without an array header.
class Asura_AStar {
public:
    float m_fCostToHere;                                // 0x00
    float m_fCostToGoal;                                // 0x04
    int m_iIndex;                                       // 0x08
    Asura_AStar *m_pxParent;                            // 0x0C
};
typedef char AsuraAStarSize[sizeof(Asura_AStar) == 16 ? 1 : -1];

// Waypoint's A* flags: on the open list and / or the closed list.
class Asura_OpenClosed {
public:
    bool m_bOpen;                                       // 0x00
    bool m_bClosed;                                     // 0x01
};
typedef char AsuraOpenClosedSize[sizeof(Asura_OpenClosed) == 2 ? 1 : -1];

// A* open list entry: node index + total estimated cost.
class Asura_AStar_OpenList_Elem {
public:
    float m_fTotalCost;                                 // 0x00
    int m_iIndex;                                       // 0x04
};
typedef char AsuraAStarOpenListElemSize[sizeof(Asura_AStar_OpenList_Elem) == 8 ? 1 : -1];

//-----------------------------------------------------------------------------
// Purpose: Owns the level's waypoint mesh and finds routes across it with A*.
//-----------------------------------------------------------------------------
// Also finds the waypoint nearest a position (waypoint tree or linear search); keeps per-waypoint weights and
// blocked links.
class Asura_AI_Navigation_Handler {
    friend class Asura_Chunk_Navigation;
public:
    Asura_AI_Navigation_Handler();
    ~Asura_AI_Navigation_Handler();
    void Reset();
    void FindRoute(unsigned short *pusRoute, int &iLengthOfRoute, const int iBufferLength, const unsigned short usStart,
                   const unsigned short usTarget, const unsigned int uPathfinderFlags);
    void FindRouteCustom(unsigned short *pusRoute, int &iLengthOfRoute, const int iBufferLength,
                         const unsigned short usStart, const unsigned int uPathfinderFlags,
                         float (*pfnCostToGoalEstFn)(const int iWaypointIndex),
                         float (*pfnTraversalCostFn)(const int iWaypointIndex, const int iLinkIndex),
                         bool (*pfnGoalAchievedFn)(const int iWaypointIndex),
                         bool (*pfnLinkFlagsTestFn)(const unsigned short usLinkFlags, const unsigned int uPathfinderFlags));
    void FindRouteCustom(unsigned short *pusRoute, int &iLengthOfRoute, const int iBufferLength,
                         const unsigned short usStart, const unsigned short usTarget, const unsigned int uPathfinderFlags,
                         float (*pfnCostToGoalEstFn)(const int iWaypointIndex),
                         float (*pfnTraversalCostFn)(const int iWaypointIndex, const int iLinkIndex),
                         bool (*pfnGoalAchievedFn)(const int iWaypointIndex),
                         bool (*pfnLinkFlagsTestFn)(const unsigned short usLinkFlags, const unsigned int uPathfinderFlags));
    unsigned short FindWaypointNearestTo(const Asura_Vector_3 &xPosition, const unsigned char ucCurrentWaypointZone,
                                         const bool bWaypointMustContainCoord, const bool bAllowLinearSearch,
                                         const bool bSkipConnectionlessWaypoints);
    bool IsPositionInWaypoint(const Asura_Vector_3 &xPosition, const int iWaypointID);
    bool IsPositionInWaypoint(const Asura_Vector_3 &xPosition);
    unsigned short GetNumberOfWaypoints() const { return m_usNumWaypoints; }
    // Returns the waypoint, or 0 when the index is out of range.
    Asura_AI_NavVertex *GetWaypoint(const unsigned int uIndex)
    {
        if (uIndex < m_usNumWaypoints)
            return &m_pxWaypointStorage[uIndex];
        return 0;
    }
    void AddWaypointWeight(const unsigned short usWaypointIndex, const unsigned char ucWeight);
    void RemoveWaypointWeight(const unsigned short usWaypointIndex, const unsigned char ucWeight);
    int TestWaypointsInBB(const Asura_Bounding_Box &xBB, bool (*pfnCallback)(unsigned short));
    void MarkConnectionAsBlocked(const Asura_AI_NavConnection_Index xConnectionIndex, const bool bLocked);
private:
    void InitialiseAStarStorage();

public:
    void AStarSearch(unsigned short *pusRoute, int &iLengthOfRoute, const int iBufferLength, const unsigned short usStart,
                     const unsigned int uPathfinderFlags, float (*pfnCostToGoalEstFn)(const int iWaypointIndex),
                     float (*pfnTraversalCostFn)(const int iWaypointIndex, const int iLinkIndex),
                     bool (*pfnGoalAchievedFn)(const int iWaypointIndex),
                     bool (*pfnLinkFlagsTestFn)(const unsigned short usLinkFlags, const unsigned int uPathfinderFlags));
private:
    int FindNearestWaypoint_TreeSearch(const Asura_Vector_3 &xPosition, float *pfIOMinDistance,
                                       const unsigned char ucCurrentWaypointZone, const bool bWaypointMustContainCoord,
                                       const bool bSkipConnectionlessWaypoints);
    int FindNearestWaypoint_LinearSearch(const Asura_Vector_3 &xPosition, float *pfIOMinDistance,
                                         const unsigned char ucCurrentWaypointZone, const bool bWaypointMustContainCoord,
                                         const bool bSkipConnectionlessWaypoints);
    // Always inlined; defined in the .cpp.
    inline void AddNodeToOpenList(const Asura_AStar *pxNode);
    Asura_AStar *GetOpenListNode();

public:
    // NOTE: the first two members have static-style names in the original.
    int s_iTestWaypointsResult;                         // 0x00
    float s_fTestWaypointsRange;                        // 0x04
private:
    bool m_bWaypointsValid;                             // 0x08
    unsigned short m_usNumWaypoints;                    // 0x0A
public:
    Asura_AI_NavVertex *m_pxWaypointStorage;            // 0x0C
private:
    unsigned int m_uNumConnections;                     // 0x10
    Asura_AI_NavConnection *m_pxNavConnectionStorage;   // 0x14
    Asura_AI_PerVertexCoverpointData *m_pxPerVertexCoverpointData;   // 0x18
    unsigned int m_uNumCoverpointIndices;               // 0x1C
    unsigned short *m_pusCoverpointIndexStorage;        // 0x20
    int m_iNumCoverpoints;                              // 0x24
    Asura_AI_Coverpoint *m_pxCoverpointStorage;         // 0x28
    Asura_AABB_Tree *m_pxWaypointTree;                  // 0x2C
public:
    unsigned char *m_pucWaypointWeights;                // 0x30
    float m_fWaypointWeightFactor;                      // 0x34
private:
    Asura_AStar *m_pxAStarList;                         // 0x38
    Asura_OpenClosed *m_pxAStarOpenClosedVector;        // 0x3C
    Asura_AStar_OpenList_Elem *m_pxAStarOpenList;       // 0x40
    int m_iNumElemsInOpenList;                          // 0x44
    bool m_bRouteTargetValid;                           // 0x48
    unsigned short m_usRouteTarget;                     // 0x4A
    float m_fPathfindRange;                             // 0x4C
    Asura_Vector_3 m_xPathfindPosition;                 // 0x50
    bool m_bMidAStarIncremental;                        // 0x5C
    bool m_bConnectionChangedThisFrame;                 // 0x5D
    bool m_bConnectionChangedLastFrame;                 // 0x5E
};
typedef char AsuraAINavigationHandlerSize[sizeof(Asura_AI_Navigation_Handler) == 96 ? 1 : -1];

// Static navigation service, initialised / reset / shut down by the core. Holds the one handler and the state the
// waypoint-tree callbacks share.
class Asura_AI_Navigation_System {
public:
    static void Initialise();
    static void Shutdown();
    static void Reset();
private:
    // Fills in one waypoint's box and centre while the waypoint tree is built.
    static bool WaypointTreeCreateCallback(unsigned int uIndex, Asura_Bounding_Box *pxBB, Asura_Vector_3 *pxCentre);
public:
    static bool WaypointTreeCallback(unsigned short usIndex);
    // Default link cost: link length + the waypoint's weight scaled by the handler's factor.
    static float DefaultTraversalCostFunction(const int iWaypointIndex, const int iLinkIndex);

    static int s_iTestWaypointsResult;
    static float s_fTestWaypointsRange;
    static const Asura_Vector_3 *s_pxWaypointCallbackTestPosition;
    static float s_fWaypointCallbackMinDistance;
    static int s_iWaypointCallbackWaypointID;
    static unsigned char s_ucWaypointCallbackWaypointZone;
    static bool s_bWaypointCallbackShouldContainPosition;
    static bool s_bWaypointCallbackShouldSkipConnectionlessWaypoints;   // starts true
    static Asura_AI_Navigation_Handler *s_pxWaypointCallbackHandler;
    static Asura_AI_Navigation_Handler s_xHandler;
};

#endif
