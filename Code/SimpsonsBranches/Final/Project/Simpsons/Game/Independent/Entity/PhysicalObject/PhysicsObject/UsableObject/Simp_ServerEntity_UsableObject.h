#ifndef SIMP_SERVERENTITY_USABLEOBJECT_H
#define SIMP_SERVERENTITY_USABLEOBJECT_H

// Usable object (anything an actor can use: pickups, interactive objects) and its client update message.
#include "Simp_ServerEntity_PhysicsObject.h"

class Simp_ServerEntity_UsableObject;

// Client update for a usable object: the physics object's update plus the auto-use flag.
class Simp_MsgData_UsableObject_ClientUpdate : public Simp_MsgData_PhysicsObject_ClientUpdate {
public:
    void FillUsable(const Simp_ServerEntity_UsableObject *pxUsableObj);
    bool m_bAutoUse;                                    // 0x50
};
typedef char SimpMsgDataUsableObjectSize[sizeof(Simp_MsgData_UsableObject_ClientUpdate) == 84 ? 1 : -1];

// Usable object: active flag, auto-use, priority, type, and a test for a user inside its use area. All in
// s_xList.
class Simp_ServerEntity_UsableObject : public Simp_ServerEntity_PhysicsObject {
public:
    static void CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr);
    union {
        unsigned int m_uUsableFlags;   // 0x5C
        struct { unsigned int m_bActive:1, m_bAutoUse:1,
                              m_bUpdateWhileInactive:1, m_uUsableObjectSpareFlags:29; };
    };
    unsigned int m_uPriority;   // 0x60
    int m_iUsableObjectType;   // 0x64
    // Uses the object, and checks whether an actor may use it (and which Simpson it needs).
    virtual void Use(Simp_ServerEntity_Actor *pxUser);
    virtual bool CanUse(const Simp_ServerEntity_Actor *pxUser, unsigned int *puSimpsonNeeded) const;
    // Use-area test, accessors, activation/trigger callbacks, ctor and overrides.
    virtual bool IsInUseArea(const Simp_ServerEntity_Actor *pxUser) const;
    virtual bool GetAutoUse() const { return m_bAutoUse; }
    virtual unsigned int GetPriority() const { return m_uPriority; }
    virtual int GetUsableObjectType() const { return m_iUsableObjectType; }
    virtual void OnActivation();
    virtual void OnDeactivation();
    virtual void OnTrigger();
    virtual void OnUnTrigger();
    Simp_ServerEntity_UsableObject(unsigned int uGuid);
    virtual ~Simp_ServerEntity_UsableObject();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual void InitialiseFromChunkBuffer(const char *&pcChunkBfr);
    virtual void MakeClientUpdateMessage();
    // Every usable object, and the two setters.
    static Asura_Hashed_List<Simp_ServerEntity_UsableObject> s_xList;
    void SetActive(bool bActive);
    void SetUpdateWhileInactive(bool bUpdateWhileInactive);
};
// Layout checks
#define SIMP_SERVER_USABLE_OFFSET(type, member, offset) \
    typedef char type##_##member##_pickup_offset[(unsigned)&((type *)0)->member == offset ? 1 : -1]
SIMP_SERVER_USABLE_OFFSET(Simp_ServerEntity_UsableObject, m_uUsableFlags, 92);
SIMP_SERVER_USABLE_OFFSET(Simp_ServerEntity_UsableObject, m_uPriority, 96);
SIMP_SERVER_USABLE_OFFSET(Simp_ServerEntity_UsableObject, m_iUsableObjectType, 100);
#undef SIMP_SERVER_USABLE_OFFSET

#endif
