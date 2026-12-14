#ifndef SIMP_SERVERENTITY_PROJECTILE_H
#define SIMP_SERVERENTITY_PROJECTILE_H

// Server projectile (slingshot shots, barrels, lasers, anything else characters fire) and the message that
// fires one.
#include "Axon_PickupViews.h"
#include "Simp_Bart_Message.h"
#include "Simp_Material_Enums.h"
#include "Simp_Projectile_Enums.h"

class Asura_Message;
class Simp_ServerActor_StubbornApe;
class Simp_Msg_Damage;
class Asura_Chunk_Stream;

// Projectile in flight. A physics object with a timer, power, impact sounds, its type, firer and target.
// Every projectile is kept in s_xList.
class Simp_ServerEntity_Projectile : public Simp_ServerEntity_PhysicsObject {
public:
    // One kind of projectile: its skin, gravity scale, elasticity, mass and flags.
    struct ProjectileData {
        unsigned int m_uSkinHash;           // 0x00
        float m_fGravityScale;              // 0x04
        float m_fElasticity;                // 0x08
        float m_fMass;                      // 0x0C
        unsigned int m_uFlags;              // 0x10
    };
    Simp_ServerEntity_Projectile(unsigned int uGUID);
    virtual ~Simp_ServerEntity_Projectile();
    virtual void Update();
    static void AddConsoleCommands();
    virtual void MakeDeadByMessage(const Simp_Msg_Damage *pxDamage);
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual void InitialiseFromChunkBuffer(const char *&pcChunkBfr);
    virtual void MakeClientUpdateMessage();
    static void CreateFromMessage(const Asura_Message *pxMessage, const Simp_ServerEntity_PhysicalObject *pxFirer);
    static void CreateBarrelFromMessage(const Asura_Message *pxMessage, const Simp_ServerActor_StubbornApe *pxFirer);
    virtual void TakeDamageByMessage(const Simp_Msg_Damage *pxDamage);
    static const ProjectileData axSIMP_PROJECTILES[NUM_SIMP_PROJECTILES];
    float m_fTimer;                         // 0x5C
    float m_fPower;                         // 0x60 the damage it carries
    float m_fTimeLastSoundPlayed;           // 0x64
    float m_fImpactPersonSoundVolume;       // 0x68
    float m_fImpactMaterialSoundVolume;     // 0x6C
    unsigned int m_uLastHit;                // 0x70 the last thing it hit
    Asura_Vector_3 m_xLastVelocity;         // 0x74
    SIMP_PROJECTILE m_eType;                // 0x80
    unsigned int m_uFirer;                  // 0x84 who fired it
    unsigned int m_uTarget;                 // 0x88 what it is aimed at (999: nothing)
    union {
        unsigned int m_uProjectileFlags;    // 0x8C
        struct {
            unsigned int m_bImpactPersonSoundShouldPlay:1, m_bImpactSurfaceSoundShouldPlay:1, m_bHasHitSomething:1,
                m_uProjectileSpareFlags:29;
        };
    };
    SIMP_MATERIAL_TYPE m_eImpactSurface;    // 0x90
    // Every projectile, and the lookup by guid.
    static Asura_Hashed_List<Simp_ServerEntity_Projectile> s_xList;
    static Simp_ServerEntity_Projectile *FindEntity(unsigned int guid) { return FindAttractorParent(s_xList, guid); }
};
typedef char SimpProjectileTimerOffset[(unsigned)&((Simp_ServerEntity_Projectile *)0)->m_fTimer == 92 ? 1 : -1];
typedef char SimpProjectileFlagsOffset[(unsigned)&((Simp_ServerEntity_Projectile *)0)->m_uProjectileFlags == 140 ? 1 : -1];

// Message an entity sends itself to fire a projectile: type, target (999: none), start position and
// direction, launch speed and power. Barrels go to CreateBarrelFromMessage.
struct Simp_Msg_FireProjectile {
    SIMP_PROJECTILE m_eType;        // 0x0
    unsigned int m_uTarget;         // 0x4
    Asura_Vector_3 m_xPosition;     // 0x8
    Asura_Vector_3 m_xDirection;    // 0x14
    float m_fSpeed;                 // 0x20
    float m_fPower;                 // 0x24
};
typedef char SimpMsgFireProjectileSize[sizeof(Simp_Msg_FireProjectile) == 40 ? 1 : -1];

#endif
