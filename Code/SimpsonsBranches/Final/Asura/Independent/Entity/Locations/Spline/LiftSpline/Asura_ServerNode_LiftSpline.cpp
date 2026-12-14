// Lift spline: a spline a lift travels along in a given total time. Speed-over-time graph (or, when integrated, a
// distance-over-time graph) gives the proportion of the track covered at each moment. All lift splines are kept in a
// list keyed by guid.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ServerNode_LiftSpline.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Graph.h"
#include "Asura_Entity_Classification.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

template <> inline Asura_Hashed_List<Asura_ServerNode_LiftSpline>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Asura_ServerNode_LiftSpline> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Asura_ServerNode_LiftSpline>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

Asura_Hashed_List<Asura_ServerNode_LiftSpline> Asura_ServerNode_LiftSpline::s_xLiftSplineList;

// New lift splines take a constant speed graph, clamped to >= 0.
Asura_ServerNode_LiftSpline::Asura_ServerNode_LiftSpline(unsigned int uGuid)
    : Asura_ServerNode_Spline(uGuid), m_uLiftSplineFlags(0), m_pxSpeedOverTimeGraph(0), m_fTotalTimeRequired(0.0f),
      m_fDurationOverride(0.0f)
{
    Classification = AsuraEntityClass_LiftSpline;
    m_pxSpeedOverTimeGraph = new Asura_Graph<float>(16, 1.75f, 1.75f, 0.0f, 1.0f);
    m_pxSpeedOverTimeGraph->SetClampingValues(true, false, 0.0f, 1e30f);
    s_xLiftSplineList.AddToList(this);
}

Asura_ServerNode_LiftSpline::~Asura_ServerNode_LiftSpline()
{
    delete m_pxSpeedOverTimeGraph;
    s_xLiftSplineList.RemoveFromList(this);
}

void Asura_ServerNode_LiftSpline::CreateFromChunkBuffer(unsigned int uGuid, const char *&pcChunkBuffer)
{
    Asura_ServerNode_LiftSpline *pxSpline = new Asura_ServerNode_LiftSpline(uGuid);
    if (pxSpline) {
        Asura_Chunk_ChunkBuffer_Stream xStream(pcChunkBuffer);
        pxSpline->ReadFromChunkStream(xStream);
    }
}

// Version 0 also stored a distance-over-time table; skipped.
void Asura_ServerNode_LiftSpline::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    int iVersion;
    xStream >> iVersion;

    Asura_ServerNode_Spline::ReadFromChunkStream(xStream);

    if (iVersion <= 1) {
        xStream >> m_uLiftSplineFlags;

        delete m_pxSpeedOverTimeGraph;
        m_pxSpeedOverTimeGraph = new Asura_Graph<float>(xStream);

        xStream >> m_fTotalTimeRequired;
        if (iVersion >= 1) {
            xStream >> m_fDurationOverride;
        }

        if (iVersion < 1) {
            unsigned int uNumDistanceTimeGraphEntries;
            float fDistance;
            float fCumulativeTime;
            xStream >> uNumDistanceTimeGraphEntries;
            for (unsigned int i = 0; i < uNumDistanceTimeGraphEntries; i++) {
                xStream >> fDistance;
                xStream >> fCumulativeTime;
            }
        }
    }
}

void Asura_ServerNode_LiftSpline::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 1;

    Asura_ServerNode_Spline::WriteToChunkStream(xStream);

    xStream << m_uLiftSplineFlags;
    m_pxSpeedOverTimeGraph->WriteToChunkStream(xStream, true, false);
    xStream << m_fTotalTimeRequired;
    xStream << m_fDurationOverride;
}

// Proportion of the track covered after the elapsed time: the integrated graph gives the distance directly; a speed
// graph is integrated up to the time.
float Asura_ServerNode_LiftSpline::GetProportionFromTime(float fTimeElapsed) const
{
    if (m_fTotalTimeRequired <= 0.0f) {
        return 0.0f;
    }
    if (m_bIntegratedGraph) {
        return (m_fTotalTimeRequired * m_pxSpeedOverTimeGraph->GetValueAtTime_Discrete(fTimeElapsed / m_fTotalTimeRequired)) /
               GetLength();
    }
    return (m_fTotalTimeRequired * m_pxSpeedOverTimeGraph->GetAreaUnderGraph(fTimeElapsed / m_fTotalTimeRequired)) /
           GetLength();
}

// Puts the output at the track position reached after the elapsed time; returns the time left over once the track's
// end has been reached.
float Asura_ServerNode_LiftSpline::GetPositionFromTime(const float fTimeElapsed, Asura_Vector_3 &xOutput,
                                                       Asura_Quat *pxOutputOrientation) const
{
    float fProportion = GetProportionFromTime(fTimeElapsed);
    GetPositionFromProportion(fProportion, xOutput, pxOutputOrientation);
    return (fTimeElapsed > m_fTotalTimeRequired) ? fTimeElapsed - m_fTotalTimeRequired : 0.0f;
}

bool Asura_ServerNode_LiftSpline::IsBaseOrDerivativeOf(unsigned short usClassification) const
{
    if (usClassification == AsuraEntityClass_LiftSpline)
        return true;
    return Asura_ServerNode_Spline::IsBaseOrDerivativeOf(usClassification);
}
