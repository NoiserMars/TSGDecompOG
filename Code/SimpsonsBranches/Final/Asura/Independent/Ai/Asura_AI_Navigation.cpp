// AI navigation system. Level waypoints, their connections, cover points and weights, the waypoint tree,
// nearest-waypoint searches and the A* route search over the waypoint graph.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_AI_Navigation.h"
#include "Asura_AABB_Tree.h"
#include "Asura_Bounding_Box.h"
#include "Asura_ResourceAllocator.h"
#include "Asura_Mem.h"
#include "Asura_Maths.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

int Asura_AI_Navigation_System::s_iTestWaypointsResult = -1;
float Asura_AI_Navigation_System::s_fTestWaypointsRange = 30.0f;
const Asura_Vector_3 *Asura_AI_Navigation_System::s_pxWaypointCallbackTestPosition;
float Asura_AI_Navigation_System::s_fWaypointCallbackMinDistance;
int Asura_AI_Navigation_System::s_iWaypointCallbackWaypointID;
unsigned char Asura_AI_Navigation_System::s_ucWaypointCallbackWaypointZone;
bool Asura_AI_Navigation_System::s_bWaypointCallbackShouldContainPosition;
// When set, waypoint searches skip waypoints with no connections.
bool Asura_AI_Navigation_System::s_bWaypointCallbackShouldSkipConnectionlessWaypoints = true;
Asura_AI_Navigation_Handler *Asura_AI_Navigation_System::s_pxWaypointCallbackHandler;
Asura_AI_Navigation_Handler Asura_AI_Navigation_System::s_xHandler;

// Clears the handler and the waypoint test results.
void Asura_AI_Navigation_System::Initialise()
{
    s_xHandler.Reset();
    s_iTestWaypointsResult = -1;
    s_fTestWaypointsRange = 30.0f;
}

void Asura_AI_Navigation_System::Shutdown()
{
    s_xHandler.Reset();
}

void Asura_AI_Navigation_System::Reset()
{
    s_xHandler.Reset();
    s_iTestWaypointsResult = -1;
    s_fTestWaypointsRange = 30.0f;
}

// Waypoint tree build callback.
// NOTE: the game reads the tree from the navigation chunk, so nothing calls this and the build drops it; only its
// first two statements are known.
bool Asura_AI_Navigation_System::WaypointTreeCreateCallback(unsigned int uIndex, Asura_Bounding_Box *pxBB,
                                                            Asura_Vector_3 *pxCentre)
{
    pxBB->Reset();
    pxBB->Grow(2.0f);
    return true;
}

// Nearest-waypoint callback for the waypoint tree. Skips connectionless waypoints (if asked) and ones in another
// zone; keeps the nearest (only one containing the position, if asked).
bool Asura_AI_Navigation_System::WaypointTreeCallback(unsigned short usIndex)
{
    if (!s_pxWaypointCallbackHandler)
        return false;

    if (s_pxWaypointCallbackHandler->m_pxWaypointStorage[usIndex].m_ucNumConnections == 0 &&
        s_bWaypointCallbackShouldSkipConnectionlessWaypoints)
        return true;

    if (s_ucWaypointCallbackWaypointZone != 251 &&
        s_ucWaypointCallbackWaypointZone != s_pxWaypointCallbackHandler->m_pxWaypointStorage[usIndex].m_ucZone)
        return true;

    Asura_Vector_3 xDisp =
        *s_pxWaypointCallbackTestPosition - s_pxWaypointCallbackHandler->m_pxWaypointStorage[usIndex].m_xPosition;
    float fDist = xDisp.Magnitude() - s_pxWaypointCallbackHandler->m_pxWaypointStorage[usIndex].m_fRadius;

    if (s_bWaypointCallbackShouldContainPosition && fDist > 0.0f)
        return true;

    if (fDist < s_fWaypointCallbackMinDistance) {
        s_fWaypointCallbackMinDistance = fDist;
        s_iWaypointCallbackWaypointID = usIndex;
    }
    return true;
}

