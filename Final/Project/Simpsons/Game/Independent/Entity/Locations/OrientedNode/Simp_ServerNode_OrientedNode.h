#ifndef SIMP_SERVERNODE_ORIENTEDNODE_H
#define SIMP_SERVERNODE_ORIENTEDNODE_H
// Game-side oriented node, used as a guard point: the engine oriented node plus the guard points it links to.
#include "Asura_ServerNode_OrientedNode.h"
#include "Asura_HashedList.h"

// Guard point. Lists the guids of the guard points linked to it. Every one is kept in s_xList.
class Simp_ServerNode_OrientedNode : public Asura_ServerNode_OrientedNode {
public:
    inline Simp_ServerNode_OrientedNode(unsigned int uGUID);
    virtual ~Simp_ServerNode_OrientedNode();
    static void CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr);
    virtual void InitialiseFromChunkBuffer(const char *&pcChunkBfr);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    static Asura_Hashed_List<Simp_ServerNode_OrientedNode> s_xList;
    // Looks up a node by guid (skipping destroyed nodes and deleted entries), and reads a linked guard point's guid
    // (999 when the index is past the count).
    static Simp_ServerNode_OrientedNode *FindEntity(unsigned int guid)
    {
        Simp_ServerNode_OrientedNode *pxNode;
        Asura_Hashed_Node<Simp_ServerNode_OrientedNode> *node;
        if (guid == 999) return 0;
        for (node = s_xList.m_ppxHeadOfList[guid & (s_xList.m_uHashSize - 1)]; node; node = node->m_pxNext) {
            pxNode = node->m_pxObject;
            if (guid == pxNode->GetGuid() && !pxNode->IsDestroyed() && !node->m_bDeleted)
                return pxNode;
        }
        return 0;
    }
    unsigned int GetLinkedGuardpointGuid(int i) const
    {
        return i < m_iNumLinkedGuardpoints ? m_puLinkedGuardpointGuids[i] : 999;
    }
    int m_iNumLinkedGuardpoints;                          // 0x34
    unsigned int *m_puLinkedGuardpointGuids;              // 0x38
};
typedef char SimpServerNodeOrientedNodeGuidsOffset[(unsigned)&((Simp_ServerNode_OrientedNode *)0)->m_puLinkedGuardpointGuids == 56 ? 1 : -1];
typedef char SimpServerNodeOrientedNodeSize[sizeof(Simp_ServerNode_OrientedNode) == 60 ? 1 : -1];

#endif
