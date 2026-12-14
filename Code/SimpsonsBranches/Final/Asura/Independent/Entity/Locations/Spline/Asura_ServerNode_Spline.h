#ifndef ASURA_SERVERNODE_SPLINE_H
#define ASURA_SERVERNODE_SPLINE_H

#include "Asura_ServerEntity_Node.h"

class Asura_Chunk_Stream;
class Asura_Message;
class Asura_Quat;
class Asura_Vector_3;
// Spline between two nodes. Track points with orientations and cumulative distances; gives pos (and orientation)
// at a distance or proportion along it.
class Asura_ServerNode_Spline : public Asura_ServerEntity_Node {
public:
    Asura_ServerNode_Spline(unsigned int uGuid);
    virtual ~Asura_ServerNode_Spline();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual bool IsBaseOrDerivativeOf(unsigned short usClassification) const;
    virtual void GetPositionFromProportion(float fProportionIntoTrack, Asura_Vector_3 &xOutput,
                                           Asura_Quat *pxOutputOrientation) const;
    static void CreateFromChunkBuffer(unsigned int uGuid, const char *&pcChunkBuffer);
    float GetCumulativeDistance(int iPoint) const;
    float GetLength() const;
    unsigned int GetSourceGuid() const { return m_uSourceNode; }
    unsigned int GetTargetGuid() const { return m_uTargetNode; }
    float GetPositionFromDistance(const float fDistanceRequest, Asura_Vector_3 &xOutput,
                                  Asura_Quat *pxOutputOrientation) const;

    union {
        unsigned int m_uSplineFlags;                            // 0x28
        struct {
            unsigned int m_bLinkDisabled : 1;
            unsigned int m_bShareStart : 1;
            unsigned int m_bShareEnd : 1;
            unsigned int SpareBits_Spline : 29;
        };
    };
    float m_fInverseTotalDistance;                              // 0x2C
    int m_iNumberOfTrackPoints;                                 // 0x30
    float *m_pfCumulativeDistances;                             // 0x34
    Asura_Quat *m_pxTrackOrientations;                          // 0x38
    Asura_Vector_3 *m_pxTrackPoints;                            // 0x3C
    unsigned int m_uShareEndLink;                               // 0x40 999 when unset
private:
    unsigned int m_uSourceNode;                                 // 0x44
public:
    unsigned int m_uTargetNode;                                 // 0x48
};
typedef char AsuraServerNodeSplineSize[sizeof(Asura_ServerNode_Spline) == 76 ? 1 : -1];

#endif
