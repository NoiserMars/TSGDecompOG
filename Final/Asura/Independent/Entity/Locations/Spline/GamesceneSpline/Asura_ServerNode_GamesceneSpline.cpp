// Gamescene spline: link between gamescene nodes that AI actors travel along. Distance-over-time graph gives the
// proportion of the link covered at each moment, speed-over-time graph the speed; a pause condition can stop travel
// near an actor. All gamescene splines are kept in a list keyed by guid.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ServerNode_GamesceneSpline.h"
#include "Asura_ServerNode_GamesceneNode.h"
#include "Asura_ResourceAllocator.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Graph.h"
#include "Asura_Maths.h"
#include "Asura_Matrix_3x3.h"
#include "Asura_Entity_Classification.h"
#include "Asura_Guid.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Straight graph from start value to end value over the domain, sampled into the given number of samples.
template <class T>
inline Asura_Graph<T>::Asura_Graph(unsigned int uNumberOfDiscreteSamples, float fStartValue, float fEndValue,
                                   float fDomainMin, float fDomainMax)
    : m_pxGraphSourceData(0), m_uNumberOfDiscreteSamples(0), m_pxDiscreteSamples(0)
{
    Initialise(uNumberOfDiscreteSamples, fStartValue, fEndValue, fDomainMin, fDomainMax);
}

// Sets clamping, clamps the inner control points, then recalculates the end points and discrete samples.
template <class T>
inline void Asura_Graph<T>::SetClampingValues(bool bUseClampMin, bool bUseClampMax, float fClampMin, float fClampMax)
{
    if (m_pxGraphSourceData) {
        m_pxGraphSourceData->m_bUseClampMin = bUseClampMin;
        m_pxGraphSourceData->m_bUseClampMax = bUseClampMax;
        m_pxGraphSourceData->m_fClampMin = fClampMin;
        m_pxGraphSourceData->m_fClampMax = fClampMax;
        Update();
    }
}

template <> inline Asura_Hashed_List<Asura_ServerNode_GamesceneSpline>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Asura_ServerNode_GamesceneSpline> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Asura_ServerNode_GamesceneSpline>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

Asura_Hashed_List<Asura_ServerNode_GamesceneSpline> Asura_ServerNode_GamesceneSpline::s_xGamesceneSplineList;

// New gamescene splines take a constant speed graph, clamped to >= 0.
#pragma dont_inline on
Asura_ServerNode_GamesceneSpline::Asura_ServerNode_GamesceneSpline(unsigned int uGuid)
    : Asura_ServerNode_Spline(uGuid), m_uGamesceneSplineFlags(0), m_pxSpeedOverTimeGraph(0), m_fTotalTimeRequired(0.0f),
      m_uNumDistanceTimeGraphEntries(0), m_pxDistanceTimeGraphPoints(0), m_uPauseCondition(0),
      m_uPauseRangeActorGuid(ASURA_GUID_UNREGISTERED), m_fPauseRangeFromActor(0.0f)
{
    Classification = AsuraEntityClass_GamesceneSpline;
    Asura_ResourcePushType(ASURA_RESOURCE_GAMESCENE);
    m_pxSpeedOverTimeGraph = new Asura_Graph<float>(16, 1.75f, 1.75f, 0.0f, 1.0f);
    m_pxSpeedOverTimeGraph->SetClampingValues(true, false, 0.0f, 1e30f);
    m_pxDistanceTimeGraphPoints = 0;
    Asura_ResourcePopType();
    s_xGamesceneSplineList.AddToList(this);
}
#pragma dont_inline reset

Asura_ServerNode_GamesceneSpline::~Asura_ServerNode_GamesceneSpline()
{
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_GAMESCENE);
    delete m_pxSpeedOverTimeGraph;
    if (m_pxDistanceTimeGraphPoints) {
        delete[] m_pxDistanceTimeGraphPoints;
        m_pxDistanceTimeGraphPoints = 0;
    }
    Asura_ResourceAllocator::PopResource();
    s_xGamesceneSplineList.RemoveFromList(this);
}

void Asura_ServerNode_GamesceneSpline::CreateFromChunkBuffer(unsigned int uGuid, const char *&pcChunkBuffer)
{
    Asura_ServerNode_GamesceneSpline *pxSpline = new Asura_ServerNode_GamesceneSpline(uGuid);
    if (pxSpline) {
        Asura_Chunk_ChunkBuffer_Stream xStream(pcChunkBuffer);
        pxSpline->ReadFromChunkStream(xStream);
    }
}