// Handler with no waypoints, connections, cover points, tree or A* storage. Weight factor starts at 1.
Asura_AI_Navigation_Handler::Asura_AI_Navigation_Handler()
{
    m_bWaypointsValid = false;
    m_usNumWaypoints = 0;
    m_pxWaypointStorage = 0;
    m_uNumConnections = 0;
    m_pxNavConnectionStorage = 0;
    m_pxPerVertexCoverpointData = 0;
    m_uNumCoverpointIndices = 0;
    m_pusCoverpointIndexStorage = 0;
    m_iNumCoverpoints = 0;
    m_pxCoverpointStorage = 0;
    m_pxWaypointTree = 0;
    m_pucWaypointWeights = 0;
    m_fWaypointWeightFactor = 1.0f;
    m_pxAStarList = 0;
    m_pxAStarOpenClosedVector = 0;
    m_pxAStarOpenList = 0;
    m_iNumElemsInOpenList = 0;
    m_bRouteTargetValid = false;
    m_usRouteTarget = 0;
    m_fPathfindRange = 0.0f;
    m_xPathfindPosition = Asura_Maths::ZeroVector3;
    m_bMidAStarIncremental = false;
    m_bConnectionChangedThisFrame = false;
    m_bConnectionChangedLastFrame = false;
}

Asura_AI_Navigation_Handler::~Asura_AI_Navigation_Handler()
{
}

// Frees every waypoint, connection, cover point, weight and A* array, and the tree.
void Asura_AI_Navigation_Handler::Reset()
{
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_WAYPOINT);

    if (m_pxWaypointStorage) { delete[] m_pxWaypointStorage; m_pxWaypointStorage = 0; }
    if (m_pxNavConnectionStorage) { delete[] m_pxNavConnectionStorage; m_pxNavConnectionStorage = 0; }
    if (m_pxPerVertexCoverpointData) { delete[] m_pxPerVertexCoverpointData; m_pxPerVertexCoverpointData = 0; }
    if (m_pusCoverpointIndexStorage) { delete[] m_pusCoverpointIndexStorage; m_pusCoverpointIndexStorage = 0; }
    if (m_pxCoverpointStorage) { delete[] m_pxCoverpointStorage; m_pxCoverpointStorage = 0; }
    delete m_pxWaypointTree;
    if (m_pucWaypointWeights) { delete[] m_pucWaypointWeights; m_pucWaypointWeights = 0; }
    if (m_pxAStarList) { delete[] m_pxAStarList; m_pxAStarList = 0; }
    if (m_pxAStarOpenClosedVector) { delete[] m_pxAStarOpenClosedVector; m_pxAStarOpenClosedVector = 0; }
    if (m_pxAStarOpenList) { delete[] m_pxAStarOpenList; m_pxAStarOpenList = 0; }

    m_bWaypointsValid = false;
    m_usNumWaypoints = 0;
    m_pxWaypointStorage = 0;
    m_uNumConnections = 0;
    m_pxNavConnectionStorage = 0;
    m_pxPerVertexCoverpointData = 0;
    m_uNumCoverpointIndices = 0;
    m_pusCoverpointIndexStorage = 0;
    m_iNumCoverpoints = 0;
    m_pxCoverpointStorage = 0;
    m_pxWaypointTree = 0;
    m_pucWaypointWeights = 0;
    m_pxAStarList = 0;
    m_pxAStarOpenClosedVector = 0;
    m_pxAStarOpenList = 0;
    m_iNumElemsInOpenList = 0;
    m_bRouteTargetValid = false;
    m_usRouteTarget = 0;
    m_fPathfindRange = 0.0f;
    m_xPathfindPosition = Asura_Maths::ZeroVector3;
    m_bConnectionChangedThisFrame = false;
    m_bConnectionChangedLastFrame = false;

    Asura_ResourceAllocator::PopResource();
}

