#ifndef AXON_GAMESCENE_ASTAR_H
#define AXON_GAMESCENE_ASTAR_H

#include "Asura_Vector_3.h"

class Asura_ServerEntity_Node;
// A* search node over the gamescene nodes: costs, open / closed state, node it was reached from.
class Axon_Gamescene_AStar_Node {
public:
    float m_fCostToHere;                        // 0x00
    float m_fCostToGoal;                        // 0x04
    float m_fTotalCost;                         // 0x08
    int m_iIndex;                               // 0x0C
    bool m_bOpen;                               // 0x10
    bool m_bClosed;                             // 0x11
    Axon_Gamescene_AStar_Node *m_pxParent;      // 0x14
    unsigned int m_uNavWidgetGuid;              // 0x18
};
typedef char AxonGamesceneAStarNodeSize[sizeof(Axon_Gamescene_AStar_Node) == 28 ? 1 : -1];

//-----------------------------------------------------------------------------
// Purpose: A* route finding between gamescene nodes; gives the next link to take towards a target node.
//-----------------------------------------------------------------------------
class Axon_Gamescene_AStar_System {
public:
    static void ProcessLink(const unsigned int uGuid, Axon_Gamescene_AStar_Node *pxCurrentNode);
    static bool GetNextLinkToTake(const Asura_ServerEntity_Node *pxCurrent, const unsigned int uTargetGuid,
                                  unsigned int &uLinkToTake, bool bRejectLockedLinks);
private:
    static void InitialiseArrayIfNecessary();
public:
    static Axon_Gamescene_AStar_Node *GetOpenListNode();
    static Axon_Gamescene_AStar_Node *GetAStarNode(const Asura_ServerEntity_Node *pxNode);
    static float GetCostOfTravel(const unsigned int uLinkGuid);
    static float GoalCostEstimate(const Asura_ServerEntity_Node *pxNode);

private:
    static Axon_Gamescene_AStar_Node *s_pxAStarList;
    static unsigned int s_uAStarListSize;
    static Asura_Vector_3 s_xGoalCostEstimateLocation;
    static float s_fGoalCostEstimateDistance;
};

#endif
