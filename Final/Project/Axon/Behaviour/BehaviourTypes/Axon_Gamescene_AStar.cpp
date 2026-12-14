// Gamescene A*. Runs over one array of A* nodes (one per gamescene node and spline, indexed by m_iAStarIndex) and
// returns the first link to take towards the target node.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Axon_Gamescene_AStar.h"
#include "Asura_ServerEntity_Node.h"
#include "Asura_ServerNode_GamesceneNode.h"
#include "Asura_ServerNode_GamesceneSpline.h"
#include "Asura_Maths.h"
#include "Asura_CodeFreeStatement.h"
#include "Asura_Entity_Classification.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Axon_Gamescene_AStar_Node *Axon_Gamescene_AStar_System::s_pxAStarList;
unsigned int Axon_Gamescene_AStar_System::s_uAStarListSize;
Asura_Vector_3 Axon_Gamescene_AStar_System::s_xGoalCostEstimateLocation = Asura_Maths::ZeroVector3;
float Axon_Gamescene_AStar_System::s_fGoalCostEstimateDistance;

// A* node for a gamescene node or spline. Splines (classification 60) and nodes (55) keep their own index.
inline Axon_Gamescene_AStar_Node *Axon_Gamescene_AStar_System::GetAStarNode(const Asura_ServerEntity_Node *pxNode)
{
    if (pxNode->GetClassification() == AsuraEntityClass_GamesceneSpline)
        return &s_pxAStarList[((const Asura_ServerNode_GamesceneSpline *)pxNode)->m_iAStarIndex];
    return &s_pxAStarList[((const Asura_ServerNode_GamesceneNode *)pxNode)->m_iAStarIndex];
}

inline float Axon_Gamescene_AStar_System::GetCostOfTravel(const unsigned int uLinkGuid)
{
    const Asura_ServerEntity_Node *pxLink = Asura_ServerEntity_Node::FindNode(uLinkGuid);
    if (pxLink->GetClassification() == AsuraEntityClass_GamesceneSpline)
        return ((const Asura_ServerNode_Spline *)pxLink)->GetCumulativeDistance(-1);
    return 0.0f;
}

inline float Axon_Gamescene_AStar_System::GoalCostEstimate(const Asura_ServerEntity_Node *pxNode)
{
    if (s_fGoalCostEstimateDistance == 0.0f)
        return (pxNode->m_xPosition - s_xGoalCostEstimateLocation).Magnitude();
    if (s_fGoalCostEstimateDistance < 0.0f)
        return Asura_Maths::Max(0.0f, s_fGoalCostEstimateDistance -
                                      (pxNode->m_xPosition - s_xGoalCostEstimateLocation).Magnitude());
    return Asura_Maths::Max(0.0f, (pxNode->m_xPosition - s_xGoalCostEstimateLocation).Magnitude() -
                                  s_fGoalCostEstimateDistance);
}

// Opens or improves the A* node at the far end of a link.
void Axon_Gamescene_AStar_System::ProcessLink(const unsigned int uGuid, Axon_Gamescene_AStar_Node *pxCurrentNode)
{
    Asura_ServerEntity_Node *pxLinkNode = Asura_ServerEntity_Node::FindNode(uGuid);
    Axon_Gamescene_AStar_Node *pxNewNode;
    // DOES_NOTHING: release-disabled statements of the original; they emit no code.
    ASURA_CODE_FREE_STATEMENT;
    ASURA_CODE_FREE_STATEMENT;

    pxNewNode = GetAStarNode(pxLinkNode);

    float fNewCostToHere = pxCurrentNode->m_fCostToHere + GetCostOfTravel(pxNewNode->m_uNavWidgetGuid);

    if ((pxNewNode->m_bOpen || pxNewNode->m_bClosed) && pxNewNode->m_fCostToHere <= fNewCostToHere)
        return;

    pxNewNode->m_pxParent = pxCurrentNode;
    pxNewNode->m_fCostToHere = fNewCostToHere;
    pxNewNode->m_fCostToGoal = GoalCostEstimate(pxLinkNode);
    pxNewNode->m_fTotalCost = pxNewNode->m_fCostToHere + pxNewNode->m_fCostToGoal;

    pxNewNode->m_bClosed = false;
    pxNewNode->m_bOpen = true;
}

// The open node with the lowest total cost, or none.
inline Axon_Gamescene_AStar_Node *Axon_Gamescene_AStar_System::GetOpenListNode()
{
    Axon_Gamescene_AStar_Node *pxOpenNode = 0;
    float fLowestCost = 1.0e30f;
    for (unsigned int i = 0; i < s_uAStarListSize; i++)
    {
        if (s_pxAStarList[i].m_bOpen && fLowestCost > s_pxAStarList[i].m_fTotalCost)
        {
            fLowestCost = s_pxAStarList[i].m_fTotalCost;
            pxOpenNode = &s_pxAStarList[i];
        }
    }
    return pxOpenNode;
}

// Path from the current node to the target; returns its first link. Locked shared nodes can be rejected.

