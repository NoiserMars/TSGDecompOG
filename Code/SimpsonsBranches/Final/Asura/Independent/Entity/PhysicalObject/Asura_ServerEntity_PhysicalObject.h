#ifndef ASURA_SERVERENTITY_PHYSICALOBJECT_H
#define ASURA_SERVERENTITY_PHYSICALOBJECT_H

// Server physical object, shared declarations for the attractor code, physical-object messages.

#include "Asura_Entity_Renderable.h"
#include "Asura_ClientEntity_PhysicalObject.h"
#include "Asura_Physics_Object.h"
#include "Asura_Collision_Object.h"

#include "Asura_Entity_Server.h"
typedef char AttractorEntityBaseSize[sizeof(Asura_Entity) == 12 ? 1 : -1];
inline Asura_Classified_List<Asura_Entity_Renderable> *Asura_Entity_Renderable::GetRenderableList()
{
    return &s_xRenderableList;
}
class Asura_Euler_3;
// NOTE: Min and Max are file-local helpers in each file that uses them; they aren't class members.
namespace Asura_Maths {
    static float Min(float, float);
    static float Max(float, float);
    extern Asura_Euler_3 ZeroEuler3;
    extern Asura_Vector_3 ZeroVector3;
    extern Asura_Matrix_3x3 IdentityMatrix3x3;
}
class Asura_AI_NavConnection_Index;
class Asura_LOS_InputData;
class Asura_LOS_OutputData;
class Asura_Bounding_Box;
//-----------------------------------------------------------------------------
// Purpose: Physical object, server half.
//-----------------------------------------------------------------------------
// Model with skin, anim and health; optional dynamic physics object; parent it can attach to; waypoint links it
// blocks.
class Asura_ServerEntity_PhysicalObject : public virtual Asura_Entity_Server {
public:
    // Chunk data, version 16.
    class ChunkData {
    public:
        Asura_Vector_3 m_xPosition;                         // 0x00
        Asura_Quat m_xOrientation;                          // 0x0C
        float m_fHealth;                                    // 0x1C
        unsigned int m_uFileID;                             // 0x20
        unsigned int m_uSkinID;                             // 0x24
        unsigned int m_uAnimID;                             // 0x28
        unsigned int m_uAnimFileID;                         // 0x2C
        int m_iAnimFlags;                                   // 0x30
        int m_iBBIndex;                                     // 0x34
        union {
            unsigned int m_uFlags;                          // 0x38
            struct {
                unsigned int m_bIsDestructible : 1;
                unsigned int m_bBlockedLinks : 1;
                unsigned int Unused : 30;
            };
        };
        unsigned int m_uPhysicalObjectFlags;                // 0x3C
        float m_fAnimTimer;                                 // 0x40
        short m_sTextureAnimationSpeed;                     // 0x44
        unsigned char m_ucTextureAnimationSequence;         // 0x46
        unsigned char m_ucNumLinksToBlock;                  // 0x47
        float m_fAnimEndTime;                               // 0x48
    };
    // Version 13 chunk data; no anim end time.
    class ChunkDataV13 {
    public:
        Asura_Vector_3 m_xPosition;                         // 0x00
        Asura_Quat m_xOrientation;                          // 0x0C
        float m_fHealth;                                    // 0x1C
        unsigned int m_uFileID;                             // 0x20
        unsigned int m_uSkinID;                             // 0x24
        unsigned int m_uAnimID;                             // 0x28
        unsigned int m_uAnimFileID;                         // 0x2C
        int m_iAnimFlags;                                   // 0x30
        int m_iBBIndex;                                     // 0x34
        union {
            unsigned int m_uFlags;                          // 0x38
            struct {
                unsigned int m_bIsDestructible : 1;
                unsigned int Unused : 31;
            };
        };
        unsigned int m_uPhysicalObjectFlags;                // 0x3C
        float m_fAnimTimer;                                 // 0x40
        short m_sTextureAnimationSpeed;                     // 0x44
        unsigned char m_ucTextureAnimationSequence;         // 0x46
        unsigned char m_ucNumLinksToBlock;                  // 0x47
    };
    // Version 12: no blocked links.
    class ChunkDataV12 {
    public:
        Asura_Vector_3 m_xPosition;                         // 0x00
        Asura_Quat m_xOrientation;                          // 0x0C
        float m_fHealth;                                    // 0x1C
        unsigned int m_uFileID;                             // 0x20
        unsigned int m_uSkinID;                             // 0x24
        unsigned int m_uAnimID;                             // 0x28
        unsigned int m_uAnimFileID;                         // 0x2C
        int m_iAnimFlags;                                   // 0x30
        int m_iBBIndex;                                     // 0x34
        union {
            unsigned int m_iFlags;                          // 0x38
            struct {
                unsigned int m_bIsDestructible : 1;
                unsigned int Unused : 31;
            };
        };
        unsigned int m_uPhysicalObjectFlags;                // 0x3C
        float m_fAnimTimer;                                 // 0x40
        short m_sTextureAnimationSpeed;                     // 0x44
        unsigned char m_ucTextureAnimationSequence;         // 0x46
    };
    // Version 11; also kept a skybox position.
    class ChunkDataV11 {
    public:
        Asura_Vector_3 m_xPosition;                         // 0x00
        Asura_Quat m_xOrientation;                          // 0x0C
        float m_fHealth;                                    // 0x1C
        unsigned int m_uFileID;                             // 0x20
        unsigned int m_uSkinID;                             // 0x24
        unsigned int m_uAnimID;                             // 0x28
        unsigned int m_uAnimFileID;                         // 0x2C
        int m_iAnimFlags;                                   // 0x30
        int m_iBBIndex;                                     // 0x34
        union {
            unsigned int m_iFlags;                          // 0x38
            struct {
                unsigned int m_bIsDestructible : 1;
                unsigned int Unused : 31;
            };
        };
        unsigned int m_uPhysicalObjectFlags;                // 0x3C
        float m_fAnimTimer;                                 // 0x40
        short m_sTextureAnimationSpeed;                     // 0x44
        unsigned char m_ucTextureAnimationSequence;         // 0x46
        Asura_Vector_3 m_xSkyboxPosition;                   // 0x48
    };
    // Versions 9 and 10.
    class ChunkDataV10 {
    public:
        Asura_Vector_3 m_xPosition;                         // 0x00
        Asura_Quat m_xOrientation;                          // 0x0C
        float m_fHealth;                                    // 0x1C
        unsigned int m_uFileID;                             // 0x20
        unsigned int m_uSkinID;                             // 0x24
        unsigned int m_uAnimID;                             // 0x28
        unsigned int m_uAnimFileID;                         // 0x2C
        int m_iAnimFlags;                                   // 0x30
        int m_iBBIndex;                                     // 0x34
        union {
            unsigned int m_iFlags;                          // 0x38
            struct {
                unsigned int m_bIsDestructible : 1;
                unsigned int Unused : 31;
            };
        };
        unsigned int m_uPhysicalObjectFlags;                // 0x3C
        float m_fAnimTimer;                                 // 0x40
        short m_sTextureAnimationSpeed;                     // 0x44
        unsigned char m_ucTextureAnimationSequence;         // 0x46
    };
protected:
    // Server physics objects pass -1 for the bounding-box index.
    Asura_ServerEntity_PhysicalObject(int iBBIndex);
    virtual ~Asura_ServerEntity_PhysicalObject();
public:
    virtual bool CalculateWaypointLinkBlocks(bool bForceUpdate);
    virtual void UpdateWaypointLinkBlocks(bool bForceRemoval);
    // Dynamic object's pos and orientation; shared zero / identity if there isn't one.
    virtual Asura_Vector_3 *GetPosition() const;
    virtual Asura_Matrix_3x3 *GetOrientation() const;
    virtual Asura_Vector_3 *GetImpulse() const;
    virtual void SetLinImpulse(const Asura_Vector_3 &xImpulse);
    virtual Asura_Vector_3 *GetVelocity() const;
    virtual void SetLinVelocity(const Asura_Vector_3 &xVelocity);
    virtual void SetPosition(const Asura_Vector_3 &xPosition);
    virtual void SetOrientation(const Asura_Matrix_3x3 &xOrientation);
    virtual void TeleportTo(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xOrientation, bool bInformClients);
    virtual void Update();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual bool CanBeSavedToChunk() const;
    virtual int GetChunkBufferSize();
    virtual void FillInChunkBuffer(char *&pcChunkBuffer);
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual void MakeDead();
    virtual bool LOSTest(const Asura_LOS_InputData *pxInputData, Asura_LOS_OutputData *pxOutputData) const;
    virtual void ForceUpdateMessage();
protected:
    virtual void InitialiseFromChunkBuffer(const char *&pcChunkBuffer);
    virtual void HandleHideForCutscene(bool bHide);
public:
    Asura_Physics_Object *m_pxDynamicObject; // 0x08
    // 0x0C..0x4F; the offsets are checked below.
    unsigned int m_uPhysicalObjectFlags, m_uFileID, m_uSkinID, m_uAnimID, m_uAnimFileID;
    int m_iAnimFlags;
    float m_fAnimTimer, m_fAnimEndTime, m_fHealth;
    int m_iBBIndex;
    unsigned int m_uParentGuid, m_uParentMarkerHashID;
    ASURA_PHYSICS_OBJECT_TYPE m_ePhysicsTypeBeforeAttach;
    short m_sTextureAnimationSpeed;
    unsigned char m_ucTextureAnimationSequence;
    // 0x44 flags; Asura_ServerEntity_DestructibleLight sets m_bIsDestructible.
    union {
        unsigned int m_uFlags;
        struct {
            unsigned int m_bIsDestructible : 1;
            unsigned int m_bBlockedLinks : 1;
            unsigned int A_SE_PO_Unused : 30;
        };
    };
    unsigned char m_ucNumLinksToBlock;
    Asura_AI_NavConnection_Index *m_pxLinksToBlock;
    static Asura_Hashed_List<Asura_ServerEntity_PhysicalObject> s_xList;
    // Dead once the health reaches zero.
    bool IsDead() const { return m_fHealth <= 0.0f; }
    bool IsDestructible() const { return m_bIsDestructible; }
    // Damageable = destructible, alive, not destroyed.
    bool IsDamageable() const { return IsDestructible() && !IsDead() && !IsDestroyed(); }
    float GetHealth() const { return m_fHealth; }
    // Line-of-sight tests skip it?
    bool IsIgnoreForLOS() const { return (m_uPhysicalObjectFlags & 0x1000) != 0; }
    // True if the physics object is ignored or missing.
    bool IsPhysicsObjectIgnored() const { return m_pxDynamicObject == 0 ? true : m_pxDynamicObject->IsIgnore(); }
    void SetBlockWaypointExpansionFlag(bool bBlock);
    void SetBlockWaypointLinksFlag(bool bBlock);
    // Physics object handle, or -1 if none.
    int GetPhysicsObjectHandle() const
    {
        if (m_pxDynamicObject == 0)
        {
            return -1;
        }
        else
        {
            return m_pxDynamicObject->GetHandle();
        }
    }
    void BlockLinks(bool bBlock);
    static void InitialiseWaypointLinkBlockCalculations(unsigned int uMaxWaypointsToInclude);
    static void ShutdownWaypointLinkBlockCalculations();
    static unsigned short s_usNumWaypoints;
    static unsigned short *s_pusWaypoints;
    static unsigned char s_ucNumLinksToBlock;
    static Asura_AI_NavConnection_Index *s_pxLinksToBlock;
    static unsigned int s_uNumWaypointsToInclude;
    void SetAttachedWithPhysicsFlag(bool bAttachedWithPhysics);
    bool LinkToParent(const unsigned int uParentGuid, const unsigned int uMarkerHash, const bool bWithPhysics);
    bool LinkToParent(const unsigned int uParentGuid, const Asura_Vector_3 &xPosition, const Asura_Quat &xOrientation,
                      const unsigned int uBoneID);
    bool LinkToParent(const unsigned int uParentGuid, const unsigned int uMarkerHash, const unsigned int uBoneID,
                      const Asura_Vector_3 &xPosition);
    void HideForCutscene(bool bHide);
    void SetBBIndex(int iBBIndex);
    // Collects waypoints inside the bounding box; the waypoint test calls back per waypoint.
    static bool WaypointCallback(unsigned short usWaypointIndex);
    void TestForBlockedLinks();
    // Changes the animation and tells the clients.
    void ChangeAnim(unsigned int uAnimID, unsigned int uAnimFileID, int iAnimFlags, float fTweenDuration, float fStartTime,
                    float fEndTime);
    void SendOnDestructionMessages();
    void SetHealth(float fHealth);
    void SetNoCollisionsFlag(bool bNoCollisions);
    unsigned int GetPhysicalObjectFlags() const { return m_uPhysicalObjectFlags; }
    bool HasNoCollisionsFlag() const { return (m_uPhysicalObjectFlags & 4) != 0; }
    bool HasBlockWaypointLinksFlag() const { return (m_uPhysicalObjectFlags & 0x200) != 0; }
    bool HasBlockedLinks() const { return m_ucNumLinksToBlock != 0; }
    unsigned int GetParentGuid() const { return m_uParentGuid; }
    // The object's bounding box.
    const Asura_Collision_Object *GetCollisionObject() const
    {
        return m_pxDynamicObject ? m_pxDynamicObject->GetCollisionObject() : 0;
    }
    Asura_Bounding_Box *GetBB() const
    {
        const Asura_Collision_Object *pxCollisionObject = GetCollisionObject();
        return pxCollisionObject ? const_cast<Asura_Bounding_Box *>(&pxCollisionObject->GetBoundingBox()) : 0;
    }
    void SetPhysicalObjectFlags(unsigned int uFlags);
    // SetSkinAndAnimID: set skin + anim, set physical-object flag 0x400 while a skin is present, rebuild the collision
    // object.
    unsigned int GetSkinID() const { return m_uSkinID; }
    // Shape file; 0 while a skin is used instead.
    unsigned int GetShapeFileID() const { return m_uSkinID == 0 ? m_uFileID : 0; }
    void SetSkinAndAnimID(unsigned int uSkinID, unsigned int uAnimID)
    {
        m_uSkinID = uSkinID;
        m_uAnimID = uAnimID;
        UpdateSkinPhysicalObjectFlag();
        ResetCollisionObject();
    }
protected:
    void UpdateSkinPhysicalObjectFlag()
    {
        if (m_uSkinID)
            m_uPhysicalObjectFlags |= 0x400;
        else
            m_uPhysicalObjectFlags &= ~0x400;
    }
    void ResetCollisionObject();
    void InitialisePosition(const Asura_Vector_3 &xInitialPosition);
public:
    // Physics params. Without a dynamic object the setters do nothing and the getters return defaults: 1.0 gravity
    // scale, elasticity and inverse mass; 0.2 friction; 0.001 drag; 0.01 angular drag.
    Asura_Physics_Object::COLLISION_PROXY GetCollisionProxy() const
    { return !m_pxDynamicObject ? Asura_Physics_Object::COLLISION_PROXY_OBB : m_pxDynamicObject->GetCollisionProxy(); }
    void SetCollisionProxy(const Asura_Physics_Object::COLLISION_PROXY eProxy)
    { if (m_pxDynamicObject) m_pxDynamicObject->SetCollisionProxy(eProxy); }
    float GetGravityScale() const { return !m_pxDynamicObject ? 1.0f : m_pxDynamicObject->GetGravityScale(); }
    void SetGravityScale(const float fScale) { if (m_pxDynamicObject) m_pxDynamicObject->SetGravityScale(fScale); }
    float GetElasticity() const { return !m_pxDynamicObject ? 1.0f : m_pxDynamicObject->GetElasticity(); }
    void SetElasticity(const float fElasticity) { if (m_pxDynamicObject) m_pxDynamicObject->SetElasticity(fElasticity); }
    float GetFriction() const { return !m_pxDynamicObject ? 0.2f : m_pxDynamicObject->GetFriction(); }
    void SetFriction(const float fFriction) { if (m_pxDynamicObject) m_pxDynamicObject->SetFriction(fFriction); }
    float GetDrag() const { return !m_pxDynamicObject ? 0.001f : m_pxDynamicObject->GetDrag(); }
    void SetDrag(const float fDrag) { if (m_pxDynamicObject) m_pxDynamicObject->SetDrag(fDrag); }
    float GetAngularDrag() const { return !m_pxDynamicObject ? 0.01f : m_pxDynamicObject->GetAngularDrag(); }
    void SetAngularDrag(const float fDrag) { if (m_pxDynamicObject) m_pxDynamicObject->SetAngularDrag(fDrag); }
    float GetInvMass(bool bFlag) const { return !m_pxDynamicObject ? 1.0f : m_pxDynamicObject->GetInvMass(bFlag); }
    void SetInvMass(const float fInvMass) { if (m_pxDynamicObject) m_pxDynamicObject->SetInvMass(fInvMass); }
    static Asura_ServerEntity_PhysicalObject *FindEntity(unsigned int guid);
    // Detaches the object from its parent.
    bool UnlinkFromParent();
};
// Layout checks
#define ASURA_PHYSICAL_OFFSET(member, offset) \
    typedef char AsuraPhysical_##member##_offset[(unsigned)&((Asura_ServerEntity_PhysicalObject *)0)->member == offset ? 1 : -1]
