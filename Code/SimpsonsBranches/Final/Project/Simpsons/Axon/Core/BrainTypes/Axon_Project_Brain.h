#ifndef AXON_PROJECT_BRAIN_H
#define AXON_PROJECT_BRAIN_H
#include "Axon_Brain.h"
class Simp_ServerEntity_Actor;
class Simp_ClientEntity_Actor;
class Axon_Project_Knowledge_System;
class Axon_Project_Tactical_System;
class Asura_Collision_Object;
class Asura_Mempool;
//-----------------------------------------------------------------------------
// Purpose: Game AI brain. Server + client actor it drives, knowledge and tactical systems, current target,
//          destination, guard zone, blocking chances, and what the actor can do.
//-----------------------------------------------------------------------------
class Axon_Project_Brain : public Axon_Brain {
public:
    Axon_Project_Brain(Simp_ServerEntity_Actor *pxActor);
    virtual ~Axon_Project_Brain();
    virtual void Initialise();
    virtual void PostLoadInitialise();
    virtual void Shutdown();
    virtual void DoPerFrameUpdate(float fTimeslice);
    virtual void InitialiseFromBlueprint(const Asura_Blueprint &xBlueprint);
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual Axon_Behaviour *CreateBehaviour(unsigned int uBehaviourType, const Asura_Message *pxMessage);
    virtual void DestroyBehaviour(Axon_Behaviour *&pxBehaviour);
    virtual void RegisterCallbacks();
    virtual void UnregisterCallbacks();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual void UpdateKnowledge(float fTimeslice);
    void SetOrientation(const Asura_Euler_3 &xEuler);
    void SetOrientation(const Asura_Matrix_3x3 &xOrientation);
    void SetPosition(const Asura_Vector_3 &xPosition);
    const Asura_Collision_Object *GetCollisionObject() const;
    void DisableNPCCollisions(bool bSetOnOff);
    Simp_ServerEntity_Actor *m_pxMyServerActor;                     // 0x28
    Simp_ClientEntity_Actor *m_pxMyClientActor;                     // 0x2C
    int m_iKnowledgeUpdateHandle;                                   // 0x30
    Axon_Project_Knowledge_System *m_pxKnowledgeSystem;             // 0x34
    Axon_Project_Tactical_System *m_pxTacticalSystem;               // 0x38
    unsigned int m_uCurrentTargetGuid, m_uCodeAnimFlags;            // 0x3C, 0x40
    unsigned int m_uStartGamesceneNode, m_uCurrentGuardZone;        // 0x44, 0x48
    Asura_Vector_3 m_xCurrentDestination;                           // 0x4C
    float m_fMeleeBlockChance, m_fRangedBlockChance;                // 0x58, 0x5C
    union {
        unsigned int m_uProjectBrainFlags;                          // 0x60
        struct {
            // Set from the actor's blueprint. UseAnimMovement takes the actor's velocity from its animation.
            unsigned int m_bUseAnimMovement:1, m_bHasDashAttack:1,
                m_bHasMeleeAttack:1, m_bHasRangedAttack:1,
                m_bHasStompAttack:1, m_bIgnoreAttractors:1,
                m_bMobAttackingNonActor:1, m_bHasBerserkAttack:1,
                m_bCanJump:1, m_bCanFall:1,
                m_bCanFallFar:1, m_bCanGamesceneFire:1, m_bCanStrafe:1,
                // Bit 16 is set while a cutscene runs. Bit 17 keeps the pause state from before it.
                m_bMeleeAttacking:1, m_bPausedAfterCutscene:1, m_bInCutscene:1,
                SpareBits_BrainFlags:16;
        };
    };
    union {
        unsigned int m_uMoveableFlags; // 0x64
        struct {
            // Movement flags, copied from the moveable message. Bit 29 lets follow behaviours create and keep their
            // movement children.
            unsigned int m_bCanMove:1, m_bCanStationaryFire:1, m_bFollowMovementEnabled:1,
                m_uMoveableFlagsUnusedBits:29;
        };
    };
    void StandStill();
    // The actor's velocity, or zero without a physics object.
    void GetActorVelocity(Asura_Vector_3 &xLinVel) const;
    // The pathfinder flags for the actor's movement abilities.
    void SetPathFindingFlags(unsigned int &uFlags);
    // Lets the brain act on a mob order from a threat. Returns true if it took it.
    bool HandleMobOrder(unsigned int uGuid);
    bool IsTooFarOutsideGuardZone() const;
    void SetLinVelocity(const Asura_Vector_3 &xVelocity);
    Simp_ServerEntity_Actor *GetActor() const { return m_pxMyServerActor; }
    unsigned int GetCurrentTargetGuid() const { return m_uCurrentTargetGuid; }
    const Asura_Vector_3 *GetActorPosition() const;
    const Asura_Matrix_3x3 *GetActorOrientation() const;
    void SetCurrentTargetGuid(const unsigned int uGuid) { m_uCurrentTargetGuid = uGuid; }
    void AddCodeAnimFlag(const unsigned int uFlag) { m_uCodeAnimFlags |= uFlag; }
    void ResetCodeAnimFlags() { m_uCodeAnimFlags = 0; }
    // Resets the current behaviour unless it's the gamescene behaviour (type 5).
    void ResetBehaviourState() const;
    bool NeedToDodge(Asura_Vector_3 &xDodgeDirection, bool bOnlyHomerball) const;
    // The minimum and maximum distance for an attack type.
    void GetAttackRange(int iAttackType, float &fMinRange, float &fMaxRange) const;
    bool CanStrafe() const;
    void SetStrafeControl(bool bStrafe, const Asura_Vector_3 &xDirection);
    bool IsFlinching() const;
    bool IsMoveInProgress() const;
    bool CheckForMeleeBlocking(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xOrientation) const;
    static void DetermineLargestBehaviourSize();
    static void InitialiseMempools();
    static void ShutdownMempools();
    static void AddConsoleCommands();
    void InitialiseMobMember(const unsigned int uMargeGuid);
    void DoKnowledgeUpdate(const float fTimeslice) { UpdateKnowledge(fTimeslice); }
    void DoMeleeCombo();
    void CreateTouchKnowledge(const unsigned int uSourceGuid, const unsigned int uClassification, const float fDamage,
                              const Asura_Vector_3 &xPosition, const Asura_Vector_3 &xDirection,
                              const unsigned int uDamageType);
    bool IsPerformingDashAttack() const;
    bool IsPerformingBerserkAttack() const;
    void Respawn();
    static bool s_bRenderAIGuids;
    static bool s_bRenderAIBehaviourStates;
    static bool s_bRenderAIPathLines;
    static unsigned int s_uLargestBehaviourSize;
    static Asura_Mempool *s_pxBehaviourMempool;
    // Handle is read through an inline call so it gets read again after the test.
    int GetKnowledgeUpdateHandle() const { return m_iKnowledgeUpdateHandle; }
};
typedef char AxonProjectBrainStorageSize[sizeof(Axon_Project_Brain)==104?1:-1];
#endif
