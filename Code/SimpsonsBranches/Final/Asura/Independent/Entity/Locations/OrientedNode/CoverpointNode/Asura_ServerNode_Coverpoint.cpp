// Cover point (classification 56): oriented node with a cover cone (angle, ranges) and up to two emerge points. Valid
// cover points join the cover-point list and are counted.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ServerNode_Coverpoint.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Maths.h"
#include "MSL_math.h"
#include "Asura_Entity_Classification.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

unsigned int Asura_ServerNode_Coverpoint::s_uNumValidCoverpoints;

template <> inline Asura_Hashed_List<Asura_ServerNode_Coverpoint>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Asura_ServerNode_Coverpoint> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Asura_ServerNode_Coverpoint>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

Asura_Hashed_List<Asura_ServerNode_Coverpoint> Asura_ServerNode_Coverpoint::s_xCoverpointList;

Asura_ServerNode_Coverpoint::Asura_ServerNode_Coverpoint(unsigned int uGuid)
    : Asura_ServerNode_OrientedNode(uGuid), m_fCosHalfFOV(cos(0.5f * Asura_Maths::DegToRad(90.0f))), m_fCoverAngle(90.0f),
      m_fMinCoverRange(0.0f), m_fMaxCoverRange(40.0f), m_uCoverpointDataBitfield(0)
{
    Classification = AsuraEntityClass_CoverpointNode;
    m_bIsLowCover = false;
    m_usNearestWaypoint = 0xffff;
    for (int i = 0; i < 2; i++) {
        m_axEmergePoint[i].m_xPosition = Asura_Maths::ZeroVector3;
        m_axEmergePoint[i].m_xOrientation = Asura_Maths::ZeroEuler3;
        m_aucEmergePointFlags[i].m_ucEmergePointFlags = 0;
    }
}

Asura_ServerNode_Coverpoint::~Asura_ServerNode_Coverpoint()
{
    s_xCoverpointList.RemoveFromList(this);
    --s_uNumValidCoverpoints;
}

void Asura_ServerNode_Coverpoint::CreateFromChunkBuffer(unsigned int uGuid, const char *&pcChunkBuffer)
{
    Asura_ServerNode_Coverpoint *pxCoverpoint = new Asura_ServerNode_Coverpoint(uGuid);
    if (pxCoverpoint) {
        Asura_Chunk_ChunkBuffer_Stream xStream(pcChunkBuffer);
        pxCoverpoint->ReadFromChunkStream(xStream);
    }
}

void Asura_ServerNode_Coverpoint::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    int iVersion;
    xStream >> iVersion;
    Asura_ServerNode_OrientedNode::ReadFromChunkStream(xStream);
    if (iVersion == 7) {
        xStream >> m_fCoverAngle;
        xStream >> m_fMinCoverRange >> m_fMaxCoverRange;
        xStream >> m_uCoverpointDataBitfield;
        for (unsigned int u = 0; u < m_uEmergepointCount; u++)
            xStream >> m_aucEmergePointFlags[u].m_ucEmergePointFlags;
        unsigned int uNumPadBytes = (4 - m_uEmergepointCount) & 3;
        for (unsigned int u = 0; u < uNumPadBytes; u++) {
            unsigned char ucPadByte;
            xStream >> ucPadByte;
        }
        for (unsigned int u = 0; u < m_uEmergepointCount; u++) {
            xStream >> m_axEmergePoint[u].m_xPosition;
            xStream >> m_axEmergePoint[u].m_xOrientation;
        }
    } else if (iVersion == 6) {
        xStream >> m_fCoverAngle;
        xStream >> m_fMinCoverRange >> m_fMaxCoverRange;
        xStream >> m_uCoverpointDataBitfield;
        for (unsigned int u = 0; u < m_uEmergepointCount; u++)
            xStream >> m_aucEmergePointFlags[u].m_ucEmergePointFlags;
        unsigned int uNumPadBytes = (4 - m_uEmergepointCount) & 3;
        for (unsigned int u = 0; u < uNumPadBytes; u++) {
            unsigned char ucPadByte;
            xStream >> ucPadByte;
        }
        for (unsigned int u = 0; u < m_uEmergepointCount; u++)
            xStream >> m_axEmergePoint[u].m_xPosition;
    } else if (iVersion == 5) {
        xStream >> m_fCoverAngle;
        xStream >> m_fMaxCoverRange;
        m_fMinCoverRange = 0.0f;
        xStream >> m_uCoverpointDataBitfield;
        for (unsigned int u = 0; u < m_uEmergepointCount; u++)
            xStream >> m_aucEmergePointFlags[u].m_ucEmergePointFlags;
        unsigned int uNumPadBytes = (4 - m_uEmergepointCount) & 3;
        for (unsigned int u = 0; u < uNumPadBytes; u++) {
            unsigned char ucPadByte;
            xStream >> ucPadByte;
        }
        for (unsigned int u = 0; u < m_uEmergepointCount; u++)
            xStream >> m_axEmergePoint[u].m_xPosition;
    }
    m_fCosHalfFOV = cos(0.5f * Asura_Maths::DegToRad(m_fCoverAngle));
    if (m_bIsValid) {
        s_xCoverpointList.AddToList(this);
        ++s_uNumValidCoverpoints;
    }
}

void Asura_ServerNode_Coverpoint::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 7;
    Asura_ServerNode_OrientedNode::WriteToChunkStream(xStream);
    xStream << m_fCoverAngle;
    xStream << m_fMinCoverRange << m_fMaxCoverRange;
    xStream << m_uCoverpointDataBitfield;
    for (unsigned int u = 0; u < 2; u++) {
        if (m_aucEmergePointFlags[u].m_bExists)
            xStream << m_aucEmergePointFlags[u].m_ucEmergePointFlags;
    }
    unsigned int uNumPadBytes = (4 - m_uEmergepointCount) & 3;
    for (unsigned int u = 0; u < uNumPadBytes; u++)
        xStream << (unsigned char)0;
    for (unsigned int u = 0; u < 2; u++) {
        if (m_aucEmergePointFlags[u].m_bExists) {
            xStream << m_axEmergePoint[u].m_xPosition;
            xStream << m_axEmergePoint[u].m_xOrientation;
        }
    }
}

bool Asura_ServerNode_Coverpoint::IsBaseOrDerivativeOf(unsigned short usClassification) const
{
    if (usClassification == AsuraEntityClass_CoverpointNode)
        return true;
    return Asura_ServerNode_OrientedNode::IsBaseOrDerivativeOf(usClassification);
}
