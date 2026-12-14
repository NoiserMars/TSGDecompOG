// Spline node: a run of track points with an orientation per section and cumulative distance to each point. Position
// queries clamp to the track, find the section, interpolate the orientation (Asura_Quat::Slerp) and smooth the
// position through the cutscene track's SmoothTrackPosition. Message 66 enables the link, 67 disables it. Arrays are
// allocated as gamescene resources.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ServerNode_Spline.h"
#include "Asura_Cutscene_Track.h"
#include "Asura_ResourceAllocator.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Message.h"
#include "Asura_Quat_Slerp.h"
#include "Asura_Entity_Classification.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_ServerNode_Spline::Asura_ServerNode_Spline(unsigned int uGuid)
    : Asura_ServerEntity_Node(uGuid), m_uSplineFlags(0), m_fInverseTotalDistance(0.0f), m_iNumberOfTrackPoints(0),
      m_pfCumulativeDistances(0), m_pxTrackOrientations(0), m_pxTrackPoints(0), m_uShareEndLink(999),
      m_uSourceNode(999), m_uTargetNode(999)
{
    Classification = AsuraEntityClass_Spline;
}

Asura_ServerNode_Spline::~Asura_ServerNode_Spline()
{
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_GAMESCENE);

    if (m_pxTrackOrientations) { delete[] m_pxTrackOrientations; m_pxTrackOrientations = 0; }
    if (m_pxTrackPoints) { delete[] m_pxTrackPoints; m_pxTrackPoints = 0; }
    if (m_pfCumulativeDistances) { delete[] m_pfCumulativeDistances; m_pfCumulativeDistances = 0; }

    Asura_ResourceAllocator::PopResource();
}

bool Asura_ServerNode_Spline::HandleMessage(const Asura_Message *pxMessage)
{
    switch (pxMessage->m_usMsgID) {
    case ASURA_MSG_AXON_ENABLE_LINK:
        m_bLinkDisabled = false;
        return true;
    case ASURA_MSG_AXON_DISABLE_LINK:
        m_bLinkDisabled = true;
        return true;
    }
    return Asura_ServerEntity_Node::HandleMessage(pxMessage);
}

void Asura_ServerNode_Spline::CreateFromChunkBuffer(unsigned int uGuid, const char *&pcChunkBuffer)
{
    Asura_ServerNode_Spline *pxSpline = new Asura_ServerNode_Spline(uGuid);
    if (pxSpline) {
        Asura_Chunk_ChunkBuffer_Stream xStream(pcChunkBuffer);
        pxSpline->ReadFromChunkStream(xStream);
    }
}

void Asura_ServerNode_Spline::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_GAMESCENE);

    int iVersion;
    xStream >> iVersion;
    if (iVersion == 0) {
        Asura_ServerEntity_Node::ReadFromChunkStream(xStream);

        xStream >> m_uSplineFlags;

        xStream >> m_uShareEndLink;
        xStream >> m_uSourceNode;
        xStream >> m_uTargetNode;

        xStream >> m_fInverseTotalDistance;

        xStream >> m_iNumberOfTrackPoints;

        int iNumberOfOrientationPoints = m_iNumberOfTrackPoints - 2;

        if (!m_pxTrackOrientations) {
            if (iNumberOfOrientationPoints == 0) m_pxTrackOrientations = 0; else m_pxTrackOrientations = new Asura_Quat[iNumberOfOrientationPoints];
        }
        for (int i = 0; i < iNumberOfOrientationPoints; i++) {
            xStream >> m_pxTrackOrientations[i];
        }

        if (!m_pxTrackPoints) {
            if (m_iNumberOfTrackPoints == 0) m_pxTrackPoints = 0; else m_pxTrackPoints = new Asura_Vector_3[m_iNumberOfTrackPoints];
        }
        for (int i = 0; i < m_iNumberOfTrackPoints; i++) {
            xStream >> m_pxTrackPoints[i];
        }

        if (!m_pfCumulativeDistances) {
            if (m_iNumberOfTrackPoints - 1 == 0) m_pfCumulativeDistances = 0; else m_pfCumulativeDistances = new float[m_iNumberOfTrackPoints - 1];
        }
        for (int i = 0; i < m_iNumberOfTrackPoints - 1; i++) {
            xStream >> m_pfCumulativeDistances[i];
        }
    }

    Asura_ResourceAllocator::PopResource();
}

