// Server node: active, valid point (classification 53) on the server with optional spline indices. Activation
// messages (3 / 4) toggle it.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ServerEntity_Node.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_ResourceAllocator.h"
#include "Asura_Maths.h"
#include "Asura_Message.h"
#include "Asura_Entity_Classification.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

template <> inline Asura_Hashed_List<Asura_ServerEntity_Node>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Asura_ServerEntity_Node> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Asura_ServerEntity_Node>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}
// Allocates an array of uCount elements; frees an array and clears its pointer.
template <class T> static inline void NewArray(T *&rpxArray, unsigned int uCount)
{
    if (uCount == 0)
        rpxArray = 0;
    else
        rpxArray = new T[uCount];
}

template <class T> static inline void DeleteArray(T *&rpxArray)
{
    if (rpxArray) {
        delete[] rpxArray;
        rpxArray = 0;
    }
}

// NOTE: these header inlines are defined here, where the original keeps their copies.
inline void Asura_ServerEntity_Node::OnActivation() {}
inline void Asura_ServerEntity_Node::OnDeactivation() {}
inline bool Asura_ServerEntity_Node::IsFilledFromChunkBuffer() const { return false; }
inline bool Asura_ServerEntity_Node::CanBeSavedToChunk() const { return true; }
inline bool Asura_ServerEntity_Node::IsAvailable() const { return m_bIsActive && !m_bIsOccupied; }

Asura_Hashed_List<Asura_ServerEntity_Node> Asura_ServerEntity_Node::s_xNodeList;

Asura_ServerEntity_Node::Asura_ServerEntity_Node(unsigned int uGuid)
    : Asura_Entity_Server(uGuid)
{
    m_uNodeFlags = 0;
    m_xPosition = Asura_Maths::ZeroVector3;
    m_puSplines = 0;
    Classification = AsuraEntityClass_Node;
    m_bIsActive = true;
    m_bIsValid = true;
    SetNeverUpdateClient();
    SetNeverUpdates(true);
    s_xNodeList.AddToList(this);
}

Asura_ServerEntity_Node::~Asura_ServerEntity_Node()
{
    if (m_puSplines) {
        Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_GAMESCENE);
        DeleteArray(m_puSplines);
        Asura_ResourceAllocator::PopResource();
        m_puSplines = 0;
    }
    s_xNodeList.RemoveFromList(this);
}

bool Asura_ServerEntity_Node::HandleMessage(const Asura_Message *pxMessage)
{
    switch (pxMessage->m_usMsgID) {
    case ASURA_MSG_ACTIVATE:
        if (!IsActive()) {
            m_bIsActive = true;
            OnActivation();
        }
        return true;
    case ASURA_MSG_DEACTIVATE:
        if (IsActive()) {
            m_bIsActive = false;
            OnDeactivation();
        }
        return true;
    default:
        return Asura_Entity_Server::HandleMessage(pxMessage);
    }
}

bool Asura_ServerEntity_Node::IsBaseOrDerivativeOf(unsigned short usClassification) const
{
    return usClassification == AsuraEntityClass_Node;
}

void Asura_ServerEntity_Node::CreateFromChunkBuffer(unsigned int uGuid, const char *&pcChunkBuffer)
{
    Asura_ServerEntity_Node *pxNode = new Asura_ServerEntity_Node(uGuid);
    if (pxNode) {
        Asura_Chunk_ChunkBuffer_Stream xStream(pcChunkBuffer);
        pxNode->ReadFromChunkStream(xStream);
    }
}

void Asura_ServerEntity_Node::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 1;
    Asura_Entity_Server::WriteToChunkStream(xStream);
    xStream << m_uNodeFlags;
    xStream << m_xPosition;
    for (unsigned int u = 0; u < m_uNumberOfSplines; ++u)
        xStream << m_puSplines[u];
}

void Asura_ServerEntity_Node::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_GAMESCENE);
    int iVersion;
    xStream >> iVersion;
    if (iVersion > 0)
        Asura_Entity_Server::ReadFromChunkStream(xStream);
    if (iVersion == 1) {
        xStream >> m_uNodeFlags;
        xStream >> m_xPosition;
        if (GetNumberOfSplines()) {
            NewArray(m_puSplines, m_uNumberOfSplines);
            for (unsigned int u = 0; u < m_uNumberOfSplines; ++u)
                xStream >> m_puSplines[u];
        }
    } else if (iVersion == 0) {
        xStream >> m_uNodeFlags;
        xStream >> m_xPosition;
        if (GetNumberOfSplines()) {
            NewArray(m_puSplines, m_uNumberOfSplines);
            for (unsigned int u = 0; u < m_uNumberOfSplines; ++u)
                xStream >> m_puSplines[u];
        }
    }
    Asura_ResourceAllocator::PopResource();
}
