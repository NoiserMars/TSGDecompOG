#ifndef ASURA_SERVERNODE_COVERPOINT_H
#define ASURA_SERVERNODE_COVERPOINT_H

#include "Asura_ServerNode_OrientedNode.h"
#include "Asura_HashedList.h"
// Emerge point: pos + orientation an AI actor can step out to from cover.
class EmergePoint {
public:
    Asura_Vector_3 m_xPosition;                 // 0x00
    Asura_Euler_3 m_xOrientation;               // 0x0C
};
typedef char AsuraEmergePointSize[sizeof(EmergePoint) == 24 ? 1 : -1];
// Cover point node for AI actors. Cover angle and range, low-cover flag, up to two emerge points, nearest
// waypoint. Kept in a list keyed by guid.
class Asura_ServerNode_Coverpoint : public Asura_ServerNode_OrientedNode {
public:
    Asura_ServerNode_Coverpoint(unsigned int uGuid);
    virtual ~Asura_ServerNode_Coverpoint();
    static void CreateFromChunkBuffer(unsigned int uGuid, const char *&pcChunkBuffer);
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual bool IsBaseOrDerivativeOf(unsigned short usClassification) const;

protected:
    float m_fCosHalfFOV;                        // 0x34
    float m_fCoverAngle;                        // 0x38
    float m_fMinCoverRange;                     // 0x3C
    float m_fMaxCoverRange;                     // 0x40
    union {                                     // 0x44
        unsigned int m_uCoverpointDataBitfield;
        struct {
            unsigned int m_bIsLowCover : 1;
            unsigned int m_uEmergepointCount : 2;
            unsigned int SpareBits_CoverpointNode : 13;
            unsigned int m_usNearestWaypoint : 16;
        };
    };
    EmergePoint m_axEmergePoint[2];             // 0x48
    union {                                     // 0x78
        unsigned char m_ucEmergePointFlags;
        struct {
            unsigned int m_bExists : 1;
            unsigned int m_bIsValid : 1;
            unsigned int SpareBits_EmergePoint : 6;
        };
    } m_aucEmergePointFlags[2];
public:
    static Asura_Hashed_List<Asura_ServerNode_Coverpoint> s_xCoverpointList;
protected:
    static unsigned int s_uNumValidCoverpoints;
};
typedef char AsuraServerNodeCoverpointSize[sizeof(Asura_ServerNode_Coverpoint) == 128 ? 1 : -1];

#endif
