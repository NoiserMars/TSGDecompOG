#ifndef ASURA_GAMESCENE_NODE_BASE_H
#define ASURA_GAMESCENE_NODE_BASE_H

class Asura_Chunk_Stream;

// Gamescene node base. Behaviour flags, A* index, special-action chance, exit wait times and conditions, anim
// sequence, actor-range test. Read from / written to chunk streams.
class Asura_Gamescene_Node_Base {
public:
    Asura_Gamescene_Node_Base();
    // NOTE: the dtor is pure virtual but still has a body.
    virtual ~Asura_Gamescene_Node_Base() = 0;
    virtual bool IsBaseOrDerivativeOf(unsigned short usClassification) const;
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    unsigned int GetExitConditions() const { return m_uExitConditions; }
    bool CanCrouch() const { return m_bCanCrouch; }
    bool CanStand() const { return m_bCanStand; }
    bool GetCompleteBehaviourOnDeparture() const { return m_bCompleteBehaviourOnDeparture; }
    bool DisableActorCollisions() const { return m_bDisableActorCollisions; }
    bool DontTestDynamicsPosition() const { return m_bDontTestDynamicsPosition; }
    bool IsFollowGround() const { return m_bFollowGround && !m_bToolsCancelledFollowGround; }
    unsigned int GetRangeActorGuid() const { return m_uRangeActorGuid; }
    float GetRangeFromActor() const { return m_fRangeFromActor; }
    unsigned int GetSpecialAction() const { return m_uSpecialAction; }
    float GetMinExitWaitTime() const { return m_fMinExitWaitTime; }
    float GetMaxExitWaitTime() const { return m_fMaxExitWaitTime; }
    unsigned int GetAnimationSequenceID() const { return m_uAnimationSequenceID; }

protected:
    union {
        unsigned int m_uGamesceneBaseFlags;                         // 0x4
        struct {
            unsigned int m_bCanCrouch : 1;
            unsigned int m_bCanStand : 1;
            unsigned int m_bCompleteBehaviourOnDeparture : 1;
            unsigned int m_bDisableActorCollisions : 1;
            unsigned int m_bDontTestDynamicsPosition : 1;
            unsigned int m_bFollowGround : 1;
            unsigned int m_bIgnoreCombat : 1;
            unsigned int m_bToolsCancelledFollowGround : 1;
            unsigned int SpareBits_GamesceneBase : 24;
        };
    };
public:
    int m_iAStarIndex;                                              // 0x8
protected:
    float m_fSpecialActionChance;                                   // 0xC
    float m_fMinExitWaitTime;                                       // 0x10
    float m_fMaxExitWaitTime;                                       // 0x14
    unsigned int m_uAnimationSequenceID;                            // 0x18
    unsigned int m_uExitConditions;                                 // 0x1C
    unsigned int m_uSpecialAction;                                  // 0x20
    float m_fRangeFromActor;                                        // 0x24
    unsigned int m_uRangeActorGuid;                                 // 0x28
};
typedef char AsuraGamesceneNodeBaseSize[sizeof(Asura_Gamescene_Node_Base) == 44 ? 1 : -1];

#endif
