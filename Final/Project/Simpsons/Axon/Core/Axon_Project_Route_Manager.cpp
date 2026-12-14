// Project AI route manager. Route memory: three pools (16, 32, 64 waypoints) + one pre-allocated longest route.
// The rest is A* callbacks over the current navigation handler's waypoints (goal tests, cost estimates, per-
// behaviour traversal costs), plus current-waypoint tracking, stripping redundant waypoints from a route, blocked
// waypoints, and the mob centre around Marge.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Axon_Project_Route_Manager.h"
#include "Asura_AI_Navigation_System.h"
#include "Asura_AI_Navigation.h"
#include "Asura_mempool.h"
#include "Asura_Vector_3.h"
#include "Asura_Maths.h"
#include "Asura_Maths_Scalar.h"
#include "Asura_PlatformSqrt.h"
#include "Asura_HashedList.h"
#include "Simp_ServerActor_NPC.h"
#include "Simp_ServerEntity_Player.h"
#include "Axon_Project_Brain.h"
#include "Axon_Behaviour.h"
#include "Simp_GUIDs.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_Vector_3 Axon_Project_Route_Manager::s_xDestinationWaypointPosition;
Asura_Vector_3 Axon_Project_Route_Manager::s_xAIPosition;
Asura_Vector_3 Axon_Project_Route_Manager::s_xThreatPosition;
Asura_Vector_3 Axon_Project_Route_Manager::s_xMobCentre;
int Axon_Project_Route_Manager::s_iDestinationWaypointIndex = -1;
int Axon_Project_Route_Manager::s_iLargestRouteLength = 64;
int Axon_Project_Route_Manager::s_iNumLongMempools = 8;
int Axon_Project_Route_Manager::s_iNumMediumMempools = 8;
int Axon_Project_Route_Manager::s_iNumShortMempools = 30;
unsigned int Axon_Project_Route_Manager::s_uRouteWaypointWeightAddition = 3;
bool Axon_Project_Route_Manager::s_bEnableWaypointWeights = true;
float Axon_Project_Route_Manager::s_fRequiredRange;
float Axon_Project_Route_Manager::s_fFollowActorRequiredRangeSq;
float Axon_Project_Route_Manager::s_fMobRequiredRangeSq;
Asura_AI_Navigation_Handler *Axon_Project_Route_Manager::s_pxNavHandler;
Asura_Mempool *Axon_Project_Route_Manager::s_pxLongRouteMempool;
Asura_Mempool *Axon_Project_Route_Manager::s_pxMediumRouteMempool;
Asura_Mempool *Axon_Project_Route_Manager::s_pxShortRouteMempool;
Asura_Mempool *Axon_Project_Route_Manager::s_pxPreAllocatedRouteMempool;
void *Axon_Project_Route_Manager::s_pxPreAllocatedRouteBuffer;

void Axon_Project_Route_Manager::InitialiseRouteMempool()
{
    s_pxLongRouteMempool = new Asura_Mempool(64 * sizeof(unsigned short), s_iNumLongMempools);
    s_pxMediumRouteMempool = new Asura_Mempool(32 * sizeof(unsigned short), s_iNumMediumMempools);
    s_pxShortRouteMempool = new Asura_Mempool(16 * sizeof(unsigned short), s_iNumShortMempools);
    s_pxPreAllocatedRouteMempool = new Asura_Mempool(s_iLargestRouteLength * sizeof(unsigned short), 1);
    s_pxPreAllocatedRouteBuffer = s_pxPreAllocatedRouteMempool->Allocate();
}

void Axon_Project_Route_Manager::ShutdownRouteMempool()
{
    delete s_pxLongRouteMempool;
    s_pxLongRouteMempool = 0;
    delete s_pxMediumRouteMempool;
    s_pxMediumRouteMempool = 0;
    delete s_pxShortRouteMempool;
    s_pxShortRouteMempool = 0;
    s_pxPreAllocatedRouteMempool->Deallocate(s_pxPreAllocatedRouteBuffer);
    delete s_pxPreAllocatedRouteMempool;
    s_pxPreAllocatedRouteMempool = 0;
}

