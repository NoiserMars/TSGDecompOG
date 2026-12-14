// Guard zone. Lists its guard points' guids (oriented nodes), a radius (5 by default) and optional oriented volumes (a
// box and a rotation each). Streams: version 2 stores the advanced-volume flag as a word, version 1 as a bool, version
// 0 has no volumes; writer writes version 2 and drops the volumes if the flag is clear.
// GetRandomUnoccupiedGuardPoint returns a random free guard point (seeded generator) if any is free.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ServerNode_GuardZone.h"
#include "Asura_ClientEntity_CameraVolume.h"   // Asura_OrientedVolume
#include "Asura_Chunk_Stream.h"
#include "Asura_Random.h"
#include "Asura_Attractor_EntityViews.h"
#include "Asura_Entity_Classification.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_ServerNode_GuardZone::Asura_ServerNode_GuardZone(unsigned int uGuid)
    : Asura_ServerEntity_Node(uGuid), m_iNumGuardPoints(0), m_puGuardPointGuids(0), m_fRadius(5.0f),
      m_bUseAdvancedVolumes(false), m_iNumVolumes(0), m_pxVolumes(0)
{
    Classification = AsuraEntityClass_GuardZone;
}

Asura_ServerNode_GuardZone::~Asura_ServerNode_GuardZone()
{
    delete[] m_puGuardPointGuids;
    delete[] m_pxVolumes;
}

void Asura_ServerNode_GuardZone::CreateFromChunkBuffer(unsigned int uGuid, const char *&pcChunkBuffer)
{
    Asura_ServerNode_GuardZone *pxGuardZone = new Asura_ServerNode_GuardZone(uGuid);
    if (pxGuardZone) {
        Asura_Chunk_ChunkBuffer_Stream xStream(pcChunkBuffer);
        pxGuardZone->ReadFromChunkStream(xStream);
    }
}

void Asura_ServerNode_GuardZone::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    int iVersion;
    xStream >> iVersion;
    if (iVersion == 2) {
        Asura_ServerEntity_Node::ReadFromChunkStream(xStream);
        xStream >> m_iNumGuardPoints;
        if (m_iNumGuardPoints > 0) {
            m_puGuardPointGuids = new unsigned int[m_iNumGuardPoints];
            for (int i = 0; i < m_iNumGuardPoints; ++i)
                xStream >> m_puGuardPointGuids[i];
        }
        xStream >> m_fRadius;
        unsigned int uUseAdvancedVolumes;
        xStream >> uUseAdvancedVolumes;
        m_bUseAdvancedVolumes = uUseAdvancedVolumes != 0;
        xStream >> m_iNumVolumes;
        if (m_iNumVolumes > 0) {
            m_pxVolumes = new Asura_OrientedVolume[m_iNumVolumes];
            for (int i = 0; i < m_iNumVolumes; ++i) {
                xStream >> m_pxVolumes[i].m_xBox;
                xStream >> m_pxVolumes[i].m_xOrient;
            }
        }
    } else if (iVersion == 1) {
        Asura_ServerEntity_Node::ReadFromChunkStream(xStream);
        xStream >> m_iNumGuardPoints;
        if (m_iNumGuardPoints > 0) {
            m_puGuardPointGuids = new unsigned int[m_iNumGuardPoints];
            for (int i = 0; i < m_iNumGuardPoints; ++i)
                xStream >> m_puGuardPointGuids[i];
        }
        xStream >> m_fRadius;
        xStream >> m_bUseAdvancedVolumes;
        xStream >> m_iNumVolumes;
        if (m_iNumVolumes > 0) {
            m_pxVolumes = new Asura_OrientedVolume[m_iNumVolumes];
            for (int i = 0; i < m_iNumVolumes; ++i) {
                xStream >> m_pxVolumes[i].m_xBox;
                xStream >> m_pxVolumes[i].m_xOrient;
            }
        }
    } else if (iVersion == 0) {
        Asura_ServerEntity_Node::ReadFromChunkStream(xStream);
        xStream >> m_iNumGuardPoints;
        if (m_iNumGuardPoints > 0) {
            m_puGuardPointGuids = new unsigned int[m_iNumGuardPoints];
            for (int i = 0; i < m_iNumGuardPoints; ++i)
                xStream >> m_puGuardPointGuids[i];
        }
        xStream >> m_fRadius;
    }
}

void Asura_ServerNode_GuardZone::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 2;
    Asura_ServerEntity_Node::WriteToChunkStream(xStream);
    xStream << m_iNumGuardPoints;
    for (int i = 0; i < m_iNumGuardPoints; ++i)
        xStream << m_puGuardPointGuids[i];
    xStream << m_fRadius;
    xStream << (unsigned int)m_bUseAdvancedVolumes;
    int iNumOfVolumesToWriteOut = m_bUseAdvancedVolumes ? m_iNumVolumes : 0;
    xStream << iNumOfVolumesToWriteOut;
    for (int i = 0; i < iNumOfVolumesToWriteOut; ++i) {
        xStream << m_pxVolumes[i].m_xBox;
        xStream << m_pxVolumes[i].m_xOrient;
    }
}

void Asura_ServerNode_GuardZone::PostLoadInitialise()
{
    if (m_iNumGuardPoints > 0) {
        Asura_ServerNode_OrientedNode **apxGuardPoints = new Asura_ServerNode_OrientedNode *[m_iNumGuardPoints];
        for (int i = 0; i < m_iNumGuardPoints; ++i) {
            Asura_ServerNode_OrientedNode *pxGuardPoint =
                static_cast<Asura_ServerNode_OrientedNode *>(FindNode(m_puGuardPointGuids[i]));
            if (pxGuardPoint)
                apxGuardPoints[i] = pxGuardPoint;
        }
        if (apxGuardPoints)
            m_xGuardPointTree.m_pxDataArray = apxGuardPoints[0];
        delete[] apxGuardPoints;
    }
}

Asura_ServerNode_OrientedNode *Asura_ServerNode_GuardZone::GetRandomUnoccupiedGuardPoint() const
{
    if (m_iNumGuardPoints == 0)
        return 0;
    for (int i = 0; i < m_iNumGuardPoints; ++i) {
        Asura_ServerNode_OrientedNode *pxGuardPoint =
            static_cast<Asura_ServerNode_OrientedNode *>(FindNode(m_puGuardPointGuids[i]));
        if (pxGuardPoint && !pxGuardPoint->m_bIsOccupied) {
            Asura_ServerNode_OrientedNode *pxGuardPoint = static_cast<Asura_ServerNode_OrientedNode *>(FindAttractorParent(
                s_xNodeList, m_puGuardPointGuids[Asura_Random::GetSeededInt(0, m_iNumGuardPoints - 1)]));
            // NOTE: the retry draws from 0 to the count (one past the last guard point), as the original does.
            while (!pxGuardPoint || pxGuardPoint->m_bIsOccupied)
                pxGuardPoint = static_cast<Asura_ServerNode_OrientedNode *>(
                    FindNode(m_puGuardPointGuids[Asura_Random::GetSeededInt(0, m_iNumGuardPoints)]));
            return pxGuardPoint;
        }
    }
    return 0;
}

bool Asura_ServerNode_GuardZone::IsBaseOrDerivativeOf(unsigned short usClassification) const
{
    if (usClassification == AsuraEntityClass_GuardZone)
        return true;
    return Asura_ServerEntity_Node::IsBaseOrDerivativeOf(usClassification);
}
