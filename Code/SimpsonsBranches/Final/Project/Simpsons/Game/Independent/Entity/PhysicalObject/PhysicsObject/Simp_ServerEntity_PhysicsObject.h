#ifndef SIMP_SERVERENTITY_PHYSICSOBJECT_H
#define SIMP_SERVERENTITY_PHYSICSOBJECT_H

// Server physics object and its client update message. The physical object plus the alpha, the translucency
// and Hand of Buddha flags, and the Hand of Buddha snap state.
#include "Simp_ServerEntity_PhysicalObject.h"
#include "Simp_Player_Message.h"

class Simp_ServerEntity_PhysicsObject;

// Client update for the physics object: the physical object's update plus the alpha and two flags.
class Simp_MsgData_PhysicsObject_ClientUpdate : public Simp_Message_PhysicalObject_ClientUpdate {
public:
    inline void FillPhysics(const Simp_ServerEntity_PhysicsObject *pxPhysicsObj);   // defined after the server class
    float m_fAlpha;                                     // 0x48
    union {
        struct {
            unsigned int m_bDisableLinesIfTranslucent:1, m_bLOSTreatsAsActor:1;
        };
        unsigned int m_uSimpPhysicsObjectFlags;         // 0x4C
    };
};
typedef char SimpMsgDataPhysicsObjectSize[sizeof(Simp_MsgData_PhysicsObject_ClientUpdate) == 80 ? 1 : -1];

class Simp_ServerEntity_HandOfBuddha_SnapToPoint;
// Server physics object: physical object under physics, can be carried by Lisa's Hand of Buddha and snapped to
// a snap point. Every one kept in s_xList.
class Simp_ServerEntity_PhysicsObject : public Simp_ServerEntity_PhysicalObject,
                                       public virtual Asura_ServerEntity_PhysicsObject {
public:
    Simp_ServerEntity_PhysicsObject(unsigned int uGuid, bool bAllocateDynamicsBlock);
    static Simp_ServerEntity_PhysicsObject *Create();
    static void AddConsoleCommands();
    // The Hand of Buddha snapped, dropped or picked up the object.
    void OnHoBPermanentSnap();
    void OnHoBTemporarySnap();
    void OnHoBTemporaryUnsnap();
    void OnHoBPickedUp(unsigned int uHandAttachedTo);
    void OnHoBDropped();
    // How fast a released object moves to its snap point.
    static float s_fHoBSnapSpeed;
    static Asura_Hashed_List<Simp_ServerEntity_PhysicsObject> s_xList;
    static Asura_Hashed_List<Simp_ServerEntity_PhysicsObject> *GetList() { return &s_xList; }
    bool HasBeenPickedUpByHandOfBuddha() const { return m_bHasBeenPickedUpByHandOfBuddha; }
    // Looks up a physics object by its guid.
    static Simp_ServerEntity_PhysicsObject *FindEntity(unsigned int guid) { return FindAttractorParent(s_xList, guid); }
    static void CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr);
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual void InitialiseFromChunkBuffer(const char *&pcChunkBfr);
    virtual void MakeDeadByMessage(const Simp_Msg_Damage *pxDamage);
    virtual void Update();
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual bool IsFilledFromChunkBuffer() const;
    virtual int GetChunkBufferSize();
    virtual void FillInChunkBuffer(char *&);
    virtual ~Simp_ServerEntity_PhysicsObject();
    virtual void MakeClientUpdateMessage();
    virtual Asura_Vector_3 *GetPosition() const;
    virtual void PostLoadInitialise();
    // The second virtual-base pointer at 0x24 is compiler-generated.
    float m_fAlpha;   // 0x28 the alpha sent to the client
    union {
        unsigned int m_uAllSimpPhysicsObjectFlags;   // 0x2C
        struct {
            unsigned int m_bDisableLinesIfTranslucent:1,
                m_bCheckingForHoBSnapPoints:1, m_bHasBeenPickedUpByHandOfBuddha:1,
                m_bIsSnappedToHoBSnapPoint:1, m_bCheckingForPuddleSplash:1, m_bDontCollideWithGroup1:1,
                m_bLOSTreatsAsActor:1, m_bActorsDontPushMe:1,
                m_uUnusedSimpPhysicsObjectFlags:24;
        };
    };
    unsigned int m_uHandAttachedTo;   // 0x30 the hand carrying this object
    Simp_ServerEntity_HandOfBuddha_SnapToPoint *m_pxNearestSnapPoint;   // 0x34 the nearest Hand of Buddha snap point
    Asura_Vector_3 m_xSnapDisplacement;   // 0x38
    float m_fHoBSnapStartTime, m_fHoBSnapDistance;   // 0x44 / 0x48
    Asura_Quat m_xHoBSnapRotation;   // 0x4C
};
// Layout checks
#define SIMP_SERVER_PHYSICS_OFFSET(type, member, offset) \
    typedef char type##_##member##_pickup_offset[(unsigned)&((type *)0)->member == offset ? 1 : -1]
SIMP_SERVER_PHYSICS_OFFSET(Asura_ServerEntity_PhysicsObject, m_bClientUpdated, 8);
SIMP_SERVER_PHYSICS_OFFSET(Simp_ServerEntity_PhysicsObject, m_fAlpha, 40);
SIMP_SERVER_PHYSICS_OFFSET(Simp_ServerEntity_PhysicsObject, m_uAllSimpPhysicsObjectFlags, 44);
SIMP_SERVER_PHYSICS_OFFSET(Simp_ServerEntity_PhysicsObject, m_uHandAttachedTo, 48);
SIMP_SERVER_PHYSICS_OFFSET(Simp_ServerEntity_PhysicsObject, m_pxNearestSnapPoint, 52);
SIMP_SERVER_PHYSICS_OFFSET(Simp_ServerEntity_PhysicsObject, m_xSnapDisplacement, 56);
SIMP_SERVER_PHYSICS_OFFSET(Simp_ServerEntity_PhysicsObject, m_fHoBSnapStartTime, 68);
SIMP_SERVER_PHYSICS_OFFSET(Simp_ServerEntity_PhysicsObject, m_fHoBSnapDistance, 72);
SIMP_SERVER_PHYSICS_OFFSET(Simp_ServerEntity_PhysicsObject, m_xHoBSnapRotation, 76);
#undef SIMP_SERVER_PHYSICS_OFFSET

// Fills the physical object's part, then the alpha and the two flags.
inline void Simp_MsgData_PhysicsObject_ClientUpdate::FillPhysics(const Simp_ServerEntity_PhysicsObject *pxPhysicsObj)
{
    FillIn_PhysicalObject(pxPhysicsObj);
    m_fAlpha = pxPhysicsObj->m_fAlpha;
    m_bDisableLinesIfTranslucent = pxPhysicsObj->m_bDisableLinesIfTranslucent;
    m_bLOSTreatsAsActor = pxPhysicsObj->m_bLOSTreatsAsActor;
}

#endif