void *Axon_Project_Route_Manager::AllocateMemory(int iRouteLength, int &iAllocatedSize)
{
    if (iRouteLength <= 16) {
        iAllocatedSize = 16 * sizeof(unsigned short);
        return s_pxShortRouteMempool->Allocate();
    }
    if (iRouteLength <= 32) {
        iAllocatedSize = 32 * sizeof(unsigned short);
        return s_pxMediumRouteMempool->Allocate();
    }
    if (iRouteLength <= 64) {
        iAllocatedSize = 64 * sizeof(unsigned short);
        return s_pxLongRouteMempool->Allocate();
    }
    iAllocatedSize = 0;
    return 0;
}

void Axon_Project_Route_Manager::DeallocateMemory(void *pvMemory)
{
    if (s_pxShortRouteMempool->AllocatedThisMemory(pvMemory)) {
        s_pxShortRouteMempool->Deallocate(pvMemory);
        return;
    }
    if (s_pxMediumRouteMempool->AllocatedThisMemory(pvMemory)) {
        s_pxMediumRouteMempool->Deallocate(pvMemory);
        return;
    }
    if (s_pxLongRouteMempool->AllocatedThisMemory(pvMemory))
        s_pxLongRouteMempool->Deallocate(pvMemory);
}

Asura_AI_Navigation_Handler *Axon_Project_Route_Manager::GetCurrentNavHandler()
{
    return &Asura_AI_Navigation_System::s_xHandler;
}

void Axon_Project_Route_Manager::SetAIPosition(const Asura_Vector_3 &xPosition)
{
    s_xAIPosition = xPosition;
}

void Axon_Project_Route_Manager::SetRouteDestination(const int iDestinationWaypoint)
{
    s_iDestinationWaypointIndex = iDestinationWaypoint;
    s_pxNavHandler = GetCurrentNavHandler();
    s_xDestinationWaypointPosition = s_pxNavHandler->GetWaypoint(iDestinationWaypoint)->m_xPosition;
}

void Axon_Project_Route_Manager::SetThreatPositionAndRequiredRange(const Asura_Vector_3 &xThreatPosition,
                                                                   const float fRequiredRange)
{
    s_xThreatPosition = xThreatPosition;
    s_fRequiredRange = fRequiredRange;
    s_pxNavHandler = GetCurrentNavHandler();
}

void Axon_Project_Route_Manager::SetMobRequiredRangeSq(const float fRangeSq)
{
    s_fMobRequiredRangeSq = fRangeSq;
}

void Axon_Project_Route_Manager::SetFollowActorRequiredRangeSq(const float fRangeSq)
{
    s_fFollowActorRequiredRangeSq = fRangeSq;
}

bool Axon_Project_Route_Manager::AwayFromThreatGoalAchievedFunction(const int iWaypoint)
{
    Asura_Vector_3 xDiff = s_pxNavHandler->GetWaypoint(iWaypoint)->m_xPosition - s_xThreatPosition;
    float fRange = xDiff.Magnitude();
    return fRange > s_fRequiredRange;
}

float Axon_Project_Route_Manager::AwayFromThreatGoalCostEstimate(const int iWaypoint)
{
    Asura_Vector_3 xDiff = s_pxNavHandler->GetWaypoint(iWaypoint)->m_xPosition - s_xThreatPosition;
    float fRange = xDiff.Magnitude();
    if (s_fRequiredRange > fRange)
        return s_fRequiredRange - fRange;
    return 0.0f;
}

// Link length (in hundredths) as the cost. Tripled when the link heads the same way the threat lies from the AI.
float Axon_Project_Route_Manager::AwayFromTraversalCostFunction(const int iWaypoint, const int iLink)
{
    Asura_AI_NavVertex *pxWaypoint = (Asura_AI_NavVertex *)s_pxNavHandler->GetWaypoint(iWaypoint);
    float fCost = pxWaypoint->m_pxConnections[iLink].m_usLength;
    fCost *= 0.01f;
    Asura_Vector_3 xToThreat = s_xThreatPosition - s_xAIPosition;
    xToThreat.Normalise();
    Asura_Vector_3 xLink = s_pxNavHandler->GetWaypoint(pxWaypoint->m_pxConnections[iLink].m_usIndex)->m_xPosition -
                           pxWaypoint->m_xPosition;
    xLink.Normalise();
    if (xToThreat * xLink > 0.0f)
        return 3.0f * fCost;
    return fCost;
}

