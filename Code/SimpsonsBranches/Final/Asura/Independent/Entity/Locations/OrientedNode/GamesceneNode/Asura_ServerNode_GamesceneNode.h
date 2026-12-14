#ifndef ASURA_SERVERNODE_GAMESCENENODE_H
#define ASURA_SERVERNODE_GAMESCENENODE_H

#include "Asura_ServerNode_OrientedNode.h"
#include "Asura_Gamescene_Node_Base.h"
#include "Asura_HashedList.h"
// Gamescene node: point an AI actor moves to and occupies. Cover angles, shove dir, messages sent on arrive /
// leave. Kept in a list keyed by guid.
class Asura_ServerNode_GamesceneNode : public Asura_ServerNode_OrientedNode, public Asura_Gamescene_Node_Base {
public:
    Asura_ServerNode_GamesceneNode(unsigned int uGuid);
    virtual ~Asura_ServerNode_GamesceneNode();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    static void CreateFromChunkBuffer(unsigned int uGuid, const char *&pcChunkBuffer);
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    void EnterNode(unsigned int uActorGuid);
    void ExitNode();
    void GetShoveDirection(Asura_Vector_3 &xShoveDirection);
    virtual bool IsBaseOrDerivativeOf(unsigned short usClassification) const;
    static Asura_ServerNode_GamesceneNode *FindEntity(const unsigned int &uGuid);
    bool GetCanStandEmergeLeft() const { return m_bCanStandEmergeLeft; }
    bool GetCanStandEmergeRight() const { return m_bCanStandEmergeRight; }
    bool GetCanCrouchEmergeLeft() const { return m_bCanCrouchEmergeLeft; }
    bool GetCanCrouchEmergeRight() const { return m_bCanCrouchEmergeRight; }
    bool GetCanCrouchEmergeUp() const { return m_bCanCrouchEmergeUp; }
    float GetMaxCoverAngleClockwise() const { return m_fMaxCoverAngleClockwise; }
    float GetMaxCoverAngleAnticlockwise() const { return m_fMaxCoverAngleAnticlockwise; }
    bool GetStopHere() const { return m_bStopHere; }
    bool IsLocked() const { return m_bLockedDueToShare; }
    bool NeverStopHere() const { return m_bNeverStopHere; }
    void SetLock(bool bLock) { m_bLockedDueToShare = bLock; }

    union {
        unsigned int m_uGamesceneNodeFlags;                         // 0x60
        struct {
            unsigned int m_bCanCrouchEmergeLeft : 1;
            unsigned int m_bCanCrouchEmergeRight : 1;
            unsigned int m_bCanCrouchEmergeUp : 1;
            unsigned int m_bCanStandEmergeLeft : 1;
            unsigned int m_bCanStandEmergeRight : 1;
            unsigned int m_bLockedDueToShare : 1;
            unsigned int m_bNeverStopHere : 1;
            unsigned int m_bStopHere : 1;
            unsigned int SpareBits_GamesceneNode : 24;
        };
    };
protected:
    float m_fMaxCoverAngleClockwise;                                // 0x64
    float m_fMaxCoverAngleAnticlockwise;                            // 0x68
    float m_fShoveOrientX;                                          // 0x6C
    float m_fShoveOrientY;                                          // 0x70
    unsigned int m_uShoveType;                                      // 0x74
    unsigned int m_uCurrentActorGuid;                               // 0x78 occupying actor
    unsigned short m_usNodeArrivalMessageBlock;                     // 0x7C
    unsigned short m_usNodeDepartureMessageBlock;                   // 0x7E

public:
    static Asura_Hashed_List<Asura_ServerNode_GamesceneNode> s_xGamesceneNodeList;
};

inline Asura_ServerNode_GamesceneNode *Asura_ServerNode_GamesceneNode::FindEntity(const unsigned int &uGuid)
{
    return s_xGamesceneNodeList.FindEntity(uGuid, false);
}
typedef char AsuraServerNodeGamesceneNodeSize[sizeof(Asura_ServerNode_GamesceneNode) == 128 ? 1 : -1];

#endif