void Asura_ServerNode_Spline::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 0;

    Asura_ServerEntity_Node::WriteToChunkStream(xStream);

    xStream << m_uSplineFlags;

    xStream << m_uShareEndLink;
    xStream << m_uSourceNode;
    xStream << m_uTargetNode;
    xStream << m_fInverseTotalDistance;

    xStream << m_iNumberOfTrackPoints;

    for (int i = 0; i < m_iNumberOfTrackPoints - 2; i++) {
        xStream << m_pxTrackOrientations[i];
    }
    for (int i = 0; i < m_iNumberOfTrackPoints; i++) {
        xStream << m_pxTrackPoints[i];
    }
    for (int i = 0; i < m_iNumberOfTrackPoints - 1; i++) {
        xStream << m_pfCumulativeDistances[i];
    }
}

float Asura_ServerNode_Spline::GetCumulativeDistance(int iPoint) const
{
    return (iPoint == -1) ? m_pfCumulativeDistances[m_iNumberOfTrackPoints - 3] : m_pfCumulativeDistances[iPoint];
}

float Asura_ServerNode_Spline::GetLength() const
{
    return m_pfCumulativeDistances[m_iNumberOfTrackPoints - 3];
}

float Asura_ServerNode_Spline::GetPositionFromDistance(const float fDistanceRequest, Asura_Vector_3 &xOutput,
                                                       Asura_Quat *pxOutputOrientation) const
{
    float fActualDistance;
    int iSection;
    float fU;
    float fSectionStart;
    float fSectionLength;

    fActualDistance = fDistanceRequest;

    if (fDistanceRequest < m_pfCumulativeDistances[0]) {
        fActualDistance = m_pfCumulativeDistances[0];
    } else if (fDistanceRequest > m_pfCumulativeDistances[m_iNumberOfTrackPoints - 3]) {
        fActualDistance = m_pfCumulativeDistances[m_iNumberOfTrackPoints - 3];
    }

    for (iSection = 0; iSection < m_iNumberOfTrackPoints - 1; iSection++) {
        if (m_pfCumulativeDistances[iSection + 1] >= fActualDistance) break;
    }

    fSectionStart = m_pfCumulativeDistances[iSection];
    fSectionLength = m_pfCumulativeDistances[iSection + 1] - fSectionStart;
    if (fSectionLength > 0.0f && fActualDistance > fSectionStart) {
        fU = (fActualDistance - fSectionStart) / fSectionLength;
        if (pxOutputOrientation) {
            pxOutputOrientation->Slerp(m_pxTrackOrientations[iSection], m_pxTrackOrientations[iSection + 1], fU);
        }
    } else {
        fU = 0.0f;
        if (pxOutputOrientation) {
            *pxOutputOrientation = m_pxTrackOrientations[iSection];
        }
    }

    SmoothTrackPosition(&m_pxTrackPoints[iSection], fU, &xOutput);

    return fActualDistance;
}

void Asura_ServerNode_Spline::GetPositionFromProportion(float fProportionIntoTrack, Asura_Vector_3 &xOutput,
                                                        Asura_Quat *pxOutputOrientation) const
{
    float fActualDistance;
    int iSection;
    float fU;
    float fSectionStart;
    float fSectionLength;

    if (fProportionIntoTrack < 0.0f) {
        fProportionIntoTrack = 0.0f;
    } else if (fProportionIntoTrack > 1.0f) {
        fProportionIntoTrack = 1.0f;
    }

    fActualDistance = fProportionIntoTrack * m_pfCumulativeDistances[m_iNumberOfTrackPoints - 3];

    for (iSection = 0; iSection < m_iNumberOfTrackPoints - 1; iSection++) {
        if (m_pfCumulativeDistances[iSection + 1] >= fActualDistance) break;
    }

    fSectionStart = m_pfCumulativeDistances[iSection];
    fSectionLength = m_pfCumulativeDistances[iSection + 1] - fSectionStart;
    if (fSectionLength > 0.0f && fActualDistance > fSectionStart) {
        fU = (fActualDistance - fSectionStart) / fSectionLength;
        if (pxOutputOrientation) {
            pxOutputOrientation->Slerp(m_pxTrackOrientations[iSection], m_pxTrackOrientations[iSection + 1], fU);
        }
    } else {
        fU = 0.0f;
        if (pxOutputOrientation) {
            *pxOutputOrientation = m_pxTrackOrientations[iSection];
        }
    }

    SmoothTrackPosition(&m_pxTrackPoints[iSection], fU, &xOutput);
}

bool Asura_ServerNode_Spline::IsBaseOrDerivativeOf(unsigned short usClassification) const
{
    if (usClassification == AsuraEntityClass_Spline)
        return true;
    return Asura_ServerEntity_Node::IsBaseOrDerivativeOf(usClassification);
}