bool Axon_Project_Route_Manager::GoalAchievedFunction(const int iWaypoint)
{
    return iWaypoint == s_iDestinationWaypointIndex;
}

bool Axon_Project_Route_Manager::FollowActorGoalAchievedFunction(const int iWaypoint)
{
    Asura_Vector_3 xWaypointPosition = s_pxNavHandler->GetWaypoint(iWaypoint)->m_xPosition;
    Asura_Vector_3 xDisp = xWaypointPosition - s_xDestinationWaypointPosition;
    if (xDisp.MagnitudeSquared() < s_fFollowActorRequiredRangeSq)
        return true;
    return false;
}

bool Axon_Project_Route_Manager::MobRangedGoalAchievedFunction(const int iWaypoint)
{
    Asura_Vector_3 xWaypointPosition = s_pxNavHandler->GetWaypoint(iWaypoint)->m_xPosition;
    Asura_Vector_3 xDisp = xWaypointPosition - s_xThreatPosition;
    if (xDisp.MagnitudeSquared() < s_fMobRequiredRangeSq)
        return true;
    return false;
}

float Axon_Project_Route_Manager::GoalCostEstimateFunction(const int iWaypoint)
{
    Asura_Vector_3 xDisp = s_pxNavHandler->GetWaypoint(iWaypoint)->m_xPosition - s_xDestinationWaypointPosition;
    return xDisp.Magnitude();
}

bool Axon_Project_Route_Manager::LinkFlagsTestFunction(const unsigned short usLinkFlags, const unsigned int uActorFlags)
{
    if (usLinkFlags & 0x1)
        return true;
    bool bCanJump = (uActorFlags >> 1) & 1;
    if ((usLinkFlags & 0x4) && !bCanJump)
        return true;
    bool bCanCrouch = uActorFlags & 1;
    if ((usLinkFlags & 0x2) && !bCanCrouch)
        return true;
    bool bCanFall = (uActorFlags >> 2) & 1;
    if (((usLinkFlags & 0x10) || (usLinkFlags & 0x800)) && !bCanFall)
        return true;
    if ((usLinkFlags & 0x200) && !(uActorFlags & 0x10000))
        return true;
    return false;
}

bool Axon_Project_Route_Manager::LardLadLinkFlagsTestFunction(const unsigned short usLinkFlags, const unsigned int)
{
    if (!(usLinkFlags & 0x400))
        return true;
    if (usLinkFlags & 0x1)
        return true;
    return false;
}

void Axon_Project_Route_Manager::ResetAIPosition()
{
    s_xAIPosition = Asura_Maths::ZeroVector3;
}

void Axon_Project_Route_Manager::ResetRouteDestination()
{
    s_iDestinationWaypointIndex = -1;
    s_xDestinationWaypointPosition = Asura_Maths::ZeroVector3;
    s_pxNavHandler = 0;
}

void Axon_Project_Route_Manager::ResetThreatPositionAndRequiredRange()
{
    s_xThreatPosition = Asura_Maths::ZeroVector3;
    s_fRequiredRange = 0.0f;
    s_pxNavHandler = 0;
}

