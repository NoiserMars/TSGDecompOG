// TSG oriented node: engine oriented node + a list of linked guard-point guids (guard zones look nodes up in
// s_xList). Chunk record starts with a version word >= 1000; a smaller first word = older record with only the
// engine node's data, read in place.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_ServerNode_OrientedNode.h"
#include "Asura_Chunk_Stream.h"
#include "Simp_Entity_Classification.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// The node list uses a specialised ctor and dtor (4 buckets).
template <> inline Asura_Hashed_List<Simp_ServerNode_OrientedNode>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ServerNode_OrientedNode> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ServerNode_OrientedNode>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

Asura_Hashed_List<Simp_ServerNode_OrientedNode> Simp_ServerNode_OrientedNode::s_xList;

// Starts with no linked guard points and joins the node list.
inline Simp_ServerNode_OrientedNode::Simp_ServerNode_OrientedNode(unsigned int uGUID)
    : Asura_ServerNode_OrientedNode(uGUID), m_iNumLinkedGuardpoints(0), m_puLinkedGuardpointGuids(0)
{
    Classification = SIMP_ENTITYCLASS_ORIENTEDNODE;
    s_xList.AddToList(this);
}

Simp_ServerNode_OrientedNode::~Simp_ServerNode_OrientedNode()
{
    delete[] m_puLinkedGuardpointGuids;

    s_xList.RemoveFromList(this);
}

void Simp_ServerNode_OrientedNode::CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr)
{
    Simp_ServerNode_OrientedNode *pxNode = new Simp_ServerNode_OrientedNode(uGUID);
    if (pxNode)
    {
        pxNode->InitialiseFromChunkBuffer(pcChunkBfr);
    }
}

// Reads the engine node's record, plus the linked guard-point guids for version 1000.
void Simp_ServerNode_OrientedNode::InitialiseFromChunkBuffer(const char *&pcChunkBfr)
{
    int iVersion = *(const int *)pcChunkBfr;

    if (iVersion < 1000)
    {
        Asura_Chunk_ChunkBuffer_Stream xStream(pcChunkBfr);
        Asura_ServerNode_OrientedNode::ReadFromChunkStream(xStream);
    }
    else
    {
        pcChunkBfr += sizeof(int);

        Asura_Chunk_ChunkBuffer_Stream xStream(pcChunkBfr);
        Asura_ServerNode_OrientedNode::ReadFromChunkStream(xStream);

        if (iVersion == 1000)
        {
            m_iNumLinkedGuardpoints = *(const int *)pcChunkBfr; pcChunkBfr += sizeof(int);
            if (m_iNumLinkedGuardpoints > 0)
            {
                m_puLinkedGuardpointGuids = new unsigned int[m_iNumLinkedGuardpoints];
                for (int i = 0; i < m_iNumLinkedGuardpoints; ++i)
                {
                    m_puLinkedGuardpointGuids[i] = *(const unsigned int *)pcChunkBfr; pcChunkBfr += sizeof(unsigned int);
                }
            }
        }
    }
}

// Writes version 1000: engine node record, then the guard-point count and guids.
void Simp_ServerNode_OrientedNode::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 1000;

    Asura_ServerNode_OrientedNode::WriteToChunkStream(xStream);

    xStream << m_iNumLinkedGuardpoints;
    if (m_iNumLinkedGuardpoints > 0 && m_puLinkedGuardpointGuids)
    {
        for (int i = 0; i < m_iNumLinkedGuardpoints; ++i)
        {
            xStream << m_puLinkedGuardpointGuids[i];
        }
    }
}
