#ifndef SIMP_SERVERENTITY_ACTOR_H
#define SIMP_SERVERENTITY_ACTOR_H

#include "Asura_StreamValueViews.h"
#include "Axon_Gamescene_AnimSequenceData.h"
#include "Simp_Weapon_Data.h"
#include "Simp_ServerEntity_PickupObject.h"   // the server physical object chain
#include "Simp_ActorEnums.h"
#include "Simp_Dialogue_Manager.h"   // SIMP_DIALOGUE_ACTIONNAMES

class Asura_Message;
class Asura_Chunk_Stream;
class Asura_Blueprint;
class Asura_Entity_Server;
class Asura_Physics_Object;
class Axon_Project_Brain;
class Simp_Msg_Damage;
class Stored_Melee_Data;
class Simp_Movement_System;
template<class T> class Asura_Hashed_List;

// Switches an actor's allegiance and how it reacts to each allegiance.
class Simp_Msg_SwitchAllegiance {
public:
    unsigned int m_uNewAllegiance;                              // 0x00
    unsigned int m_auAllegianceReaction[NUM_SIMP_ALLEGIANCES];  // 0x04
};
//-----------------------------------------------------------------------------
// Purpose: Server side of every game character (players, buddies, NPCs). Brain, health and damage, request/
// state flags, respawn pos, melee data, allegiance + reactions to other allegiances, character and bounding-box
// types, dialogue. Every server actor kept in a list.
//-----------------------------------------------------------------------------
class Simp_ServerEntity_Actor : public Simp_ServerEntity_PhysicalObject {
public:
    static Asura_Hashed_List<Simp_ServerEntity_Actor> s_xList;
    // Finds a server actor by entity GUID.
    static Simp_ServerEntity_Actor *FindEntity(unsigned int guid) { return FindAttractorParent(s_xList, guid); }
    static Asura_Hashed_List<Simp_ServerEntity_Actor> *GetList();
    bool IsDazed() const { return m_bIsDazed; }
    static void CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr);
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual void InitialiseFromChunkBuffer(const char *&pcChunkBfr);
    virtual void MakeDeadByMessage(const Simp_Msg_Damage *pxMessage);
    virtual void TakeDamageByMessage(const Simp_Msg_Damage *pxMessage);
    virtual void Update();
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual bool IsFilledFromChunkBuffer() const;
    virtual int GetChunkBufferSize();
    virtual void FillInChunkBuffer(char *&);
    virtual bool GetIsTargetable() const { return m_bIsTargetable; }
    Simp_ServerEntity_Actor(unsigned int uGuid);
    virtual ~Simp_ServerEntity_Actor();
    virtual void MakeClientUpdateMessage();
    virtual void PostLoadInitialise();
    virtual void InitialiseFromBlueprint(const Asura_Blueprint &xBlueprint);
    virtual void TeleportTo(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xOrientation, bool bInformClients);
    virtual float GetMeleeDamage() const;
    virtual bool IsFlinching() const;
    virtual void SetActive(bool bActive, bool bInformClients);
    virtual void SetIsMobable(bool bIsMobable);
    virtual void SetIsTransitionalMobMember(bool bIsTransitionalMobMember);
    virtual void SetIsInMob(bool bIsInMob);
    virtual void Respawn(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xOrientation);
    virtual bool CanStoreRespawnLocation(bool bDoLOSTest);
    virtual void UsePower(float fPower);
    virtual bool IsBerserk() const;
    virtual void SetIsTargetable(bool bIsTargetable);
    virtual int GetDamageLevel(float fDamage) const;
    virtual unsigned int ChooseDamageFlinchMove(const Simp_Msg_Damage *pxMessage);
    virtual bool CanRevive() const;
    virtual void DropPowerOrb() const;
    static void AddConsoleCommands();
    static float s_fDialogueEnemyDefeatedRange;
    static float s_fBerserkDamageMultiplier;
    bool IsActive() const { return m_bIsActive; }
    unsigned int GetActorBlueprintHashID() const { return m_uActorBlueprintHashID; }
    SIMP_CHARACTER_TYPE GetCharacterType() const { return m_eCharacterType; }
    Axon_Project_Brain *GetActorBrain() const { return m_pxBrain; }
    unsigned int m_uUnused24;                       // 0x24
    Axon_Project_Brain *m_pxBrain;                          // 0x28 the AI brain
    // Number of actors attacking this one. The const TooManyAttackersRejection changes it.
    mutable unsigned int m_uNumAttackers;                   // 0x2C
    Axon_Gamescene_AnimSequenceData m_xAnimSequenceData;    // 0x30
    float m_fStunTimer, m_fBlockingTimer, m_fPunchRequestedTimer, m_fLastDamageTime;   // 0x48
    union {
        unsigned int m_uActorFlags;                         // 0x58
        struct {
            unsigned int m_bUseRequested:1, m_bPunchRequested:1,
                m_bRangedFireRequested:1, m_bIsBlocking:1,
                m_bReactPCCombatDialoguePlayed:1, m_bIsDazed:1,
                // Bit 25 comes from the blueprint. Tested when the actor dies or flinches.
                m_bCanBeKnockedDown:1, SpareBits_ActorFlags:25;
        };
    };
    int m_iCurrentDialogueNameIndex;                        // 0x5C
    Asura_Vector_3 m_xRespawnPosition;                      // 0x60
    float m_fRespawnOri;                                    // 0x6C
    Asura_Vector_3 m_xRespawnTestPosition;                  // 0x70
    float m_fRespawnTestOri;                                // 0x7C
    bool m_bRespawnPositionValid;                           // 0x80
    float m_fRespawnUpdateTimer;                            // 0x84
    unsigned int m_uNumValidRespawnFrames;                  // 0x88
    // The waypoint nearest the respawn position, kept up to date by the route manager.
    unsigned short m_usRespawnWaypoint;                     // 0x8C
    union {                                                 // 0x90
        unsigned int m_uChunkedActorFlags;
        struct { unsigned int m_bIsActive:1, m_bIsMobable:1, m_bIsInMob:1,
                              m_bCanDie:1, m_bIsInvulnerable:1,
                              m_bIsTransitionalMobMember:1, m_bIsTargetable:1,
                              SpareBits_ChunkedActorFlags:25; };
    };
    unsigned int m_uUseGuid;                                // 0x94
    Stored_Melee_Data *m_pxStoredMeleeData;                 // 0x98
    unsigned int m_uActorBlueprintHashID, m_uAnimTableHashID, m_uBehaviourManager;   // 0x9C
    SIMP_ALLEGIANCE m_eAllegiance;                          // 0xA8
    SIMP_ALLEGIANCE_REACTION m_aeAllegianceReaction[NUM_SIMP_ALLEGIANCES];   // 0xAC how it reacts to each allegiance
    SIMP_CHARACTER_TYPE m_eCharacterType;                   // 0xC0
    SIMP_BB_TYPE m_eBoundingBoxType;                        // 0xC4
    float m_fAllowedDistanceFromGuardZone;                  // 0xC8
    bool IsDead() const { return m_fHealth <= 0.0f; }
    bool IsHostileTowards(SIMP_ALLEGIANCE eAllegiance) const;
    void SetIsBlocking(bool bIsBlocking);
    void RequestPunch(const bool bPunch);
    // Can the reviver revive this downed actor, plus the revive itself.
    bool CanBeRevived(const Simp_ServerEntity_Actor *pxSaviour) const;
    void Revive(const Simp_ServerEntity_Actor *pxSaviour);
    bool IsUseRequested() const { return m_bUseRequested; }
    bool IsRangedFireRequested() const { return m_bRangedFireRequested; }
    // The last position and heading the actor could be put back at.
    const Asura_Vector_3 &GetRespawnPosition() const;
    float GetRespawnOri() const;
    void SetRespawnPosition(const Asura_Vector_3 &xPosition);
    void SetRespawnOri(float fOri);
    bool IsVulnerableTo(SIMP_DEATHVOLUMETYPE eType);
    Simp_Movement_System *GetMovementSystem() const;
    SIMP_ALLEGIANCE GetAllegiance() const { return m_eAllegiance; }
    bool IsMoveInProgress() const;
    // Plays the actor's dialogue for an action, or the announcer's.
    void PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAMES eActionName) const;
    void PlayAnnouncedDialogueEvent(SIMP_DIALOGUE_ACTIONNAMES eActionName) const;
    bool IsMeleeAttacking() const;
    // Constrains the physics object's axes.
    void SetPhysicsObjectAxisConstraint(int iAxisConstraint);
    void SetPhysicsObjectType(int iType, bool bPreserveVelocity);
    void SetCollisionObject(int iActorBBIndex);
    void PlayImpactSoundEvent(unsigned int *puTarget, int iCount);
    // Sets the bounding-box type and the collision box that goes with it.
    void SetBBType(const SIMP_BB_TYPE eType);
    // Has the actor strayed too far outside its waypoints? Should it turn down another attacker because too many are
    // on it already?
    bool IsTooFarOutsideWaypoints() const;
    bool TooManyAttackersRejection(const Simp_ServerEntity_Actor *pxAttacker) const;
    void UpdateRespawnLocation();
    void UpdateStoredMeleeAttack();
};