// Default link cost: link length + the waypoint's weight scaled by the handler's factor.
inline float Asura_AI_Navigation_System::DefaultTraversalCostFunction(const int iWaypointIndex, const int iLinkIndex)
{
    return s_xHandler.m_pxWaypointStorage[iWaypointIndex].m_pxConnections[iLinkIndex].GetLength() +
           s_xHandler.m_pucWaypointWeights[iWaypointIndex] * s_xHandler.m_fWaypointWeightFactor;
}

// Route search with the default traversal cost.
// NOTE: not called in this file, so the build drops it; only its use of the default traversal cost is known.
void Asura_AI_Navigation_Handler::FindRoute(unsigned short *pusRoute, int &iLengthOfRoute, const int iBufferLength,
                                            const unsigned short usStart, const unsigned short usTarget,
                                            const unsigned int uPathfinderFlags)
{
    FindRouteCustom(pusRoute, iLengthOfRoute, iBufferLength, usStart, usTarget, uPathfinderFlags, 0,
                    Asura_AI_Navigation_System::DefaultTraversalCostFunction, 0, 0);
}

// A* search with custom cost, goal and link-flag callbacks, to a goal test or a target waypoint.
void Asura_AI_Navigation_Handler::FindRouteCustom(unsigned short *pusRoute, int &iLengthOfRoute, const int iBufferLength,
                                                  const unsigned short usStart, const unsigned int uPathfinderFlags,
                                                  float (*pfnCostToGoalEstFn)(const int),
                                                  float (*pfnTraversalCostFn)(const int, const int),
                                                  bool (*pfnGoalAchievedFn)(const int),
                                                  bool (*pfnLinkFlagsTestFn)(const unsigned short, const unsigned int))
{
    m_bRouteTargetValid = false;
    AStarSearch(pusRoute, iLengthOfRoute, iBufferLength, usStart, uPathfinderFlags, pfnCostToGoalEstFn,
                pfnTraversalCostFn, pfnGoalAchievedFn, pfnLinkFlagsTestFn);
}

void Asura_AI_Navigation_Handler::FindRouteCustom(unsigned short *pusRoute, int &iLengthOfRoute, const int iBufferLength,
                                                  const unsigned short usStart, const unsigned short usTarget,
                                                  const unsigned int uPathfinderFlags,
                                                  float (*pfnCostToGoalEstFn)(const int),
                                                  float (*pfnTraversalCostFn)(const int, const int),
                                                  bool (*pfnGoalAchievedFn)(const int),
                                                  bool (*pfnLinkFlagsTestFn)(const unsigned short, const unsigned int))
{
    m_bRouteTargetValid = true;
    m_usRouteTarget = usTarget;
    AStarSearch(pusRoute, iLengthOfRoute, iBufferLength, usStart, uPathfinderFlags, pfnCostToGoalEstFn,
                pfnTraversalCostFn, pfnGoalAchievedFn, pfnLinkFlagsTestFn);
}

// Nearest waypoint to a position in the given zone (251 = any zone): from the tree, then, if it finds none and
// bAllowLinearSearch is set, from every waypoint.
unsigned short Asura_AI_Navigation_Handler::FindWaypointNearestTo(const Asura_Vector_3 &xPosition,
                                                                  const unsigned char ucCurrentWaypointZone,
                                                                  const bool bWaypointMustContainCoord,
                                                                  const bool bAllowLinearSearch,
                                                                  const bool bSkipConnectionlessWaypoints)
{
    int iWaypointIndex = FindNearestWaypoint_TreeSearch(xPosition, 0, ucCurrentWaypointZone, bWaypointMustContainCoord,
                                                        bSkipConnectionlessWaypoints);
    if (iWaypointIndex == -1 && bAllowLinearSearch)
        iWaypointIndex = FindNearestWaypoint_LinearSearch(xPosition, 0, ucCurrentWaypointZone,
                                                          bWaypointMustContainCoord, true);
    return (unsigned short)iWaypointIndex;
}

