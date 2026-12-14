#ifndef SIMP_CLIENTACTOR_NPC_H
#define SIMP_CLIENTACTOR_NPC_H

// Client NPC base class, shared by all the game's client NPC actors.
#include "Simp_ClientEntity_ActorViews.h"
#include "Simp_WeaponType.h"

// NOTE: the engine allocates these with malloc, and the deleting dtor calls free directly.
extern "C" void *malloc(unsigned long size);
extern "C" void free(void *memory);
#include "Asura_Platform_MemoryManagement.h"   // shared global allocators

//-----------------------------------------------------------------------------
// Purpose: Client-side game NPC. Weapon animation attach/detach, aiming, strafing, knockdown recovery, and the
//          anims the server asks for. Keeps every client NPC in a list.
//-----------------------------------------------------------------------------
class Simp_ClientActor_NPC : public Simp_ClientEntity_Actor {
public:
    // Mob actions that GetAnimIDForWeapon and GetSkinIDForWeapon choose for.
    enum MobAnimType {
        MOB_ANIM_EQUIP_MELEE, MOB_ANIM_EQUIP_RANGED, MOB_ANIM_EQUIP_TOOL,
        MOB_ANIM_CONCEAL_MELEE, MOB_ANIM_CONCEAL_RANGED, MOB_ANIM_CONCEAL_TOOL,
        MOB_ANIM_ATTACK_MELEE, MOB_ANIM_ATTACK_RANGED,
        MOB_ANIM_IDLE_MELEE, MOB_ANIM_IDLE_RANGED, MOB_ANIM_IDLE_RANGED_ALT,
        MOB_ANIM_TAUNT_MELEE, MOB_ANIM_TAUNT_RANGED, MOB_ANIM_TAUNT_TOOL
    };

    Simp_ClientActor_NPC();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual ~Simp_ClientActor_NPC();
    virtual void Update();
    virtual void SetAlpha(float fAlpha);
    virtual void UpdateCodeAnimFlagEvents();
    virtual bool GetAimEuler(Asura_Euler_3 &xEuler) const;
    bool UsesStrafeControl() const { return m_bUseStrafeControl; }
    bool IsUseRequested() const { return m_bUseRequested; }
    bool IsMobable() const { return m_bIsMobable; }
    bool IsInMob() const { return m_bIsInMob; }
    bool IsKeepingWeaponAway() const { return m_bKeepWeaponAway; }
    virtual bool GetStrafeAnimID(unsigned int &uAnimID, unsigned int uCodeAnimFlags) const;
    WeaponType GetWeaponType(unsigned int uSkinHash) const;
    void SetFlinchSoundEventHashID(unsigned int uHash);
    void AttachWeapon();
    void DetachWeapon(bool bAbortMove, bool bPlayConcealAnim);
    unsigned int GetAnimIDForWeapon(const MobAnimType eType) const;
    unsigned int GetSkinIDForWeapon(const MobAnimType eType) const;
    void SendStandStillMessage();
    // Weapon the NPC holds, by kind.
    inline bool IsHoldingMeleeWeapon() const;
    inline bool IsHoldingRangedWeapon() const;
    inline bool IsHoldingTool() const;
    inline bool IsUsingRangedWeapon() const;
    inline bool IsHoldingWeapon() const;
    inline bool WantsRangedWeapon() const;
    inline unsigned int GetTableAnimID(unsigned int uAnimID) const;
    inline unsigned int GetWeaponIdleAnimID() const;
    inline void SendWeaponType(WeaponType eWeaponType);
    // Chance a mob attack plays its first animation instead of the alternative.
    static float s_fAlternateAnimChance;
    static void Create(const Asura_Message *pxMsg);
    static Asura_Hashed_List<Simp_ClientActor_NPC> s_xList;
    // Finds a client NPC by entity GUID.
    static Simp_ClientActor_NPC *FindEntity(unsigned int guid);

    Asura_Animation *m_pxWeaponAnimation;       // 0xD8 attached weapon's animation
    unsigned int m_uWeaponAttachDetachAnimHash; // 0xDC equip / conceal animation
    unsigned int m_uWeaponIdleAnimHash;         // 0xE0 weapon-specific idle
    unsigned int m_uWeaponCodeEventAnimHash;    // 0xE4 animation started by a code event
    unsigned int m_uWeapon;              // 0xE8
    unsigned int m_uRangedWeapon;        // 0xEC
    unsigned int m_uTool;                // 0xF0
    float m_fSecondsSpentInKnockdown;    // 0xF4 time spent knocked down
    float m_fIdleTimer;                  // 0xF8
    float m_fWeaponLinkTimer;           // 0xFC game time until the weapon animation is linked
    unsigned int m_uAnimToPlay;          // 0x100 animation the server asked for
    Asura_Euler_3 m_xAimEuler;          // 0x104 aim direction from the server
    WeaponType m_eLastWeaponType;      // 0x110 last reported weapon type
    float m_fStrafeHeading;            // 0x114 heading the strafe animation is picked from
    union {
        unsigned int m_uNPCFlags; // 0x118
        struct {
            // Requests from the mob.
            unsigned int m_bMobAttackRequested:1, m_bMobBuildRequested:1,
                m_bMobWaitRequested:1, m_bMobRangedAttackRequested:1;
            // Whether the server's aim, strafe and head-aim directions get used.
            // m_bAimingRangedWeapon and m_bKeepWeaponAway come from the server. The stun effect and the thrown
            // rock are client-only state.
            unsigned int m_bUseAimEuler:1, m_bAimingRangedWeapon:1,
                m_bUseStrafeControl:1, m_bKeepWeaponAway:1,
                m_bUseHeadAimEuler:1, m_bStunPFXAttached:1, m_bThrowingRock:1, SpareBits_NPCFlags:21;
        };
    };
};

// Layout checks
#define SIMP_NPC_OFFSET(field, offset) \
    typedef char NPC_##field##_offset[(unsigned)&((Simp_ClientActor_NPC *)0)->field == offset ? 1 : -1]
SIMP_NPC_OFFSET(m_pxWeaponAnimation, 216);
SIMP_NPC_OFFSET(m_uWeaponAttachDetachAnimHash, 220);
SIMP_NPC_OFFSET(m_uWeaponIdleAnimHash, 224);
SIMP_NPC_OFFSET(m_uWeaponCodeEventAnimHash, 228);
SIMP_NPC_OFFSET(m_uWeapon, 232);
SIMP_NPC_OFFSET(m_uRangedWeapon, 236);
SIMP_NPC_OFFSET(m_uTool, 240);
SIMP_NPC_OFFSET(m_fSecondsSpentInKnockdown, 244);
SIMP_NPC_OFFSET(m_fIdleTimer, 248);
SIMP_NPC_OFFSET(m_fWeaponLinkTimer, 252);
SIMP_NPC_OFFSET(m_uAnimToPlay, 256);
SIMP_NPC_OFFSET(m_xAimEuler, 260);
SIMP_NPC_OFFSET(m_eLastWeaponType, 272);
SIMP_NPC_OFFSET(m_fStrafeHeading, 276);
SIMP_NPC_OFFSET(m_uNPCFlags, 280);
#undef SIMP_NPC_OFFSET

#endif