bool Axon_Gamescene_AStar_System::GetNextLinkToTake(const Asura_ServerEntity_Node *pxCurrent, const unsigned int uTargetGuid,
                                                    unsigned int &uLinkToTake, bool bRejectLockedLinks)
{
    if (!pxCurrent)
    {
        return false;
    }
    if (uTargetGuid == pxCurrent->GetGuid())
    {
        return false;
    }

    InitialiseArrayIfNecessary();

    s_xGoalCostEstimateLocation = Asura_ServerEntity_Node::FindNode(uTargetGuid)->m_xPosition;
    s_fGoalCostEstimateDistance = 0.0f;

    if (!s_uAStarListSize)
    {
        return false;
    }
    for (unsigned int i = 0; i < s_uAStarListSize; i++)
    {
        s_pxAStarList[i].m_bOpen = false;
        s_pxAStarList[i].m_bClosed = false;
    }

    Axon_Gamescene_AStar_Node *pxCurrentNode =
        &s_pxAStarList[pxCurrent->GetClassification() == AsuraEntityClass_GamesceneSpline
                           ? ((const Asura_ServerNode_GamesceneSpline *)pxCurrent)->m_iAStarIndex
                           : ((const Asura_ServerNode_GamesceneNode *)pxCurrent)->m_iAStarIndex];

    pxCurrentNode->m_bOpen = true;
    pxCurrentNode->m_fCostToHere = 0.0f;
    pxCurrentNode->m_fCostToGoal = GoalCostEstimate(pxCurrent);
    pxCurrentNode->m_fTotalCost = pxCurrentNode->m_fCostToGoal + pxCurrentNode->m_fCostToHere;
    pxCurrentNode->m_pxParent = 0;

    bool bSuccess = false;
    while ((pxCurrentNode = GetOpenListNode()) != 0)
    {
        const Asura_ServerEntity_Node *pxNode =
            Asura_ServerEntity_Node::FindNode(pxCurrentNode->m_uNavWidgetGuid);
        bool bReject = false;
        if (bRejectLockedLinks && pxNode != pxCurrent)
        {
            if (pxNode->GetClassification() == AsuraEntityClass_GamesceneNode) bReject = ((const Asura_ServerNode_GamesceneNode *)pxNode)->m_bLockedDueToShare;
        }
        if (!bReject)
        {
            if (pxCurrentNode->m_uNavWidgetGuid == uTargetGuid)
            {
                bSuccess = true;
                break;
            }

            if (pxNode->GetClassification() == AsuraEntityClass_GamesceneSpline)
            {
                ProcessLink(((const Asura_ServerNode_GamesceneSpline *)pxNode)->m_uTargetNode, pxCurrentNode);
            }
            for (unsigned int c = 0; c < pxNode->m_uNumberOfSplines; c++)
            {
                ProcessLink(pxNode->m_puSplines[c], pxCurrentNode);
            }
        }
        pxCurrentNode->m_bClosed = true;
        pxCurrentNode->m_bOpen = false;
    }

    if (!bSuccess)
    {
        return false;
    }
    uLinkToTake = pxCurrent->GetGuid();

    if (pxCurrentNode)
    {
        while (pxCurrentNode->m_pxParent)
        {
            if (!pxCurrentNode->m_pxParent->m_pxParent)
            {
                uLinkToTake = pxCurrentNode->m_uNavWidgetGuid;
                break;
            }
            pxCurrentNode = pxCurrentNode->m_pxParent;
        }
    }
    return true;
}

void Axon_Gamescene_AStar_System::InitialiseArrayIfNecessary()
{
    if (!s_pxAStarList)
    {
        s_uAStarListSize = 0;

        for (Asura_Hashed_List_ConstIt<Asura_ServerNode_GamesceneNode> xIt(&Asura_ServerNode_GamesceneNode::s_xGamesceneNodeList); !xIt.Done(); xIt.Next())
        {
            s_uAStarListSize++;
        }
        for (Asura_Hashed_List_ConstIt<Asura_ServerNode_GamesceneSpline> xIt(&Asura_ServerNode_GamesceneSpline::s_xGamesceneSplineList); !xIt.Done(); xIt.Next())
        {
            s_uAStarListSize++;
        }

        if (s_uAStarListSize)
        {
            s_pxAStarList = new Axon_Gamescene_AStar_Node[s_uAStarListSize];
            int iCount = 0;
            for (Asura_Hashed_List_It<Asura_ServerNode_GamesceneNode> xIt(&Asura_ServerNode_GamesceneNode::s_xGamesceneNodeList); !xIt.Done(); xIt.Next())
            {
                Asura_ServerNode_GamesceneNode *pxNode = xIt.GetCurrent();
                s_pxAStarList[iCount].m_iIndex = iCount;
                s_pxAStarList[iCount].m_uNavWidgetGuid = pxNode->Guid;
                pxNode->m_iAStarIndex = iCount;
                iCount++;
            }

            for (Asura_Hashed_List_It<Asura_ServerNode_GamesceneSpline> xIt(&Asura_ServerNode_GamesceneSpline::s_xGamesceneSplineList); !xIt.Done(); xIt.Next())
            {
                Asura_ServerNode_GamesceneSpline *pxSpline = xIt.GetCurrent();
                s_pxAStarList[iCount].m_iIndex = iCount;
                s_pxAStarList[iCount].m_uNavWidgetGuid = pxSpline->Guid;
                pxSpline->m_iAStarIndex = iCount;
                iCount++;
            }
        }
    }
}