// Tree search around a small box at the position for the nearest waypoint.
int Asura_AI_Navigation_Handler::FindNearestWaypoint_TreeSearch(const Asura_Vector_3 &xPosition, float *pfIOMinDistance,
                                                                const unsigned char ucCurrentWaypointZone,
                                                                const bool bWaypointMustContainCoord,
                                                                const bool bSkipConnectionlessWaypoints)
{
    if (!m_pxWaypointTree)
        return -1;

    Asura_Bounding_Box xBB;
    xBB.Reset();
    xBB.Set(xPosition);
    Asura_Vector_3 xP = xPosition;
    xP.x -= 0.5f;
    xP.z -= 0.5f;
    xP.y -= 1.0f;
    xBB.Set(xP);
    xP.x += 1.0f;
    xP.z += 1.0f;
    xP.y += 2.0f;
    xBB.Set(xP);

    Asura_AI_Navigation_System::s_pxWaypointCallbackTestPosition = &xPosition;
    Asura_AI_Navigation_System::s_fWaypointCallbackMinDistance = pfIOMinDistance ? *pfIOMinDistance : 1.0e30f;
    Asura_AI_Navigation_System::s_ucWaypointCallbackWaypointZone = ucCurrentWaypointZone;
    Asura_AI_Navigation_System::s_bWaypointCallbackShouldContainPosition = bWaypointMustContainCoord;
    Asura_AI_Navigation_System::s_bWaypointCallbackShouldSkipConnectionlessWaypoints = bSkipConnectionlessWaypoints;
    Asura_AI_Navigation_System::s_iWaypointCallbackWaypointID = -1;
    Asura_AI_Navigation_System::s_pxWaypointCallbackHandler = this;
    m_pxWaypointTree->TestTree(xBB, Asura_AI_Navigation_System::WaypointTreeCallback);
    Asura_AI_Navigation_System::s_pxWaypointCallbackHandler = 0;

    if (pfIOMinDistance)
        *pfIOMinDistance = Asura_AI_Navigation_System::s_fWaypointCallbackMinDistance;
    return Asura_AI_Navigation_System::s_iWaypointCallbackWaypointID;
}

// Linear search of every waypoint for the nearest one.
int Asura_AI_Navigation_Handler::FindNearestWaypoint_LinearSearch(const Asura_Vector_3 &xPosition, float *pfIOMinDistance,
                                                                  const unsigned char ucCurrentWaypointZone,
                                                                  const bool bWaypointMustContainCoord,
                                                                  const bool bSkipConnectionlessWaypoints)
{
    float fMin = pfIOMinDistance ? *pfIOMinDistance : 1.0e30f;
    int iWaypointID = -1;

    for (int i = 0; i < m_usNumWaypoints; i++) {
        if (m_pxWaypointStorage[i].m_ucNumConnections == 0 && bSkipConnectionlessWaypoints)
            continue;

        if (ucCurrentWaypointZone != 251 && ucCurrentWaypointZone != m_pxWaypointStorage[i].m_ucZone)
            continue;

        Asura_Vector_3 xDisp = xPosition - m_pxWaypointStorage[i].m_xPosition;
        float fDist = xDisp.Magnitude() - m_pxWaypointStorage[i].m_fRadius;
        if (fDist > fMin)
            continue;

        if (!bWaypointMustContainCoord || fDist < 0.0f) {
            fMin = fDist;
            iWaypointID = i;
        }
    }

    if (pfIOMinDistance)
        *pfIOMinDistance = fMin;
    return iWaypointID;
}

