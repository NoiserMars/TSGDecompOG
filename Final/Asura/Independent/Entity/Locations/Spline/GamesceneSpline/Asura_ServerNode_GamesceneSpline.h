#ifndef ASURA_SERVERNODE_GAMESCENESPLINE_H
#define ASURA_SERVERNODE_GAMESCENESPLINE_H

#include "Asura_ServerNode_Spline.h"
#include "Asura_Gamescene_Node_Base.h"
#include "Asura_HashedList.h"

template <class T> class Asura_Graph;
class Asura_Matrix_3x3;
class Asura_Quat;
class Asura_Vector_3;

// Distance-over-time graph point: proportion of the link covered by a given time.
struct Asura_DistanceTime_GraphPoint {
    // Distance at the time, lerped between this point and the next.
    float InterpolateValue(const Asura_DistanceTime_GraphPoint &xNext, float fTime) const
    {
        float fT = (fTime - m_fCumulativeTime) / (xNext.m_fCumulativeTime - m_fCumulativeTime);
        return xNext.m_fDistance * fT + (1.0f - fT) * m_fDistance;
    }

    float m_fDistance;
    float m_fCumulativeTime;
};

// Gamescene spline, a link AI actors travel between gamescene nodes. Speed or distance-over-time graph, plus a
// condition that pauses travel. Kept in a list keyed by guid.
class Asura_ServerNode_GamesceneSpline : public Asura_ServerNode_Spline, public Asura_Gamescene_Node_Base {
public:
    Asura_ServerNode_GamesceneSpline(unsigned int uGuid);
    virtual ~Asura_ServerNode_GamesceneSpline();
    static void CreateFromChunkBuffer(unsigned int uGuid, const char *&pcChunkBuffer);
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual bool IsBaseOrDerivativeOf(unsigned short usClassification) const;
    void GetAnimTemplateStartPos(Asura_Vector_3 &xPosition, Asura_Matrix_3x3 &xOrientation) const;
    float GetAverageLinkSpeed() const;
    float GetPositionFromTime(const float fTimeElapsed, Asura_Vector_3 &xOutput,
                              Asura_Quat *pxOutputOrientation) const;
    void GetPreviousTrackPointPos(Asura_Vector_3 &xPosition, const float fTimeOnTrack) const;
    float GetSpeedFromTime(const float fTimeElapsed) const;
    float GetFinalSpeed() const;
    float GetTransitionEntryTime() const;
    void GetTransitionPoints(Asura_Vector_3 &xEntryPoint, Asura_Vector_3 &xExitPoint) const;
    float GetProportionFromTime(float fTimeElapsed) const;
    bool ShouldTakeSpeedFromAnimation() const { return m_bTakeSpeedFromAnimation; }
    static Asura_ServerNode_GamesceneSpline *FindEntity(const unsigned int &uGuid);
    unsigned int GetPauseCondition() const { return m_uPauseCondition; }
    unsigned int GetPauseRangeActorGuid() const { return m_uPauseRangeActorGuid; }
    float GetPauseRangeFromActor() const { return m_fPauseRangeFromActor; }
    bool ShouldTravelBackwards() const { return m_bTravelBackwards; }
    bool IsConvoyLink() const { return m_bIsConvoyLink; }
    bool IsFleeLink() const { return m_bIsFleeLink; }
    bool ShouldTakeOrientationFromPoints() const { return m_bTakeOrientationFromPoints; }
    bool ShouldUsePathFinding() const { return m_bUsePathFinding; }

protected:
    void GetTransitionTimes(float &fEntryTime, float &fExitTime) const;

    union {
        unsigned int m_uGamesceneSplineFlags;                       // 0x78
        struct {
            unsigned int m_bIsConvoyLink : 1;
            unsigned int m_bIsFleeLink : 1;
            unsigned int m_bTravelBackwards : 1;
            unsigned int m_bTakeOrientationFromPoints : 1;
            unsigned int m_bUseSplineAdjustment : 1;
            unsigned int m_bTakeSpeedFromAnimation : 1;
            unsigned int m_bUsePathFinding : 1;
            unsigned int SpareBits_GamesceneSpline : 25;
        };
    };
    Asura_Graph<float> *m_pxSpeedOverTimeGraph;                     // 0x7C
    float m_fTotalTimeRequired;                                     // 0x80
    unsigned int m_uNumDistanceTimeGraphEntries;                    // 0x84
    Asura_DistanceTime_GraphPoint *m_pxDistanceTimeGraphPoints;     // 0x88
    unsigned int m_uPauseCondition;                                 // 0x8C
    unsigned int m_uPauseRangeActorGuid;                            // 0x90
    float m_fPauseRangeFromActor;                                   // 0x94

public:
    static Asura_Hashed_List<Asura_ServerNode_GamesceneSpline> s_xGamesceneSplineList;
};

inline Asura_ServerNode_GamesceneSpline *Asura_ServerNode_GamesceneSpline::FindEntity(const unsigned int &uGuid)
{
    return s_xGamesceneSplineList.FindEntity(uGuid, false);
}
typedef char AsuraServerNodeGamesceneSplineSize[sizeof(Asura_ServerNode_GamesceneSpline) == 152 ? 1 : -1];

#endif