ASURA_PHYSICAL_OFFSET(m_pxDynamicObject, 8);
ASURA_PHYSICAL_OFFSET(m_uPhysicalObjectFlags, 12);
ASURA_PHYSICAL_OFFSET(m_uFileID, 16);
ASURA_PHYSICAL_OFFSET(m_uSkinID, 20);
ASURA_PHYSICAL_OFFSET(m_uAnimID, 24);
ASURA_PHYSICAL_OFFSET(m_uAnimFileID, 28);
ASURA_PHYSICAL_OFFSET(m_iAnimFlags, 32);
ASURA_PHYSICAL_OFFSET(m_fAnimTimer, 36);
ASURA_PHYSICAL_OFFSET(m_fAnimEndTime, 40);
ASURA_PHYSICAL_OFFSET(m_fHealth, 44);
ASURA_PHYSICAL_OFFSET(m_iBBIndex, 48);
ASURA_PHYSICAL_OFFSET(m_uParentGuid, 52);
ASURA_PHYSICAL_OFFSET(m_uParentMarkerHashID, 56);
ASURA_PHYSICAL_OFFSET(m_ePhysicsTypeBeforeAttach, 60);
ASURA_PHYSICAL_OFFSET(m_sTextureAnimationSpeed, 64);
ASURA_PHYSICAL_OFFSET(m_ucTextureAnimationSequence, 66);
ASURA_PHYSICAL_OFFSET(m_uFlags, 68);
ASURA_PHYSICAL_OFFSET(m_ucNumLinksToBlock, 72);
ASURA_PHYSICAL_OFFSET(m_pxLinksToBlock, 76);
#undef ASURA_PHYSICAL_OFFSET
inline Asura_Vector_3 *Asura_ServerEntity_PhysicalObject::GetPosition() const
{
    if (m_pxDynamicObject) return m_pxDynamicObject->GetPosition();
    return &Asura_Maths::ZeroVector3;
}
inline Asura_Matrix_3x3 *Asura_ServerEntity_PhysicalObject::GetOrientation() const
{
    if (m_pxDynamicObject) return m_pxDynamicObject->GetOrientation();
    return &Asura_Maths::IdentityMatrix3x3;
}
#include "Asura_Network.h"