// True when the position is inside the waypoint's radius.
bool Asura_AI_Navigation_Handler::IsPositionInWaypoint(const Asura_Vector_3 &xPosition, const int iWaypointID)
{
    if (iWaypointID < 0)
        return false;
    if (iWaypointID >= m_usNumWaypoints)
        return false;

    Asura_Vector_3 xOffset = m_pxWaypointStorage[iWaypointID].m_xPosition - xPosition;
    float fRadius = m_pxWaypointStorage[iWaypointID].m_fRadius;
    return xOffset.MagnitudeSquared() < fRadius * fRadius;
}

// True when the position is inside its nearest waypoint in any zone.
bool Asura_AI_Navigation_Handler::IsPositionInWaypoint(const Asura_Vector_3 &xPosition)
{
    unsigned short usWaypoint = FindWaypointNearestTo(xPosition, 251, false, true, true);
    Asura_Vector_3 xOffset = m_pxWaypointStorage[usWaypoint].m_xPosition - xPosition;
    float fRadius = m_pxWaypointStorage[usWaypoint].m_fRadius;
    return xOffset.MagnitudeSquared() < fRadius * fRadius;
}

// Adds to a waypoint's weight, up to 255.
void Asura_AI_Navigation_Handler::AddWaypointWeight(const unsigned short usWaypointIndex, const unsigned char ucWeight)
{
    if (!m_pucWaypointWeights)
        return;
    int iWeight = ucWeight + m_pucWaypointWeights[usWaypointIndex];
    m_pucWaypointWeights[usWaypointIndex] = iWeight < 255 ? iWeight : 255;
}

// Takes from a waypoint's weight, down to 0.
void Asura_AI_Navigation_Handler::RemoveWaypointWeight(const unsigned short usWaypointIndex, const unsigned char ucWeight)
{
    if (!m_pucWaypointWeights)
        return;
    int iWeight = m_pucWaypointWeights[usWaypointIndex] - ucWeight;
    m_pucWaypointWeights[usWaypointIndex] = iWeight > 0 ? iWeight : 0;
}

// Calls back for every waypoint in the box; returns the test result.
int Asura_AI_Navigation_Handler::TestWaypointsInBB(const Asura_Bounding_Box &xBB, bool (*pfnCallback)(unsigned short))
{
    if (m_pxWaypointTree)
        m_pxWaypointTree->TestTree(xBB, pfnCallback);
    return Asura_AI_Navigation_System::s_iTestWaypointsResult;
}

// Lock counts a connection's blocks and sets its blocked flag on the first; unlock clears the flag when the count
// gets back to zero.
void Asura_AI_Navigation_Handler::MarkConnectionAsBlocked(const Asura_AI_NavConnection_Index xConnectionIndex,
                                                          const bool bLocked)
{
    if (xConnectionIndex.m_usWaypointIndex >= m_usNumWaypoints)
        return;
    if (xConnectionIndex.m_usConnectionIndex >=
        m_pxWaypointStorage[xConnectionIndex.m_usWaypointIndex].m_ucNumConnections)
        return;

    if (bLocked) {
        m_pxWaypointStorage[xConnectionIndex.m_usWaypointIndex]
            .m_pxConnections[xConnectionIndex.m_usConnectionIndex].m_usBlockCount++;
        if (!(m_pxWaypointStorage[xConnectionIndex.m_usWaypointIndex]
                  .m_pxConnections[xConnectionIndex.m_usConnectionIndex].m_usFlags & 1)) {
            m_pxWaypointStorage[xConnectionIndex.m_usWaypointIndex]
                .m_pxConnections[xConnectionIndex.m_usConnectionIndex].m_usFlags |= 1;
            m_bConnectionChangedThisFrame = true;
        }
    } else {
        m_pxWaypointStorage[xConnectionIndex.m_usWaypointIndex]
            .m_pxConnections[xConnectionIndex.m_usConnectionIndex].m_usBlockCount--;
        if ((m_pxWaypointStorage[xConnectionIndex.m_usWaypointIndex]
                 .m_pxConnections[xConnectionIndex.m_usConnectionIndex].m_usFlags & 1) &&
            m_pxWaypointStorage[xConnectionIndex.m_usWaypointIndex]
                    .m_pxConnections[xConnectionIndex.m_usConnectionIndex].m_usBlockCount == 0) {
            m_pxWaypointStorage[xConnectionIndex.m_usWaypointIndex]
                .m_pxConnections[xConnectionIndex.m_usConnectionIndex].m_usFlags &= ~1;
            m_bConnectionChangedThisFrame = true;
        }
    }
}

