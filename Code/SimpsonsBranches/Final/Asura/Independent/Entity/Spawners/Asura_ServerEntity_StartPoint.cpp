// Server start point (classification 41). Holds a spawn position and orientation; 3 / 4 switch it and are forwarded on.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_ServerEntity_StartPoint.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Network.h"
#include "Asura_Message.h"
#include "Asura_Mem.h"
#include "Asura_Entity_Classification.h"
#include "Asura_Guid.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

struct ChunkData {
    Asura_Vector_3 m_xPosition;
    Asura_Matrix_3x3 m_xOrientation;
    union {
        unsigned int m_uStartPointFlags;
        struct {
            unsigned int m_bActive : 1;
            unsigned int UnusedBits : 31;
        };
    };
};

template <> inline Asura_Hashed_List<Asura_ServerEntity_StartPoint>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Asura_ServerEntity_StartPoint> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Asura_ServerEntity_StartPoint>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

Asura_Hashed_List<Asura_ServerEntity_StartPoint> Asura_ServerEntity_StartPoint::s_xList;

Asura_ServerEntity_StartPoint::Asura_ServerEntity_StartPoint(unsigned int uGuid)
    : Asura_Entity_Server(uGuid), m_xPosition(Asura_Maths::ZeroVector3), m_xOrientation(Asura_Maths::IdentityMatrix3x3),
      m_uStartPointFlags(0)
{
    Classification = AsuraEntityClass_StartPoint;
    SetNeverUpdateClient();
    SetNeverUpdates(true);
    m_bActive = true;
    s_xList.AddToList(this);
}

Asura_ServerEntity_StartPoint::~Asura_ServerEntity_StartPoint()
{
    s_xList.RemoveFromList(this);
}

void Asura_ServerEntity_StartPoint::CreateFromChunkBuffer(unsigned int uGuid, const char *&pcChunkBuffer)
{
    Asura_ServerEntity_StartPoint *pxStartPoint = new Asura_ServerEntity_StartPoint(uGuid);
    if (pxStartPoint)
        pxStartPoint->InitialiseFromChunkBuffer(pcChunkBuffer);
}

int Asura_ServerEntity_StartPoint::GetChunkBufferSize()
{
    return Asura_Entity_Server::GetChunkBufferSize() + sizeof(int) + sizeof(ChunkData);
}

void Asura_ServerEntity_StartPoint::FillInChunkBuffer(char *&pcChunkBuffer)
{
    *(int *)pcChunkBuffer = 1;
    pcChunkBuffer += sizeof(int);
    Asura_Entity_Server::FillInChunkBuffer(pcChunkBuffer);
    ChunkData xData;
    Asura_Mem::Platform_Set(&xData, 0, sizeof(ChunkData));
    xData.m_xOrientation = m_xOrientation;
    xData.m_xPosition = m_xPosition;
    xData.m_bActive = m_bActive;
    *(ChunkData *)pcChunkBuffer = xData;
    pcChunkBuffer += sizeof(ChunkData);
}

void Asura_ServerEntity_StartPoint::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 1;
    Asura_Entity_Server::WriteToChunkStream(xStream);
    xStream << m_xPosition;
    xStream << m_xOrientation;
    xStream << m_uStartPointFlags;
}

void Asura_ServerEntity_StartPoint::InitialiseFromChunkBuffer(const char *&pcChunkBuffer)
{
    int iChunkVersion = *(const int *)pcChunkBuffer;
    pcChunkBuffer += sizeof(int);
    if (iChunkVersion >= 1)
        Asura_Entity_Server::InitialiseFromChunkBuffer(pcChunkBuffer);
    switch (iChunkVersion) {
    case 0:
    case 1: {
        ChunkData xData = *(const ChunkData *)pcChunkBuffer;
        pcChunkBuffer += sizeof(ChunkData);
        m_xPosition = xData.m_xPosition;
        m_xOrientation = xData.m_xOrientation;
        m_bActive = xData.m_bActive;
        break;
    }
    }
}

bool Asura_ServerEntity_StartPoint::HandleMessage(const Asura_Message *pxMessage)
{
    switch (pxMessage->m_usMsgID) {
    case ASURA_MSG_ACTIVATE:
    case ASURA_MSG_DEACTIVATE:
        m_bActive = pxMessage->m_usMsgID == ASURA_MSG_ACTIVATE;
        Asura_Network::Forward(pxMessage, ASURA_GUID_MY_CLIENT_ENTITIES, Guid, false);
        return true;
    }
    return false;
}