// Version 0 has no gamescene base data.
void Asura_ServerNode_GamesceneSpline::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    int iVersion;
    xStream >> iVersion;
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_GAMESCENE);

    if (iVersion == 1) {
        Asura_ServerNode_Spline::ReadFromChunkStream(xStream);
        Asura_Gamescene_Node_Base::ReadFromChunkStream(xStream);
        xStream >> m_uGamesceneSplineFlags;
        xStream >> m_uPauseCondition;
        if (m_uPauseCondition) {
            xStream >> m_uPauseRangeActorGuid;
            xStream >> m_fPauseRangeFromActor;
        }
        delete m_pxSpeedOverTimeGraph;
        m_pxSpeedOverTimeGraph = new Asura_Graph<float>(xStream);
        xStream >> m_fTotalTimeRequired;
        xStream >> m_uNumDistanceTimeGraphEntries;
        if (!m_pxDistanceTimeGraphPoints) {
            Asura_ResourceAllocateArray(m_pxDistanceTimeGraphPoints, m_uNumDistanceTimeGraphEntries);
        }
        for (unsigned int i = 0; i < m_uNumDistanceTimeGraphEntries; i++) {
            xStream >> m_pxDistanceTimeGraphPoints[i].m_fDistance;
            xStream >> m_pxDistanceTimeGraphPoints[i].m_fCumulativeTime;
        }
    } else if (iVersion == 0) {
        Asura_ServerNode_Spline::ReadFromChunkStream(xStream);
        xStream >> m_uGamesceneSplineFlags;
        xStream >> m_uPauseCondition;
        if (m_uPauseCondition) {
            xStream >> m_uPauseRangeActorGuid;
            xStream >> m_fPauseRangeFromActor;
        }
        delete m_pxSpeedOverTimeGraph;
        m_pxSpeedOverTimeGraph = new Asura_Graph<float>(xStream);
        xStream >> m_fTotalTimeRequired;
        xStream >> m_uNumDistanceTimeGraphEntries;
        if (!m_pxDistanceTimeGraphPoints) {
            Asura_ResourceAllocateArray(m_pxDistanceTimeGraphPoints, m_uNumDistanceTimeGraphEntries);
        }
        for (unsigned int i = 0; i < m_uNumDistanceTimeGraphEntries; i++) {
            xStream >> m_pxDistanceTimeGraphPoints[i].m_fDistance;
            xStream >> m_pxDistanceTimeGraphPoints[i].m_fCumulativeTime;
        }
    }

    Asura_ResourceAllocator::PopResource();
}

void Asura_ServerNode_GamesceneSpline::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 1;

    Asura_ServerNode_Spline::WriteToChunkStream(xStream);
    Asura_Gamescene_Node_Base::WriteToChunkStream(xStream);

    xStream << m_uGamesceneSplineFlags;
    xStream << m_uPauseCondition;
    if (m_uPauseCondition) {
        xStream << m_uPauseRangeActorGuid;
        xStream << m_fPauseRangeFromActor;
    }
    m_pxSpeedOverTimeGraph->WriteToChunkStream(xStream, true, false);
    xStream << m_fTotalTimeRequired;
    xStream << m_uNumDistanceTimeGraphEntries;
    for (unsigned int i = 0; i < m_uNumDistanceTimeGraphEntries; i++) {
        xStream << m_pxDistanceTimeGraphPoints[i].m_fDistance;
        xStream << m_pxDistanceTimeGraphPoints[i].m_fCumulativeTime;
    }
}

// The animation template starts at the source node, facing the target node.
void Asura_ServerNode_GamesceneSpline::GetAnimTemplateStartPos(Asura_Vector_3 &xPosition,
                                                               Asura_Matrix_3x3 &xOrientation) const
{
    Asura_ServerNode_GamesceneNode *pxSource =
        FindAttractorParent(Asura_ServerNode_GamesceneNode::s_xGamesceneNodeList, GetSourceGuid());
    xPosition = pxSource->m_xPosition;
    Asura_ServerNode_GamesceneNode *pxTarget =
        FindAttractorParent(Asura_ServerNode_GamesceneNode::s_xGamesceneNodeList, GetTargetGuid());
    Asura_Vector_3 xEndPosition = pxTarget->m_xPosition;
    Asura_Maths::OrientationFromDirection(xOrientation, xEndPosition - xPosition);
}