// Layout checks
#define SIMP_SERVER_ACTOR_OFFSET(type, member, offset) \
    typedef char type##_##member##_offset[(unsigned)&((type *)0)->member == offset ? 1 : -1]
SIMP_SERVER_ACTOR_OFFSET(Asura_ServerEntity_PhysicalObject, m_fHealth, 44);
SIMP_SERVER_ACTOR_OFFSET(Simp_ServerEntity_Actor, m_uPendingParentGuid, 20);
SIMP_SERVER_ACTOR_OFFSET(Simp_ServerEntity_Actor, m_uPendingParentMarkerHashID, 24);
SIMP_SERVER_ACTOR_OFFSET(Simp_ServerEntity_Actor, m_uSoundEventImpactHashID, 28);
SIMP_SERVER_ACTOR_OFFSET(Simp_ServerEntity_Actor, m_fLastImpactSoundTime, 32);
SIMP_SERVER_ACTOR_OFFSET(Simp_ServerEntity_Actor, m_pxBrain, 40);
SIMP_SERVER_ACTOR_OFFSET(Simp_ServerEntity_Actor, m_uNumAttackers, 44);
SIMP_SERVER_ACTOR_OFFSET(Simp_ServerEntity_Actor, m_xAnimSequenceData, 48);
SIMP_SERVER_ACTOR_OFFSET(Simp_ServerEntity_Actor, m_iCurrentDialogueNameIndex, 92);
SIMP_SERVER_ACTOR_OFFSET(Simp_ServerEntity_Actor, m_xRespawnPosition, 96);
SIMP_SERVER_ACTOR_OFFSET(Simp_ServerEntity_Actor, m_uNumValidRespawnFrames, 136);
SIMP_SERVER_ACTOR_OFFSET(Simp_ServerEntity_Actor, m_usRespawnWaypoint, 140);
SIMP_SERVER_ACTOR_OFFSET(Simp_ServerEntity_Actor, m_uChunkedActorFlags, 144);
SIMP_SERVER_ACTOR_OFFSET(Simp_ServerEntity_Actor, m_uUseGuid, 148);
SIMP_SERVER_ACTOR_OFFSET(Simp_ServerEntity_Actor, m_pxStoredMeleeData, 152);
SIMP_SERVER_ACTOR_OFFSET(Simp_ServerEntity_Actor, m_uActorBlueprintHashID, 156);
SIMP_SERVER_ACTOR_OFFSET(Simp_ServerEntity_Actor, m_uAnimTableHashID, 160);
SIMP_SERVER_ACTOR_OFFSET(Simp_ServerEntity_Actor, m_uBehaviourManager, 164);
SIMP_SERVER_ACTOR_OFFSET(Simp_ServerEntity_Actor, m_eAllegiance, 168);
SIMP_SERVER_ACTOR_OFFSET(Simp_ServerEntity_Actor, m_aeAllegianceReaction, 172);
SIMP_SERVER_ACTOR_OFFSET(Simp_ServerEntity_Actor, m_eCharacterType, 192);
SIMP_SERVER_ACTOR_OFFSET(Simp_ServerEntity_Actor, m_eBoundingBoxType, 196);
SIMP_SERVER_ACTOR_OFFSET(Simp_ServerEntity_Actor, m_fAllowedDistanceFromGuardZone, 200);
#undef SIMP_SERVER_ACTOR_OFFSET

#endif
