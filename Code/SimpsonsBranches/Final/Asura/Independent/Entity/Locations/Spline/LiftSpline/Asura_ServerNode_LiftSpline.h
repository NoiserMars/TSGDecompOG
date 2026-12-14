#ifndef ASURA_SERVERNODE_LIFTSPLINE_H
#define ASURA_SERVERNODE_LIFTSPLINE_H
#include "Asura_ServerNode_Spline.h"
#include "Asura_HashedList.h"

template <class T> class Asura_Graph;
// Lift spline. Pos (optionally orientation) at a time along it, from a speed-over-time graph or an overridden total
// duration.
class Asura_ServerNode_LiftSpline : public Asura_ServerNode_Spline {
public:
    Asura_ServerNode_LiftSpline(unsigned int uGuid);
    virtual ~Asura_ServerNode_LiftSpline();
    static void CreateFromChunkBuffer(unsigned int uGuid, const char *&pcChunkBuffer);
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual bool IsBaseOrDerivativeOf(unsigned short usClassification) const;
    float GetPositionFromTime(float fTimeElapsed, Asura_Vector_3 &xOutput, Asura_Quat *pxOutputOrientation) const;
    float GetTotalLinkTime() const { return m_fTotalTimeRequired; }
    static Asura_Hashed_List<Asura_ServerNode_LiftSpline> *GetList() { return &s_xLiftSplineList; }
    static Asura_ServerNode_LiftSpline *FindEntity(const unsigned int &uGuid)
    {
        return s_xLiftSplineList.FindObject(uGuid, false);
    }

private:
    static Asura_Hashed_List<Asura_ServerNode_LiftSpline> s_xLiftSplineList;

protected:
    float GetProportionFromTime(float fTimeElapsed) const;

    union {                                     // 0x4C
        unsigned int m_uLiftSplineFlags;
        struct {
            unsigned int m_bTakeOrientationFromPoints : 1;
            unsigned int m_bDeprecated1 : 1;
            unsigned int m_bOverrideDuration : 1;
            unsigned int m_bIntegratedGraph : 1;
            unsigned int SpareBits_LiftSpline : 28;
        };
    };
    Asura_Graph<float> *m_pxSpeedOverTimeGraph; // 0x50
    float m_fTotalTimeRequired;                 // 0x54
    float m_fDurationOverride;                  // 0x58
};
typedef char AsuraServerNodeLiftSplineSize[sizeof(Asura_ServerNode_LiftSpline) == 92 ? 1 : -1];

#endif
