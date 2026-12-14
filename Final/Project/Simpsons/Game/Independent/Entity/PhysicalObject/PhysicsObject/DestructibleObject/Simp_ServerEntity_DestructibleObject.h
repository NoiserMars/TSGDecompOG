#ifndef SIMP_SERVERENTITY_DESTRUCTIBLEOBJECT_H
#define SIMP_SERVERENTITY_DESTRUCTIBLEOBJECT_H
#include "Axon_PickupViews.h"
#include "Asura_StreamValueViews.h"

class Simp_Msg_Damage;
class Asura_Message;
class Asura_Chunk_Stream;

// Server-side destructible object. May hold pickups released on destruction; can explode on its next
// collision, burn, revive, or self-destruct a while after it's first moved.
// Marge's mob can be sent to build or destroy it. Members stand at its mob attractors; the object sends
// messages as the member count there changes. Every one kept in s_xList.
class Simp_ServerEntity_DestructibleObject : public Simp_ServerEntity_PhysicsObject {
public:
    // A place around the object where one mob member stands, and the member standing there.
    class Simp_MobAttractor {
    public:
        Simp_MobAttractor() {}
        Asura_Vector_3 m_xPosition;                             // 0x00
        Asura_Euler_3 m_xOrientation;                           // 0x0C
        unsigned int m_xOccupiedBy;                             // 0x18 the mob member's guid, 999 when free
        union {                                                 // 0x1C
            unsigned int m_uMobAttractorFlags;
            struct {
                unsigned int m_bHasArrived:1, m_bCower:1, m_uSpareMobAttractorFlags:30;
            };
        };
        unsigned int m_uUnused20;                                // 0x20
    };

    Simp_ServerEntity_DestructibleObject(unsigned int uGUID);
    virtual ~Simp_ServerEntity_DestructibleObject();
    virtual void Update();
    virtual void MakeDeadByMessage(const Simp_Msg_Damage *pxDamageMsgData);
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual void TakeDamageByMessage(const Simp_Msg_Damage *pxDamage);
    // A mob member takes, leaves or arrives at one of the object's mob attractors.
    bool AddMobMember(unsigned int uMobMemberGuid);
    bool RemoveMobMember(unsigned int uMobMemberGuid);
    bool UpdateMobMemberStatus(unsigned int uMobMemberGuid, bool bHasArrived);
    // The position and orientation of the attractor a mob member holds.
    Asura_Vector_3 *GetMyAttractorPosition(unsigned int uMobMemberGuid) const;
    Asura_Euler_3 *GetMyAttractorOrientation(unsigned int uMobMemberGuid) const;
    void RecallMobMembers();
    virtual void InitialiseFromChunkBuffer(const char *&pcChunkBfr);
    virtual void MakeClientUpdateMessage();
    static void CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr);
    virtual bool GetIsTargetable() const;
    bool IsMobTarget() const { return m_bIsMobTarget; }
    // Finds a destructible object by GUID.
    static Simp_ServerEntity_DestructibleObject *FindEntity(unsigned int guid) { return FindAttractorParent(s_xList, guid); }
    static Asura_Hashed_List<Simp_ServerEntity_DestructibleObject> s_xList;
    // Number of destructible objects counting down to destroying themselves.
    static unsigned int s_uNumSelfDestructTiming;

    unsigned int m_uNumPickups;                                 // 0x5C
    unsigned int *m_puPickups;                                  // 0x60
    union {                                                     // 0x64
        unsigned int m_uDestructibleFlags;
        struct {
            unsigned int m_bIsMobTarget:1, m_bSingleHitOnly:1, m_bIsTargetable:1, m_bDeprecated:1,
                m_bExplodeOnNextCollision:1, m_bRecallAllMobMembers:1, m_bIsOnFire:1, m_bShowHealthBar:1,
                m_bReviveOnDeath:1, m_bTargetIfHidden:1, m_bSelfDestructOnMoved:1,
                m_bDropPickupsInPlace:1, m_bDestroyedByDeathVolume:1,
                m_uDestructibleObjectSpareFlags:19;
        };
    };
    unsigned int m_uSoundEventOnHitHash;                        // 0x68
    unsigned int m_uSoundEventOnDestroyedHash;                  // 0x6C
    unsigned int m_uPFXEffectOnDestroyedHash;                   // 0x70
    unsigned int m_uPFXEffectOnDestroyedMarkerHash;             // 0x74
    float m_fExplosionRadius;                                   // 0x78
    float m_fExplosionDamage;                                   // 0x7C
    float m_fSelfDestructTimer;                                 // 0x80 below zero until it starts counting
    unsigned int m_uMobTargetType;                              // 0x84
    unsigned int m_uNumberOfMobAttractors;                      // 0x88
    unsigned int m_uNumberOfOccupiedMobAttractors;              // 0x8C mob members that have arrived
    unsigned int m_uNumberOfAssignedMobAttractors;      // 0x90 attractors that have a mob member
    unsigned int m_uLastSentNumberOfOccupiedMobAttractors;              // 0x94
    unsigned int m_uLastSentNumberOfAssignedMobAttractors;              // 0x98
    unsigned int m_uMinimumMobMembersRequired;                  // 0x9C
    Simp_MobAttractor *m_pxMobAttractor;                        // 0xA0
    Asura_Vector_3 m_xPreviousPosition;                         // 0xA4
    float m_fOnFireTimer;                                       // 0xB0
    float m_fOnFireDamage;                              // 0xB4 the damage a burn deals each second
};
// Layout checks
typedef char ServerDestructibleMobAttractorSize[
    sizeof(Simp_ServerEntity_DestructibleObject::Simp_MobAttractor) == 36 ? 1 : -1];
typedef char ServerDestructibleMobOffset[
    (unsigned)&((Simp_ServerEntity_DestructibleObject *)0)->m_uMinimumMobMembersRequired == 156 ? 1 : -1];
typedef char ServerDestructibleOnFireOffset[
    (unsigned)&((Simp_ServerEntity_DestructibleObject *)0)->m_fOnFireDamage == 180 ? 1 : -1];

#endif