// The current waypoint, or the nearest of its neighbours whose radius holds the position.
bool Axon_Project_Route_Manager::IsInCurrentOrNeighbouringWaypoint(const Asura_Vector_3 &xPosition,
                                                                   unsigned short &uCurrentWaypoint)
{
    unsigned short uNearestWaypoint;
    Asura_AI_Navigation_Handler *pxNavHandler = GetCurrentNavHandler();
    if (!pxNavHandler)
        return false;
    float fNearestDistanceSq = 1.0e30f;
    uNearestWaypoint = pxNavHandler->GetNumberOfWaypoints() + 1;
    if (uCurrentWaypoint > pxNavHandler->GetNumberOfWaypoints())
        return false;
    Asura_AI_NavVertex *pxWaypoint = pxNavHandler->GetWaypoint(uCurrentWaypoint);
    if (pxWaypoint) {
        Asura_Vector_3 xDiff = pxWaypoint->m_xPosition - xPosition;
        float fDistSq = xDiff.MagnitudeSquared();
        if (fDistSq < pxWaypoint->m_fRadius * pxWaypoint->m_fRadius) {
            fNearestDistanceSq = fDistSq;
            uNearestWaypoint = uCurrentWaypoint;
        }
        for (int i = 0; i < pxWaypoint->m_ucNumConnections; i++) {
            Asura_AI_NavConnection *pxConnection = pxWaypoint->m_pxConnections;
            Asura_AI_NavVertex *pxNeighbour = pxNavHandler->GetWaypoint(pxConnection[i].m_usIndex);
            Asura_Vector_3 xNeighbourDiff = pxNeighbour->m_xPosition - xPosition;
            float fNeighbourDistSq = xNeighbourDiff.MagnitudeSquared();
            if (fNeighbourDistSq < fNearestDistanceSq && fNeighbourDistSq < pxNeighbour->m_fRadius * pxNeighbour->m_fRadius) {
                fNearestDistanceSq = fNeighbourDistSq;
                uNearestWaypoint = pxConnection[i].m_usIndex;
            }
        }
    }
    if (uNearestWaypoint <= pxNavHandler->GetNumberOfWaypoints()) {
        uCurrentWaypoint = uNearestWaypoint;
        return true;
    }
    return false;
}

void Axon_Project_Route_Manager::UpdateCurrentWaypoint(const Asura_Vector_3 &xPosition, unsigned short &uCurrentWaypoint)
{
    Asura_AI_Navigation_Handler *pxNavHandler = GetCurrentNavHandler();
    if (pxNavHandler && !IsInCurrentOrNeighbouringWaypoint(xPosition, uCurrentWaypoint))
        uCurrentWaypoint = pxNavHandler->FindWaypointNearestTo(xPosition, 251, false, true, true);
}

bool Axon_Project_Route_Manager::CanStoreRespawnLocation(const Asura_Vector_3 &xPosition, unsigned short &uCurrentWaypoint)
{
    if (!IsInCurrentOrNeighbouringWaypoint(xPosition, uCurrentWaypoint)) {
        Asura_AI_Navigation_Handler *pxNavHandler = GetCurrentNavHandler();
        if (!pxNavHandler)
            return false;
        uCurrentWaypoint = pxNavHandler->FindWaypointNearestTo(xPosition, 251, false, false, true);
        if (!pxNavHandler->IsPositionInWaypoint(xPosition, uCurrentWaypoint))
            return false;
    }
    return true;
}

void Axon_Project_Route_Manager::RemoveRedundantWaypointsFromRoute(unsigned short *pxRouteMemory, int &iRouteLength)
{
    if (!pxRouteMemory || iRouteLength <= 1)
        return;
    int iStartIndex = 0;
    int iEndIndex = 1;
    while (iEndIndex < iRouteLength) {
        unsigned short usStartWaypointIndex = pxRouteMemory[iStartIndex];
        Asura_AI_NavVertex *pxStartVertex = GetCurrentNavHandler()->GetWaypoint(usStartWaypointIndex);
        unsigned short usEndWaypointIndex = pxRouteMemory[iEndIndex];
        Asura_AI_NavVertex *pxEndVertex = GetCurrentNavHandler()->GetWaypoint(usEndWaypointIndex);
        if ((pxStartVertex->m_usFlags & 0x100) && (pxEndVertex->m_usFlags & 0x100))
            iStartIndex += 2;
        if ((pxStartVertex->m_usFlags & 0x200) && (pxEndVertex->m_usFlags & 0x200))
            iStartIndex += 2;
        for (iEndIndex = iStartIndex + 2; iEndIndex < iRouteLength; iEndIndex++) {
            Asura_AI_NavVertex *pxVertex = GetCurrentNavHandler()->GetWaypoint(pxRouteMemory[iEndIndex]);
            if ((pxVertex->m_usFlags & 0x100) && (GetCurrentNavHandler()->GetWaypoint(pxRouteMemory[iEndIndex - 1])->m_usFlags & 0x100))
                break;
            if (pxVertex->m_usFlags & 0x200)
                break;
            if (!PathStaysInWaypointSpace(usStartWaypointIndex, pxStartVertex, pxRouteMemory[iEndIndex], pxVertex, 0.3f))
                break;
        }
        if (iEndIndex > iStartIndex + 2) {
            int iCopySource = iEndIndex - 1;
            int iCopyDest = iStartIndex + 1;
            while (iCopySource < iRouteLength)
                pxRouteMemory[iCopyDest++] = pxRouteMemory[iCopySource++];
            iRouteLength -= iEndIndex - iStartIndex - 2;
        }
        iStartIndex++;
        iEndIndex = iStartIndex + 2;
    }
}

