#ifndef SIMP_SERVERACTOR_NPC_H
#define SIMP_SERVERACTOR_NPC_H

#include "Simp_ServerEntity_Actor.h"
#include "Simp_Weapon_Data.h"   // Simp_Weapon_Data
#include "Simp_Projectile_Enums.h"   // SIMP_PROJECTILE
#include "Simp_WeaponType.h"

//-----------------------------------------------------------------------------
// Purpose: Server side of a game NPC, base of the server NPC actors.
// Start pos, weapons, power drops. Joins/follows Marge's mob and its orders, aims and strafes, can be
// hypnotised, plays ambient, sighting and taunt dialogue. Kept in the NPC, mob, buddy and not-buddy lists.
//-----------------------------------------------------------------------------
class Simp_ServerActor_NPC : public Simp_ServerEntity_Actor {
public:
    static void CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr);
    Simp_ServerActor_NPC(unsigned int uGuid);
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual void InitialiseFromChunkBuffer(const char *&pcChunkBfr);
    virtual void MakeDeadByMessage(const Simp_Msg_Damage *pxMessage);
    virtual void TakeDamageByMessage(const Simp_Msg_Damage *pxMessage);
    virtual void Update();
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual ~Simp_ServerActor_NPC();
    virtual void MakeClientUpdateMessage();
    virtual bool CanKnockBack(const Simp_Msg_Damage *pxMessage) const;
    virtual void PostLoadInitialise();
    virtual void InitialiseFromBlueprint(const Asura_Blueprint &xBlueprint);
    virtual float GetMeleeDamage() const;
    virtual void Respawn(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xOrientation);
    virtual unsigned int ChooseDamageFlinchMove(const Simp_Msg_Damage *pxMessage);
    virtual void DropPowerOrb() const;
    virtual bool IsUsingMeleeWeapon();
    virtual void PlayAmbientDialogue();
    Asura_Euler_3 m_xStartOrientation;                  // 0xCC
    Asura_Vector_3 m_xStartPosition;                    // 0xD8
    unsigned int m_uSoundEventPainHashID;               // 0xE4
    Simp_Weapon_Data m_axWeaponData[5];                 // 0xE8
    const Simp_Weapon_Data *GetWeaponData(unsigned int uIndex) const { return &m_axWeaponData[uIndex]; }
    unsigned int m_uWeapon, m_uRangedWeapon, m_uTool;   // 0x174
    float m_fSecondsSpentInKnockdown;                   // 0x180
    unsigned int m_uAnimToPlay;                         // 0x184
    unsigned int m_uPowerDropType, m_uMinNumberOfPowerDrops, m_uMaxNumberOfPowerDrops;   // 0x188
    unsigned int m_uMobOrderTargetGuid;                 // 0x194 the target of the mob order being carried out
    Asura_Euler_3 m_xAimEuler;                          // 0x198
    void SetAimEuler(const Asura_Euler_3 &xEuler) { m_xAimEuler = xEuler; }
    void SetAnimToPlay(const unsigned int uAnimHash) { m_uAnimToPlay = uAnimHash; }
    void SetUseHeadAimEuler(bool bUse) { m_bUseHeadAimEuler = bUse; }
    float m_fStrafeHeading, m_fJoinMobDialogueDelay;    // 0x1A4
    bool IsUsingRangedWeapon();
    // True if the mob asked this NPC for a ranged attack.
    bool IsMobRangedAttackRequested() const { return m_bMobRangedAttackRequested; }
    WeaponType m_eWeaponType;                           // 0x1AC
    // How many mob actions target this NPC, and how many of those are in mob action state 2.
    unsigned int m_uMobTargeterCount, m_uMobActionState2TargeterCount;   // 0x1B0
    union {                                             // 0x1B8
        unsigned int m_uNPCFlags;
        struct {
            unsigned int m_bMobAttackRequested:1, m_bMobBuildRequested:1,
                m_bMobWaitRequested:1, m_bMobRangedAttackRequested:1,
                m_bMobHasBeenRecruited:1, m_bMobHeadingToMobAttractor:1,
                m_bHypnotised:1, m_bReactToHomerballDialoguePlayed:1,
                m_bReactToBartmanDialoguePlayed:1,
                // Set once the PC-sighted and taunt dialogue have played. Respawn clears the first one.
                m_bPCSightedDialoguePlayed:1, m_bTauntDialoguePlayed:1;
            // Aim, strafe and head-aim flags get sent to the client NPC. Bit 17 is set by the Selmatty, Lard Lad and Stubborn
            // Ape ctors and also sent. Bit 14 is set when the NPC joins the mob.
            unsigned int m_bUseAimEuler:1, m_bAimingRangedWeapon:1,
                m_bUseStrafeControl:1, m_bKeepWeaponAway:1, m_bCowering:1,
                m_bUseHeadAimEuler:1, m_bJoinMobDialoguePending:1, SpareBits_NPCFlags:14;
        };
    };
    SIMP_ALLEGIANCE m_ePreHypnoAllegiance;              // 0x1BC allegiance before hypnosis
    SIMP_ALLEGIANCE_REACTION m_aePreHypnoAllegianceReaction[NUM_SIMP_ALLEGIANCES];   // 0x1C0
    float m_fHypoTimeStamp;                             // 0x1D4
    // When the next ambient dialogue can play (includes a random offset).
    float m_fAmbientDialogueTimeBase;                   // 0x1D8
    static Asura_Hashed_List<Simp_ServerActor_NPC> s_xList;
    // The NPCs in Marge's mob.
    static Asura_Hashed_List<Simp_ServerActor_NPC> s_xMob;
    // Finds a server NPC by entity GUID.
    static Simp_ServerActor_NPC *FindEntity(unsigned int guid) { return FindAttractorParent(s_xList, guid); }
    static void AddConsoleCommands();
    // Sends a mob member back to the mob.
    void RecallToMob();
    bool CanSwitch() const;
    static Asura_Hashed_List<Simp_ServerActor_NPC> s_xBuddies;
    static Asura_Hashed_List<Simp_ServerActor_NPC> s_xNotBuddies;
    // The buddy NPCs.
    static Asura_Hashed_List<Simp_ServerActor_NPC> *GetBuddyList();
    bool IsCarringOutMobOrder() const;
    // Takes a mob order at a target. True if the NPC carries it out.
    bool HandleMobOrder(unsigned int uTargetGuid);
    // Finds the buddy NPC for a meta GUID.
    static Simp_ServerActor_NPC *FindBuddyForMetaGUID(unsigned int uMetaGuid);
    // Hypnosis: the NPC switches to the player's side for s_fHynosisTimer seconds.
    void Hypnotise(unsigned int uHypnotiser);
    void Unhypnotise();
    bool IsHypnotised() const { return m_bHypnotised; }
    void JoinMob();
    // A buddy takes over its player's state.
    void SyncToPlayer();
    bool LoadWeaponData(const unsigned int uAttackBlueprintParam, const unsigned int uAttackType, const Asura_Blueprint &xBlueprint);
    void GetProjectileTypeAndVelocity(SIMP_PROJECTILE &eType, float &fSpeed) const;
    static float s_fDialogueReactToHomerballBartmanRange, s_fDialogueAmbientRepeatDelay, s_fDialogueAmbientRangeCutoff;
    static float s_fHynosisTimer, s_fSecondsSpentInKnockdown;
    static bool s_bMobMemberKnockedDownOnce;
};

