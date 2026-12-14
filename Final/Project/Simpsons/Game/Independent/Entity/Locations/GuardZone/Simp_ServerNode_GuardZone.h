#ifndef SIMP_SERVERNODE_GUARDZONE_H
#define SIMP_SERVERNODE_GUARDZONE_H

// Game-side guard zone: the engine guard zone plus whether guards walk between its points and how long they
// wait at each one.
#include "Asura_ServerEntity_Node.h"
#include "Asura_ServerNode_OrientedNode.h"
#include "Asura_ServerNode_GuardZone.h"

// Guard zone. Picks the next or nearest guard point and tests whether a position is inside the zone or too far
// outside it. Every zone is kept in s_xList.
class Simp_ServerNode_GuardZone : public Asura_ServerNode_GuardZone {
public:
    inline Simp_ServerNode_GuardZone(unsigned int uGUID);
    virtual ~Simp_ServerNode_GuardZone();
    static void CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr);
    virtual void InitialiseFromChunkBuffer(const char *&pcChunkBfr);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual void PostLoadInitialise();
    Asura_ServerNode_OrientedNode *GetNextGuardPoint(const unsigned int uCurrentGPGuid,
                                                     const unsigned int uPreviousGPGuid) const;
    Asura_ServerNode_OrientedNode *GetNearestGuardPoint(const Asura_Vector_3 xPosition,
                                                        bool bFurthestAway) const;
    bool IsPointInsideGuardZone(const Asura_Vector_3 &xPosition) const;
    bool IsPointTooFarOutsideGuardZone(const Asura_Vector_3 &xPosition,
                                       const float fMaxDistOutside) const;
    static Asura_Hashed_List<Simp_ServerNode_GuardZone> s_xList;
    // Looks up a guard zone by its guid, skipping destroyed zones and deleted entries.
    static Simp_ServerNode_GuardZone *FindEntity(unsigned int guid)
    {
        Simp_ServerNode_GuardZone *pxZone;
        Asura_Hashed_Node<Simp_ServerNode_GuardZone> *node;
        if (guid == 999) return 0;
        for (node = s_xList.m_ppxHeadOfList[guid & (s_xList.m_uHashSize - 1)]; node; node = node->m_pxNext) {
            pxZone = node->m_pxObject;
            if (guid == pxZone->GetGuid() && !pxZone->IsDestroyed() && !node->m_bDeleted)
                return pxZone;
        }
        return 0;
    }

    union {
        unsigned int m_uChunkedGZFlags;   // 0x114
        struct {
            unsigned int m_bWalkToPoints : 1;   // guards walk between the points
            unsigned int m_bFleeToPoints : 1;
            unsigned int SpareBits_ChunkedGZFlags : 30;
        };
    };
    float m_fMinWaitTime;                                       // 0x118
    float m_fMaxWaitTime;                                       // 0x11C
};
typedef char SimpServerNodeGuardZoneSize[sizeof(Simp_ServerNode_GuardZone) == 288 ? 1 : -1];

#endif