void Axon_Project_Route_Manager::MarkWaypointAsBlocked(const unsigned short usWaypoint)
{
    Asura_AI_Navigation_Handler &xNavHandler = Asura_AI_Navigation_System::s_xHandler;
    Asura_AI_NavVertex *pxWaypoint = (Asura_AI_NavVertex *)xNavHandler.GetWaypoint(usWaypoint);
    if (!pxWaypoint)
        return;
    for (unsigned int u = 0; u < pxWaypoint->m_ucNumConnections; u++) {
        if (!(pxWaypoint->m_pxConnections[u].m_usFlags & 1)) {
            pxWaypoint->m_usFlags = pxWaypoint->m_usFlags & 0xFFFFFBFF;
            return;
        }
    }
    if (!(pxWaypoint->m_usFlags & 0x400))
        pxWaypoint->m_usFlags |= 0x400;
}

bool Axon_Project_Route_Manager::AtTargetPosition(const Asura_Vector_3 &xPosition, const Asura_Vector_3 &xTargetPosition,
                                                  const float fRange, const bool bIgnoreHeight)
{
    Asura_Vector_3 xCurrent(xPosition.x, 0.0f, xPosition.z);
    Asura_Vector_3 xTarget(xTargetPosition.x, 0.0f, xTargetPosition.z);
    if (bIgnoreHeight)
        return PSVECSquareDistance((const Vec *)&xCurrent, (const Vec *)&xTarget) < fRange;
    bool bResult = Asura_Maths::Abs(xPosition.y - xTargetPosition.y) < 1.5f;
    if (bResult)
        bResult = PSVECSquareDistance((const Vec *)&xCurrent, (const Vec *)&xTarget) < fRange;
    return bResult;
}

void Axon_Project_Route_Manager::UpdateMobCentre()
{
    s_xMobCentre = Asura_Maths::ZeroVector3;
    float fMobCount = 0.0f;
    Simp_ServerEntity_Player *pxMarge = Simp_ServerEntity_Player::FindPlayerForMetaGUID(SIMP_GUID_MARGE);
    if (!pxMarge)
        return;
    Asura_Vector_3 xMargePos = *pxMarge->GetPosition();
    Asura_Vector_3 xToPlayer = Asura_Maths::ZeroVector3;
    for (Asura_Hashed_List_ConstIt<Simp_ServerActor_NPC> xIt(&Simp_ServerActor_NPC::s_xMob); !xIt.Done();
         xIt.Next()) {
        Simp_ServerActor_NPC *pxMobMember = (Simp_ServerActor_NPC *)(xIt.GetCurrent());
        Asura_Vector_3 xMobPos = *pxMobMember->GetPosition();
        Axon_Behaviour *pxBehaviour = pxMobMember->m_pxBrain->m_pxFirstBehaviour;
        if ((pxBehaviour ? pxBehaviour->m_uType : 0) == 1022) {
            xToPlayer = xMargePos - xMobPos;
            float fToPlayerDistSq = xToPlayer.MagnitudeSquared();
            if (!(fToPlayerDistSq > 144.0f)) {
                s_xMobCentre += *pxMobMember->GetPosition();
                fMobCount += 1.0f;
            }
        }
    }
    if (fMobCount > 1.0f)
        s_xMobCentre /= fMobCount;
}

// The three tests of PathStaysInWaypointSpace.
static inline bool IsInsideWaypointRadius(const Asura_AI_NavVertex *pxWaypoint, const Asura_Vector_3 &xPosition,
                                          const float fRadiusModifier)
{
    return (pxWaypoint->m_xPosition - xPosition).Magnitude() <= pxWaypoint->m_fRadius - fRadiusModifier;
}

