#ifndef SIMP_SERVERENTITY_PHYSICALOBJECT_H
#define SIMP_SERVERENTITY_PHYSICALOBJECT_H

// Server physical object: the engine physical object (a virtual base) plus the game's flags, resistance,
// health, pending parent and impact sound. Only the class's own part is laid out.
#include "Asura_Attractor_EntityViews.h"
#include "Asura_ServerEntity_PhysicsObject.h"
class Simp_Msg_Damage;
class Simp_ServerEntity_Actor;
//-----------------------------------------------------------------------------
// Purpose: Base of every TSG server object with a physical presence. Adds damage, waypoint link blocking,
// impulses, targeting and the impact sound to the engine physical object. Every one kept in s_xList.
//-----------------------------------------------------------------------------
class Simp_ServerEntity_PhysicalObject : public virtual Asura_ServerEntity_PhysicalObject {
public:
    // NOTE: ctor is declared out of line since the virtual base has no default ctor.
    Simp_ServerEntity_PhysicalObject();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual void InitialiseFromChunkBuffer(const char *&pcChunkBfr);
    virtual void MakeDead();
    virtual void MakeDeadByMessage(const Simp_Msg_Damage *);
    virtual void TakeDamageByMessage(const Simp_Msg_Damage *pxMessage);
    virtual void Update();
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual void UpdateWaypointLinkBlocks(bool bForceRemoval);
    virtual bool CalculateWaypointLinkBlocks(bool bForceUpdate);
    virtual bool IsFilledFromChunkBuffer() const;
    virtual int GetChunkBufferSize();
    virtual void FillInChunkBuffer(char *&);
    virtual void ApplyImpulse(const Asura_Vector_3 &xImpulse);
    virtual void WakePhysicsObject();
    virtual void GetTargetPoint(Asura_Vector_3 &xPoint) const;
    virtual Asura_Vector_3 GetVTPosition() const;
    void SetHUDHealth(float fHealth);
    // Starting health.
    float GetInitialHealth() const { return m_fInitialHealth; }
    // Hand of Buddha console variables: the smash impulse and the impact sound's repeat delay.
    static float s_fHoBFlickImpulseStrength;
    static float s_fSoundHoBImpactRepeatDelay;
    virtual bool GetIsTargetable() const { return true; }
    virtual ~Simp_ServerEntity_PhysicalObject();
    virtual void MakeClientUpdateMessage();
    virtual bool CanKnockBack(const Simp_Msg_Damage *) const;
    static void AddConsoleCommands();
    // Plays a sound event on every client, at a position when one is given.
    void PlaySoundEventOnClients(unsigned int uHashID, const Asura_Vector_3 *pxPosition = 0) const;
    // Plays an effect on every client, at a position and direction when they are given.
    void PlayPFXOnClients(unsigned int uHashID, unsigned int uMarkerHashID, bool bAttach,
                          const Asura_Vector_3 *pxPosition, const Asura_Vector_3 *pxDirection) const;
    void SetSoundEventImpactEnabled(bool bEnabled) { m_bSoundEventImpactEnabled = bEnabled; }
    // Marks the object special for collisions, so its physics object ignores the special polygons (flag 0x8000).
    void SetIsSpecialObjectForCollisions(bool bSpecial)
    {
        m_bIsSpecialObjectForCollisions = bSpecial;
        if (m_pxDynamicObject)
        {
            unsigned short usFlags = m_pxDynamicObject->GetFlagsOfPolysToIgnore();
            if (m_bIsSpecialObjectForCollisions)
                usFlags |= 0x8000;
            else
                usFlags &= ~0x8000;
            m_pxDynamicObject->SetFlagsOfPolysToIgnore(usFlags);
        }
    }
    void SetCanBePickedUpByHandOfBuddha(bool bCanBePickedUp) { m_bCanBePickedUpByHandOfBuddha = bCanBePickedUp; }
    bool CanBePickedUpByHandOfBuddha() const { return m_bCanBePickedUpByHandOfBuddha; }
    // Every server physical object, and the lookup by guid.
    static Asura_Hashed_List<Simp_ServerEntity_PhysicalObject> s_xList;
    static Simp_ServerEntity_PhysicalObject *FindEntity(unsigned int guid) { return FindAttractorParent(s_xList, guid); }
    // The virtual base's physics object.
    Asura_Physics_Object *GetPhysicsObject() const { return m_pxDynamicObject; }
    union {
        unsigned int m_uAllSimpPhysicalObjectFlags;   // 0x08
        struct {
            unsigned int m_bResetNoCollFlagOnUnhide:1, m_bCanBePickedUpByHandOfBuddha:1,
                m_bExplodesWhenDroppedByHoB_DEPRECATED:1, m_bIsSpecialObjectForCollisions:1,
                m_bImpactSoundReady:1, m_bSoundEventImpactEnabled:1,
                m_uUnusedSimpPhysicalObjectFlags:26;
        };
    };
    unsigned int m_uResistance;   // 0x0C
    float m_fInitialHealth;   // 0x10
    // The parent (and its marker) to attach to once it exists.
    unsigned int m_uPendingParentGuid, m_uPendingParentMarkerHashID;   // 0x14 / 0x18
    unsigned int m_uSoundEventImpactHashID;   // 0x1C the sound event played on impact
    float m_fLastImpactSoundTime;   // 0x20 when the impact sound last played
};
typedef char SimpServerPhysicalObjectSoundTimeOffset[(unsigned)&((Simp_ServerEntity_PhysicalObject *)0)->m_fLastImpactSoundTime == 32 ? 1 : -1];

// Layout checks
#define SIMP_SERVER_PHYSICAL_OFFSET(type, member, offset) \
    typedef char type##_##member##_pickup_offset[(unsigned)&((type *)0)->member == offset ? 1 : -1]
SIMP_SERVER_PHYSICAL_OFFSET(Simp_ServerEntity_PhysicalObject, m_uAllSimpPhysicalObjectFlags, 8);
SIMP_SERVER_PHYSICAL_OFFSET(Simp_ServerEntity_PhysicalObject, m_uResistance, 12);
SIMP_SERVER_PHYSICAL_OFFSET(Simp_ServerEntity_PhysicalObject, m_fInitialHealth, 16);
SIMP_SERVER_PHYSICAL_OFFSET(Simp_ServerEntity_PhysicalObject, m_uPendingParentGuid, 20);
SIMP_SERVER_PHYSICAL_OFFSET(Simp_ServerEntity_PhysicalObject, m_uPendingParentMarkerHashID, 24);
SIMP_SERVER_PHYSICAL_OFFSET(Simp_ServerEntity_PhysicalObject, m_uSoundEventImpactHashID, 28);
SIMP_SERVER_PHYSICAL_OFFSET(Simp_ServerEntity_PhysicalObject, m_fLastImpactSoundTime, 32);
#undef SIMP_SERVER_PHYSICAL_OFFSET

#endif
