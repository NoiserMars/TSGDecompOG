// Gamescene node: oriented node an AI actor can occupy. Forwards the actor's messages, sends its arrival / departure
// message blocks, gives the shove direction from its shove orientation. Message 89 is handled as 76.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ServerNode_GamesceneNode.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Message.h"
#include "Asura_Network.h"
#include "Asura_StaticMessage_System.h"
#include "Asura_Matrix_3x3.h"
#include "Asura_Entity_Classification.h"
#include "Asura_Guid.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

template <> inline Asura_Hashed_List<Asura_ServerNode_GamesceneNode>::Asura_Hashed_List(
    const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Asura_ServerNode_GamesceneNode> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Asura_ServerNode_GamesceneNode>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

Asura_Hashed_List<Asura_ServerNode_GamesceneNode> Asura_ServerNode_GamesceneNode::s_xGamesceneNodeList;

Asura_ServerNode_GamesceneNode::Asura_ServerNode_GamesceneNode(unsigned int uGuid)
    : Asura_ServerNode_OrientedNode(uGuid), m_uGamesceneNodeFlags(0), m_fMaxCoverAngleClockwise(0.39269909f),
      m_fMaxCoverAngleAnticlockwise(0.39269909f), m_fShoveOrientX(0.0f), m_fShoveOrientY(0.0f), m_uShoveType(0),
      m_uCurrentActorGuid(ASURA_GUID_UNREGISTERED), m_usNodeArrivalMessageBlock(0xffff), m_usNodeDepartureMessageBlock(0xffff)
{
    Classification = AsuraEntityClass_GamesceneNode;
    s_xGamesceneNodeList.AddToList(this);
}

Asura_ServerNode_GamesceneNode::~Asura_ServerNode_GamesceneNode()
{
    s_xGamesceneNodeList.RemoveFromList(this);
}

bool Asura_ServerNode_GamesceneNode::HandleMessage(const Asura_Message *pxMessage)
{
    switch (pxMessage->m_usMsgID) {
    case ASURA_MSG_AXON_GAMESCENE_NEVER_STOP_AT_NODE:
        m_bNeverStopHere = true;
    case ASURA_MSG_AXON_GAMESCENE_FORCE_ACTOR_EXIT:
    case ASURA_MSG_AXON_GAMESCENE_ACTOR_ATTRACT_TO_NODE:
        if (m_uCurrentActorGuid != ASURA_GUID_UNREGISTERED)
            Asura_Network::Forward(pxMessage, m_uCurrentActorGuid, Guid, false);
        return true;
    case ASURA_MSG_AXON_GAMESCENE_ALWAYS_STOP_AT_NODE:
        m_bNeverStopHere = false;
        m_bStopHere = true;
        return true;
    default:
        return Asura_ServerEntity_Node::HandleMessage(pxMessage);
    }
}

void Asura_ServerNode_GamesceneNode::CreateFromChunkBuffer(unsigned int uGuid, const char *&pcChunkBuffer)
{
    Asura_ServerNode_GamesceneNode *pxNode = new Asura_ServerNode_GamesceneNode(uGuid);
    if (pxNode) {
        Asura_Chunk_ChunkBuffer_Stream xStream(pcChunkBuffer);
        pxNode->ReadFromChunkStream(xStream);
    }
}

void Asura_ServerNode_GamesceneNode::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    int iVersion;
    xStream >> iVersion;
    Asura_ServerNode_OrientedNode::ReadFromChunkStream(xStream);
    Asura_Gamescene_Node_Base::ReadFromChunkStream(xStream);
    if (iVersion == 0) {
        xStream >> m_uGamesceneNodeFlags;
        xStream >> m_fMaxCoverAngleClockwise;
        xStream >> m_fMaxCoverAngleAnticlockwise;
        xStream >> m_fShoveOrientX;
        xStream >> m_fShoveOrientY;
        xStream >> m_uShoveType;
        xStream >> m_uCurrentActorGuid;
        xStream >> m_usNodeArrivalMessageBlock;
        xStream >> m_usNodeDepartureMessageBlock;
    }
}

void Asura_ServerNode_GamesceneNode::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 0;
    Asura_ServerNode_OrientedNode::WriteToChunkStream(xStream);
    Asura_Gamescene_Node_Base::WriteToChunkStream(xStream);
    xStream << m_uGamesceneNodeFlags;
    xStream << m_fMaxCoverAngleClockwise;
    xStream << m_fMaxCoverAngleAnticlockwise;
    xStream << m_fShoveOrientX;
    xStream << m_fShoveOrientY;
    xStream << m_uShoveType;
    xStream << m_uCurrentActorGuid;
    xStream << m_usNodeArrivalMessageBlock;
    xStream << m_usNodeDepartureMessageBlock;
}

void Asura_ServerNode_GamesceneNode::EnterNode(unsigned int uActorGuid)
{
    m_uCurrentActorGuid = uActorGuid;
    if (m_usNodeArrivalMessageBlock != 0xffff)
        Asura_StaticMessage_System::s_xHandler.SendMessages(m_usNodeArrivalMessageBlock, Guid, 0.0f);
}

void Asura_ServerNode_GamesceneNode::ExitNode()
{
    m_uCurrentActorGuid = ASURA_GUID_UNREGISTERED;
    if (m_usNodeDepartureMessageBlock != 0xffff)
        Asura_StaticMessage_System::s_xHandler.SendMessages(m_usNodeDepartureMessageBlock, Guid, 0.0f);
}

void Asura_ServerNode_GamesceneNode::GetShoveDirection(Asura_Vector_3 &xShoveDirection)
{
    Asura_Euler_3 xEuler(m_fShoveOrientX, m_fShoveOrientY, 0.0f);
    Asura_Matrix_3x3 xMatrix;
    xEuler.ToMatrix(xMatrix);
    xShoveDirection.x = xMatrix.e13;
    xShoveDirection.y = xMatrix.e23;
    xShoveDirection.z = xMatrix.e33;
}

bool Asura_ServerNode_GamesceneNode::IsBaseOrDerivativeOf(unsigned short usClassification) const
{
    if (usClassification == AsuraEntityClass_GamesceneNode)
        return true;
    return Asura_ServerNode_OrientedNode::IsBaseOrDerivativeOf(usClassification) ||
           Asura_Gamescene_Node_Base::IsBaseOrDerivativeOf(usClassification);
}