// NOTE: original compiled with dead-assignment removal off here.
#pragma opt_dead_assignments off
void Asura_AI_Navigation_Handler::InitialiseAStarStorage()
{
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_WAYPOINT);

    if (m_pxAStarList) { delete[] m_pxAStarList; m_pxAStarList = 0; }
    if (m_usNumWaypoints == 0) m_pxAStarList = 0; else m_pxAStarList = new Asura_AStar[m_usNumWaypoints];

    for (unsigned short us = 0; us < m_usNumWaypoints; us++) {
        m_pxAStarList[us].m_iIndex = us;
    }

    if (m_pxAStarOpenClosedVector) { delete[] m_pxAStarOpenClosedVector; m_pxAStarOpenClosedVector = 0; }
    if (m_usNumWaypoints == 0) m_pxAStarOpenClosedVector = 0;
    else m_pxAStarOpenClosedVector = new Asura_OpenClosed[m_usNumWaypoints];

    if (m_pxAStarOpenList) { delete[] m_pxAStarOpenList; m_pxAStarOpenList = 0; }
    if (m_usNumWaypoints == 0) m_pxAStarOpenList = 0;
    else m_pxAStarOpenList = new Asura_AStar_OpenList_Elem[m_usNumWaypoints];

    Asura_ResourceAllocator::PopResource();
}

// Adds a node to the open list with its total cost.
#pragma opt_dead_assignments reset

inline void Asura_AI_Navigation_Handler::AddNodeToOpenList(const Asura_AStar *pxNode)
{
    m_pxAStarOpenList[m_iNumElemsInOpenList].m_fTotalCost = pxNode->m_fCostToHere + pxNode->m_fCostToGoal;
    m_pxAStarOpenList[m_iNumElemsInOpenList].m_iIndex = pxNode->m_iIndex;
    m_iNumElemsInOpenList++;
}