inline Asura_ServerEntity_PhysicalObject *Asura_ServerEntity_PhysicalObject::FindEntity(unsigned int guid)
{
    return FindAttractorParent(s_xList, guid);
}

inline Asura_Vector_3 RotateAttractorVector(const Asura_Vector_3 &v, const Asura_Matrix_3x3 &m)
{
    Asura_Vector_3 result;
    result.x = m.Element[0][0] * v.x + m.Element[0][1] * v.y + m.Element[0][2] * v.z;
    result.y = m.Element[1][0] * v.x + m.Element[1][1] * v.y + m.Element[1][2] * v.z;
    result.z = m.Element[2][0] * v.x + m.Element[2][1] * v.y + m.Element[2][2] * v.z;
    return result;
}
// Anim change for a physical object: anim, flags, tween time, start / end times.
class Asura_Message_PhysicalObject_ChangeAnimation {
public:
    // Defaults: no anim, flags 2, 0.2 s tween, whole anim.
    void Initialise()
    {
        m_uAnimID = 0;
        m_uAnimFileID = 0;
        m_iFlags = 2;
        m_fTweenDuration = 0.2f;
        m_fStartTime = 0.0f;
        m_fEndTime = 1.0f;
    }
    unsigned int m_uAnimID;                             // 0x00
    unsigned int m_uAnimFileID;                         // 0x04
    int m_iFlags;                                       // 0x08
    float m_fTweenDuration;                             // 0x0C
    float m_fStartTime;                                 // 0x10
    float m_fEndTime;                                   // 0x14
};
// Links a physical object to a marker on a parent entity.
class Asura_Message_PhysicalObject_LinkToParent {
public:
    void SetParentGuid(const unsigned int uParentGuid) { m_uParentGuid = uParentGuid; }
    unsigned int GetParentGuid() const { return m_uParentGuid; }
    void SetMarkerHash(const unsigned int uMarkerHash) { m_uMarkerHash = uMarkerHash; }
    unsigned int GetMarkerHash() const { return m_uMarkerHash; }
private:
    unsigned int m_uParentGuid;                         // 0x00
    unsigned int m_uMarkerHash;                         // 0x04
};
// Same, to a parent's bone, at a pos / orientation relative to the bone.
class Asura_Message_PhysicalObject_LinkToParentBoneRelative {
public:
    void SetParentGuid(const unsigned int uParentGuid) { m_uParentGuid = uParentGuid; }
    unsigned int GetParentGuid() const { return m_uParentGuid; }
    void SetBoneID(const unsigned int uBoneID) { m_uBoneID = uBoneID; }
    unsigned int GetBoneID() const { return m_uBoneID; }
    void SetPosition(const Asura_Vector_3 &xPosition) { m_xPosition = xPosition; }
    const Asura_Vector_3 &GetPosition() const { return m_xPosition; }
    void SetOrientation(const Asura_Quat &xOrientation) { m_xOrientation = xOrientation; }
    const Asura_Quat &GetOrientation() const { return m_xOrientation; }
private:
    unsigned int m_uParentGuid;                         // 0x00
    unsigned int m_uBoneID;                             // 0x04
    Asura_Vector_3 m_xPosition;                         // 0x08
    Asura_Quat m_xOrientation;                          // 0x14
};
// Sticks a physical object to a parent's marker or bone at a position.
class Asura_Message_PhysicalObject_LinkToParentSticky {
public:
    void SetParentGuid(const unsigned int uParentGuid) { m_uParentGuid = uParentGuid; }
    unsigned int GetParentGuid() const { return m_uParentGuid; }
    void SetMarkerHash(const unsigned int uMarkerHash) { m_uMarkerHash = uMarkerHash; }
    unsigned int GetMarkerHash() const { return m_uMarkerHash; }
    void SetBoneID(const unsigned int uBoneID) { m_uBoneID = uBoneID; }
    unsigned int GetBoneID() const { return m_uBoneID; }
    void SetPosition(const Asura_Vector_3 &xPosition) { m_xPosition = xPosition; }
    const Asura_Vector_3 &GetPosition() const { return m_xPosition; }
private:
    unsigned int m_uParentGuid;                         // 0x00
    unsigned int m_uMarkerHash;                         // 0x04
    unsigned int m_uBoneID;                             // 0x08
    Asura_Vector_3 m_xPosition;                         // 0x0C
};

typedef char AsuraMessagePhysicalObjectChangeAnimationSize[sizeof(Asura_Message_PhysicalObject_ChangeAnimation) == 24 ? 1 : -1];
typedef char AsuraMessagePhysicalObjectLinkToParentSize[sizeof(Asura_Message_PhysicalObject_LinkToParent) == 8 ? 1 : -1];
typedef char AsuraMessagePhysicalObjectLinkToParentBoneRelativeSize[
    sizeof(Asura_Message_PhysicalObject_LinkToParentBoneRelative) == 36 ? 1 : -1];
typedef char AsuraMessagePhysicalObjectLinkToParentStickySize[sizeof(Asura_Message_PhysicalObject_LinkToParentSticky) == 24 ? 1 : -1];

#endif
