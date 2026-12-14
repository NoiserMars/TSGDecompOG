// Oriented node: a node with an orientation (zero by default), classification 54. Version 0 streams carry the
// orientation after the node data; the writer always writes version 0.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ServerNode_OrientedNode.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Maths.h"
#include "Asura_Entity_Classification.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_ServerNode_OrientedNode::Asura_ServerNode_OrientedNode(unsigned int uGuid)
    : Asura_ServerEntity_Node(uGuid), m_xOrientation(Asura_Maths::ZeroEuler3)
{
    Classification = AsuraEntityClass_OrientedNode;
}

bool Asura_ServerNode_OrientedNode::IsBaseOrDerivativeOf(unsigned short usClassification) const
{
    if (usClassification == AsuraEntityClass_OrientedNode)
        return true;
    return Asura_ServerEntity_Node::IsBaseOrDerivativeOf(usClassification);
}

void Asura_ServerNode_OrientedNode::CreateFromChunkBuffer(unsigned int uGuid, const char *&pcChunkBuffer)
{
    Asura_ServerNode_OrientedNode *pxNode = new Asura_ServerNode_OrientedNode(uGuid);
    if (pxNode) {
        Asura_Chunk_ChunkBuffer_Stream xStream(pcChunkBuffer);
        pxNode->ReadFromChunkStream(xStream);
    }
}

void Asura_ServerNode_OrientedNode::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    int iVersion;
    xStream >> iVersion;
    Asura_ServerEntity_Node::ReadFromChunkStream(xStream);
    if (iVersion == 0)
        xStream >> m_xOrientation;
}

void Asura_ServerNode_OrientedNode::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 0;
    Asura_ServerEntity_Node::WriteToChunkStream(xStream);
    xStream << m_xOrientation;
}