// Mean speed over the link.
float Asura_ServerNode_GamesceneSpline::GetAverageLinkSpeed() const
{
    return m_pxSpeedOverTimeGraph->GetAverageValue();
}

// Proportion of the link covered after the elapsed time (from the distance-over-time graph).
inline float Asura_ServerNode_GamesceneSpline::GetProportionFromTime(float fTimeElapsed) const
{
    float fProportion;
    if (fTimeElapsed >= m_pxDistanceTimeGraphPoints[m_uNumDistanceTimeGraphEntries - 1].m_fCumulativeTime) {
        fProportion = 1.0f;
    } else {
        fProportion = 0.0f;
        for (unsigned int i = 0; i < m_uNumDistanceTimeGraphEntries; i++) {
            if (m_pxDistanceTimeGraphPoints[i].m_fCumulativeTime > fTimeElapsed && i != 0) {
                fProportion = m_pxDistanceTimeGraphPoints[i - 1].InterpolateValue(m_pxDistanceTimeGraphPoints[i], fTimeElapsed);
                break;
            }
        }
    }
    return fProportion;
}

// Puts the output at the link position reached after the elapsed time; returns the time left over once the link's end
// has been reached.
float Asura_ServerNode_GamesceneSpline::GetPositionFromTime(const float fTimeElapsed, Asura_Vector_3 &xOutput,
                                                            Asura_Quat *pxOutputOrientation) const
{
    GetPositionFromProportion(GetProportionFromTime(fTimeElapsed), xOutput, pxOutputOrientation);
    float fProportion = m_pxDistanceTimeGraphPoints[m_uNumDistanceTimeGraphEntries - 1].m_fCumulativeTime;
    return (fTimeElapsed > fProportion) ? fTimeElapsed - fProportion : 0.0f;
}

// Last track point at or before the proportion of the link reached at the time.
void Asura_ServerNode_GamesceneSpline::GetPreviousTrackPointPos(Asura_Vector_3 &xPosition, const float fTimeOnTrack) const
{
    float fProportion = fTimeOnTrack / m_fTotalTimeRequired;
    int iSection;
    for (iSection = 0; iSection < m_iNumberOfTrackPoints - 1; iSection++) {
        if (m_pfCumulativeDistances[iSection + 1] >= fProportion)
            break;
    }
    xPosition = m_pxTrackPoints[iSection];
}

float Asura_ServerNode_GamesceneSpline::GetSpeedFromTime(const float fTimeElapsed) const
{
    return m_pxSpeedOverTimeGraph->GetValueAtTime_Discrete(GetProportionFromTime(fTimeElapsed));
}

float Asura_ServerNode_GamesceneSpline::GetFinalSpeed() const
{
    return m_pxSpeedOverTimeGraph->GetValueAtTime_Discrete(1.0f);
}

// Transition into the link ends after a second, out of it after two; or at half and the whole of a shorter link.
inline void Asura_ServerNode_GamesceneSpline::GetTransitionTimes(float &fEntryTime, float &fExitTime) const
{
    fExitTime = 2.0f;
    fEntryTime = 1.0f;
    float fLastTime = m_pxDistanceTimeGraphPoints[m_uNumDistanceTimeGraphEntries - 1].m_fCumulativeTime;
    if (fLastTime < 2.0f) {
        fExitTime = fLastTime;
        fEntryTime = 0.5f * fLastTime;
    }
}

float Asura_ServerNode_GamesceneSpline::GetTransitionEntryTime() const
{
    float fEntryTime, fExitTime;
    GetTransitionTimes(fEntryTime, fExitTime);
    return fEntryTime;
}

void Asura_ServerNode_GamesceneSpline::GetTransitionPoints(Asura_Vector_3 &xEntryPoint, Asura_Vector_3 &xExitPoint) const
{
    float fEntryTime, fExitTime;
    GetTransitionTimes(fEntryTime, fExitTime);
    GetPositionFromTime(fEntryTime, xEntryPoint, 0);
    GetPositionFromTime(fExitTime, xExitPoint, 0);
}

bool Asura_ServerNode_GamesceneSpline::IsBaseOrDerivativeOf(unsigned short usClassification) const
{
    if (usClassification == AsuraEntityClass_GamesceneSpline)
        return true;
    return Asura_ServerNode_Spline::IsBaseOrDerivativeOf(usClassification) ||
           Asura_Gamescene_Node_Base::IsBaseOrDerivativeOf(usClassification);
}
