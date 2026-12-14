#ifndef SIMP_SERVERENTITY_DAMAGEROBJECT_H
#define SIMP_SERVERENTITY_DAMAGEROBJECT_H
#include "Axon_PickupViews.h"
#include "Asura_HashedList.h"
#include "Simp_Message_Actor_BeginMeleeAttack.h"   // SIMP_DAMAGETYPE

class Asura_Message;
class Asura_Chunk_Stream;

// Server-side damager object: physics object that hurts what it hits. Deals its damage type and power (or
// kills outright, or knocks back). Last four hits remembered so it doesn't re-hit straight away. Can send what
// it kills to a death volume.
class Simp_ServerEntity_DamagerObject : public Simp_ServerEntity_PhysicsObject {
public:
    Simp_ServerEntity_DamagerObject(unsigned int uGuid);
    virtual ~Simp_ServerEntity_DamagerObject();
    virtual void Update();
    virtual bool HandleMessage(const Asura_Message *pxMsg);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual void InitialiseFromChunkBuffer(const char *&pcChunkBfr);
    virtual void MakeClientUpdateMessage();
    static void CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr);

    SIMP_DAMAGETYPE m_eDamageType;                                                    // 0x5C SIMP_DT_CRUSH by default
    float m_fPower;                                                                   // 0x60 40 by default
    float m_fImpactPower;                                                             // 0x64
    union {
        unsigned int m_uDamagerObjectFlags;                                           // 0x68
        struct {
            unsigned int m_bInstantKill : 1;
            unsigned int m_bKnockBack : 1;
            unsigned int m_uDamagerObjectSpareFlags : 30;
        };
    };
    unsigned int m_auRecentHits[4];                                                   // 0x6C
    float m_afRecentHitTimes[4];                                                      // 0x7C
    unsigned int m_uDeathVolumeGuid;                                                  // 0x8C 999 for none
    // NOTE: Update reads the GUID again through this accessor, as the original does.
    unsigned int GetDeathVolumeGuid() const { return m_uDeathVolumeGuid; }

    static Asura_Hashed_List<Simp_ServerEntity_DamagerObject> s_xList;
};
// Layout checks
typedef char SimpServerDamagerFlagsOffset[(unsigned)&((Simp_ServerEntity_DamagerObject *)0)->m_uDamagerObjectFlags == 104 ? 1 : -1];
typedef char SimpServerDamagerDeathVolumeOffset[(unsigned)&((Simp_ServerEntity_DamagerObject *)0)->m_uDeathVolumeGuid == 140 ? 1 : -1];
typedef char SimpServerDamagerSize[sizeof(Simp_ServerEntity_DamagerObject) == 268 ? 1 : -1];

#endif