// Layout checks
#define SIMP_SERVER_NPC_OFFSET(type, member, offset) \
    typedef char type##_##member##_offset[(unsigned)&((type *)0)->member == offset ? 1 : -1]
SIMP_SERVER_NPC_OFFSET(Simp_ServerActor_NPC, m_xStartOrientation, 204);
SIMP_SERVER_NPC_OFFSET(Simp_ServerActor_NPC, m_xStartPosition, 216);
SIMP_SERVER_NPC_OFFSET(Simp_ServerActor_NPC, m_uSoundEventPainHashID, 228);
SIMP_SERVER_NPC_OFFSET(Simp_ServerActor_NPC, m_axWeaponData, 232);
SIMP_SERVER_NPC_OFFSET(Simp_ServerActor_NPC, m_uWeapon, 372);
SIMP_SERVER_NPC_OFFSET(Simp_ServerActor_NPC, m_uRangedWeapon, 376);
SIMP_SERVER_NPC_OFFSET(Simp_ServerActor_NPC, m_uTool, 380);
SIMP_SERVER_NPC_OFFSET(Simp_ServerActor_NPC, m_fSecondsSpentInKnockdown, 384);
SIMP_SERVER_NPC_OFFSET(Simp_ServerActor_NPC, m_uAnimToPlay, 388);
SIMP_SERVER_NPC_OFFSET(Simp_ServerActor_NPC, m_uPowerDropType, 392);
SIMP_SERVER_NPC_OFFSET(Simp_ServerActor_NPC, m_uMinNumberOfPowerDrops, 396);
SIMP_SERVER_NPC_OFFSET(Simp_ServerActor_NPC, m_uMaxNumberOfPowerDrops, 400);
SIMP_SERVER_NPC_OFFSET(Simp_ServerActor_NPC, m_uMobOrderTargetGuid, 404);
SIMP_SERVER_NPC_OFFSET(Simp_ServerActor_NPC, m_xAimEuler, 408);
SIMP_SERVER_NPC_OFFSET(Simp_ServerActor_NPC, m_fStrafeHeading, 420);
SIMP_SERVER_NPC_OFFSET(Simp_ServerActor_NPC, m_fJoinMobDialogueDelay, 424);
SIMP_SERVER_NPC_OFFSET(Simp_ServerActor_NPC, m_eWeaponType, 428);
SIMP_SERVER_NPC_OFFSET(Simp_ServerActor_NPC, m_uMobTargeterCount, 432);
SIMP_SERVER_NPC_OFFSET(Simp_ServerActor_NPC, m_uMobActionState2TargeterCount, 436);
SIMP_SERVER_NPC_OFFSET(Simp_ServerActor_NPC, m_uNPCFlags, 440);
SIMP_SERVER_NPC_OFFSET(Simp_ServerActor_NPC, m_ePreHypnoAllegiance, 444);
SIMP_SERVER_NPC_OFFSET(Simp_ServerActor_NPC, m_aePreHypnoAllegianceReaction, 448);
SIMP_SERVER_NPC_OFFSET(Simp_ServerActor_NPC, m_fHypoTimeStamp, 468);
SIMP_SERVER_NPC_OFFSET(Simp_ServerActor_NPC, m_fAmbientDialogueTimeBase, 472);
#undef SIMP_SERVER_NPC_OFFSET

#endif
