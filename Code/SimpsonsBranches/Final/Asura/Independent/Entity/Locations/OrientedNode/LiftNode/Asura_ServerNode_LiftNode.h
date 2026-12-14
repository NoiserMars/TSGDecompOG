#ifndef ASURA_SERVERNODE_LIFTNODE_H
#define ASURA_SERVERNODE_LIFTNODE_H

#include "Asura_ServerNode_OrientedNode.h"
#include "Asura_HashedList.h"
#include "Asura_Entity_Classification.h"

// Lift route node. The lift can be told to stop here; arrival messages go out when it arrives. Kept in a list
// keyed by guid.
class Asura_ServerNode_LiftNode : public Asura_ServerNode_OrientedNode {
public:
    inline Asura_ServerNode_LiftNode(unsigned int uGuid);
    virtual ~Asura_ServerNode_LiftNode();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual bool IsBaseOrDerivativeOf(unsigned short usClassification) const;
    void SendOnArrivalMessages();
    bool GetStopHere() const { return m_bStopHere; }
    static Asura_ServerNode_LiftNode *FindEntity(const unsigned int uGuid) { return s_xNodeList.FindObject(uGuid, false); }
    static void CreateFromChunkBuffer(unsigned int uGuid, const char *&pcChunkBuffer);

private:
    union {
        unsigned int m_uLiftNodeFlags;                              // 0x34
        struct {
            unsigned int m_bStopHere : 1;
            unsigned int SpareBits_LiftNode : 31;
        };
    };
    static Asura_Hashed_List<Asura_ServerNode_LiftNode> s_xNodeList;
};
typedef char AsuraServerNodeLiftNodeSize[sizeof(Asura_ServerNode_LiftNode) == 56 ? 1 : -1];

inline Asura_ServerNode_LiftNode::Asura_ServerNode_LiftNode(unsigned int uGuid) : Asura_ServerNode_OrientedNode(uGuid)
{
    Classification = AsuraEntityClass_LiftNode;
    m_uLiftNodeFlags = 0;
    s_xNodeList.AddToList(this);
}

#endif
