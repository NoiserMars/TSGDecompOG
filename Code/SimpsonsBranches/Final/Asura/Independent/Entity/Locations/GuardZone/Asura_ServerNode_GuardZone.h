#ifndef ASURA_SERVERNODE_GUARDZONE_H
#define ASURA_SERVERNODE_GUARDZONE_H
#include "Asura_ServerEntity_Node.h"
#include "Asura_ServerNode_OrientedNode.h"

class Asura_OrientedVolume;
class Asura_Chunk_Stream;
// KD-tree over the guard points for nearest-point queries; keeps the six closest.
class Asura_KDTree {
public:
    class ResultIndexDistanceSq {
    public:
        ResultIndexDistanceSq() : m_uIndex(0), m_fDistanceSq(1.0e30f) {}
        unsigned int m_uIndex;          // 0x00
        float m_fDistanceSq;            // 0x04
    };
    Asura_KDTree() : m_uNumElements(0), m_pxDataArray(0), m_uNumResults(0) {}
    unsigned int m_uNumElements;                                // 0x00
    Asura_ServerNode_OrientedNode *m_pxDataArray;               // 0x04
    ResultIndexDistanceSq m_axResultIndexDistances[6];          // 0x08
    unsigned int m_uNumResults;                                 // 0x38
    unsigned int m_auStack[32];                                 // 0x3C
    Asura_Vector_3 g_xBBMin;                                    // 0xBC
    Asura_Vector_3 g_xBBMax;                                    // 0xC8
};
typedef char AsuraKDTreeSize[sizeof(Asura_KDTree) == 212 ? 1 : -1];

// Guard zone. Guard points AI guards move between, inside a radius or a set of oriented volumes. Picks a random
// unoccupied guard point.
class Asura_ServerNode_GuardZone : public Asura_ServerEntity_Node {
public:
    Asura_ServerNode_GuardZone(unsigned int uGuid);
    virtual ~Asura_ServerNode_GuardZone();
    virtual void PostLoadInitialise();
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual bool IsBaseOrDerivativeOf(unsigned short usClassification) const;
    static void CreateFromChunkBuffer(unsigned int uGuid, const char *&pcChunkBuffer);
    Asura_ServerNode_OrientedNode *GetRandomUnoccupiedGuardPoint() const;

protected:
    int m_iNumGuardPoints;                                      // 0x28
    unsigned int *m_puGuardPointGuids;                          // 0x2C
    Asura_KDTree m_xGuardPointTree;                             // 0x30
    float m_fRadius;                                            // 0x104
    bool m_bUseAdvancedVolumes;                                 // 0x108
    int m_iNumVolumes;                                          // 0x10C
    Asura_OrientedVolume *m_pxVolumes;                          // 0x110
};
typedef char AsuraServerNodeGuardZoneSize[sizeof(Asura_ServerNode_GuardZone) == 276 ? 1 : -1];

#endif