// NOTE: original compiled with live-range splitting on for the search.
// A* search from usStart until the goal test passes. Route written backwards from the end node; left empty if it
// doesn't fit in the buffer.
#pragma opt_scalarizeliveranges on
void Asura_AI_Navigation_Handler::AStarSearch(unsigned short *pusRoute, int &iLengthOfRoute, const int iBufferLength,
                                              const unsigned short usStart, const unsigned int uPathfinderFlags,
                                              float (*pfnCostToGoalEstFn)(const int),
                                              float (*pfnTraversalCostFn)(const int, const int),
                                              bool (*pfnGoalAchievedFn)(const int),
                                              bool (*pfnLinkFlagsTestFn)(const unsigned short, const unsigned int))
{
    if (usStart >= m_usNumWaypoints) {
        iLengthOfRoute = 0;
        return;
    }
    if (m_usNumWaypoints == 0) {
        iLengthOfRoute = 0;
        return;
    }
    if (m_bRouteTargetValid &&
        m_pxWaypointStorage[usStart].m_ucZone != m_pxWaypointStorage[m_usRouteTarget].m_ucZone) {
        iLengthOfRoute = 0;
        return;
    }

    m_iNumElemsInOpenList = 0;
    Asura_Mem::Platform_Set(m_pxAStarOpenClosedVector, 0, m_usNumWaypoints * sizeof(Asura_OpenClosed));

    int iCurrentIndex = usStart;
    Asura_AStar *pxCurrentNode = &m_pxAStarList[usStart];
    Asura_OpenClosed *pxCurrentOpenClosed;

    m_pxAStarOpenClosedVector[usStart].m_bOpen = true;
    pxCurrentNode->m_fCostToHere = 0.0f;
    pxCurrentNode->m_fCostToGoal = pfnCostToGoalEstFn(iCurrentIndex);
    pxCurrentNode->m_pxParent = 0;

    AddNodeToOpenList(pxCurrentNode);

    while ((pxCurrentNode = GetOpenListNode()) != 0) {
        iCurrentIndex = pxCurrentNode->m_iIndex;
        pxCurrentOpenClosed = &m_pxAStarOpenClosedVector[iCurrentIndex];

        if (pfnGoalAchievedFn(iCurrentIndex))
            break;

        for (int i = 0; i < m_pxWaypointStorage[iCurrentIndex].m_ucNumConnections; i++) {
            if (pfnLinkFlagsTestFn(m_pxWaypointStorage[iCurrentIndex].m_pxConnections[i].m_usFlags,
                                   uPathfinderFlags))
                continue;

            int iIndex = m_pxWaypointStorage[iCurrentIndex].m_pxConnections[i].m_usIndex;
            Asura_AStar *pxNewNode = &m_pxAStarList[iIndex];
            Asura_OpenClosed *pxNewOpenClosed = &m_pxAStarOpenClosedVector[iIndex];

            float fNewCostToHere = pxCurrentNode->m_fCostToHere + pfnTraversalCostFn(iCurrentIndex, i);

            if ((pxNewOpenClosed->m_bOpen || pxNewOpenClosed->m_bClosed) &&
                pxNewNode->m_fCostToHere <= fNewCostToHere)
                continue;

            pxNewNode->m_pxParent = pxCurrentNode;
            pxNewNode->m_fCostToHere = fNewCostToHere;
            pxNewNode->m_fCostToGoal = pfnCostToGoalEstFn(iIndex);

            pxNewOpenClosed->m_bClosed = false;
            pxNewOpenClosed->m_bOpen = true;

            AddNodeToOpenList(pxNewNode);
        }

        pxCurrentOpenClosed->m_bClosed = true;
        pxCurrentOpenClosed->m_bOpen = false;
    }

    Asura_AStar *pxSavedEndNode = pxCurrentNode;
    iLengthOfRoute = 0;
    while (pxCurrentNode) {
        iLengthOfRoute++;
        pxCurrentNode = pxCurrentNode->m_pxParent;
    }

    if (iLengthOfRoute >= iBufferLength) {
        iLengthOfRoute = 0;
        return;
    }

    int iIndex = iLengthOfRoute - 1;
    while (pxSavedEndNode) {
        pusRoute[iIndex--] = pxSavedEndNode->m_iIndex;
        pxSavedEndNode = pxSavedEndNode->m_pxParent;
    }
}

#pragma opt_scalarizeliveranges reset

// Open-list node with the lowest total cost, or 0 if the list is empty.
Asura_AStar *Asura_AI_Navigation_Handler::GetOpenListNode()
{
    float fMinCost = 1.0e30f;
    int iIndex = -1;
    int iArgmin = -1;

    for (int i = 0; i < m_iNumElemsInOpenList; i++) {
        if (m_pxAStarOpenList[i].m_fTotalCost < fMinCost) {
            fMinCost = m_pxAStarOpenList[i].m_fTotalCost;
            iIndex = m_pxAStarOpenList[i].m_iIndex;
            iArgmin = i;
        }
    }

    if (iIndex == -1)
        return 0;

    m_pxAStarOpenList[iArgmin] = m_pxAStarOpenList[m_iNumElemsInOpenList - 1];
    m_iNumElemsInOpenList--;
    return &m_pxAStarList[iIndex];
}