static inline bool RayLeavesWaypoint(const Asura_Vector_3 &xRayStart, const Asura_Vector_3 &xRayDirection,
                                     const Asura_AI_NavVertex *pxWaypoint, float &fRayDistance)
{
    Asura_Vector_3 xToCentre = xRayStart - pxWaypoint->m_xPosition;
    float fB = xRayDirection * xToCentre;
    float fC = xToCentre * xToCentre - (pxWaypoint->m_fRadius - fRayDistance) * (pxWaypoint->m_fRadius - fRayDistance);
    float fDiscriminant = fB * fB - 4.0f * fC;
    if (fDiscriminant > 0.0f) {
        fRayDistance = 0.5f * (-fB + AsuraPlatformSqrt(fDiscriminant));
        return true;
    }
    if (0.0f == fDiscriminant) {
        fRayDistance = 0.5f * -fB;
        return true;
    }
    return false;
}

static inline bool FindNeighbourContaining(const Asura_AI_NavVertex *pxWaypoint, const unsigned short usExcludeWaypoint,
                                           const Asura_Vector_3 &xPosition, const float fRadiusModifier,
                                           unsigned short &usNeighbourWaypoint)
{
    for (int i = 0; i < pxWaypoint->m_ucNumConnections; i++) {
        unsigned short usCandidate = pxWaypoint->m_pxConnections[i].m_usIndex;
        const Asura_AI_NavVertex *pxNeighbour = Axon_Project_Route_Manager::GetCurrentNavHandler()->GetWaypoint(usCandidate);
        if (usCandidate != usExcludeWaypoint &&
            (pxNeighbour->m_xPosition - xPosition).Magnitude() < pxNeighbour->m_fRadius - fRadiusModifier) {
            usNeighbourWaypoint = usCandidate;
            return true;
        }
    }
    return false;
}

bool Axon_Project_Route_Manager::PathStaysInWaypointSpace(const unsigned short usStartWaypoint,
                                                          const Asura_AI_NavVertex *pxStartVertex,
                                                          const unsigned short usEndWaypoint,
                                                          const Asura_AI_NavVertex *pxEndVertex,
                                                          const float fRadiusModifier)
{
    Asura_Vector_3 xRayDirection = pxEndVertex->m_xPosition - pxStartVertex->m_xPosition;
    xRayDirection.Normalise();
    Asura_Vector_3 xRayStart = pxStartVertex->m_xPosition;
    unsigned short usWPIndex = usStartWaypoint;
    unsigned short usPreviousWPIndex = usStartWaypoint;
    do {
        if (!IsInsideWaypointRadius(GetCurrentNavHandler()->GetWaypoint(usWPIndex), xRayStart, fRadiusModifier))
            return false;
        Asura_AI_NavVertex *pxWaypoint = GetCurrentNavHandler()->GetWaypoint(usWPIndex);
        unsigned int uNumConnections = pxWaypoint->m_ucNumConnections;
        for (unsigned int u = 0; u < uNumConnections; u++)
            if (pxWaypoint->m_pxConnections[u].m_usFlags & 1)
                return false;
        float fRayDistance = 0.0f;
        if (!RayLeavesWaypoint(xRayStart, xRayDirection, GetCurrentNavHandler()->GetWaypoint(usWPIndex), fRayDistance))
            return false;
        if (fRayDistance < 0.5f)
            fRayDistance = 0.5f;
        Asura_Vector_3 xPosOfIntersection = xRayStart + xRayDirection * fRayDistance;
        unsigned short usNeighbourWPIndex;
        if (!FindNeighbourContaining(GetCurrentNavHandler()->GetWaypoint(usWPIndex), usPreviousWPIndex, xPosOfIntersection,
                                     fRadiusModifier, usNeighbourWPIndex))
            return false;
        xRayStart = xPosOfIntersection;
        usPreviousWPIndex = usWPIndex;
        usWPIndex = usNeighbourWPIndex;
        if (usNeighbourWPIndex == usEndWaypoint)
            break;
    } while (true);
    return true;
}
