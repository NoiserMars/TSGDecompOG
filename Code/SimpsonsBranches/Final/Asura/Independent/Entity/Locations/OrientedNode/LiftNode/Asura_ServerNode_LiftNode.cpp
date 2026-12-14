// Lift node: an oriented path node a lift can be told to stop at (message 72 sets / clears it; top bit of its word =
// stop here, next bit = don't). Fires event 11 on arrival.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ServerNode_LiftNode.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Message.h"
#include "Asura_Entity_Classification.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

template <> inline Asura_Hashed_List<Asura_ServerNode_LiftNode>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Asura_ServerNode_LiftNode> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Asura_ServerNode_LiftNode>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

Asura_Hashed_List<Asura_ServerNode_LiftNode> Asura_ServerNode_LiftNode::s_xNodeList;

struct LiftNodeStopData {
    unsigned int m_bStopHere : 1;
    unsigned int m_bDontStopHere : 1;
};

Asura_ServerNode_LiftNode::~Asura_ServerNode_LiftNode()
{
    s_xNodeList.RemoveFromList(this);
}

bool Asura_ServerNode_LiftNode::HandleMessage(const Asura_Message *pxMessage)
{
    if (!pxMessage)
        return false;
    switch (pxMessage->m_usMsgID) {
    case ASURA_MSG_LIFT_NODE_SETFLAGS: {
        const LiftNodeStopData *pxData = (const LiftNodeStopData *)pxMessage->m_pData;
        if (pxData) {
            if (pxData->m_bDontStopHere)
                m_bStopHere = false;
            else if (pxData->m_bStopHere)
                m_bStopHere = true;
        }
        return true;
    }
    }
    return Asura_ServerEntity_Node::HandleMessage(pxMessage);
}

void Asura_ServerNode_LiftNode::CreateFromChunkBuffer(unsigned int uGuid, const char *&pcChunkBuffer)
{
    Asura_ServerNode_LiftNode *pxNode = new Asura_ServerNode_LiftNode(uGuid);
    if (pxNode) {
        Asura_Chunk_ChunkBuffer_Stream xStream(pcChunkBuffer);
        pxNode->ReadFromChunkStream(xStream);
    }
}

void Asura_ServerNode_LiftNode::SendOnArrivalMessages()
{
    SendMessagesForEvent(11);
}

void Asura_ServerNode_LiftNode::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    int iVersion;
    xStream >> iVersion;
    if (iVersion <= 0) {
        Asura_ServerNode_OrientedNode::ReadFromChunkStream(xStream);
        xStream >> m_uLiftNodeFlags;
    }
}

void Asura_ServerNode_LiftNode::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 0;
    Asura_ServerNode_OrientedNode::WriteToChunkStream(xStream);
    xStream << m_uLiftNodeFlags;
}

bool Asura_ServerNode_LiftNode::IsBaseOrDerivativeOf(unsigned short usClassification) const
{
    if (usClassification == AsuraEntityClass_LiftNode)
        return true;
    return Asura_ServerNode_OrientedNode::IsBaseOrDerivativeOf(usClassification);
}
