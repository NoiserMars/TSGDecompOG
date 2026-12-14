#ifndef ASURA_SERVERENTITY_PHYSICSOBJECT_H
#define ASURA_SERVERENTITY_PHYSICSOBJECT_H

// Physics object + its client update message.
#include "Simp_Player_Message.h"
#include "Asura_Attractor_EntityViews.h"
#include "Asura_HashedList.h"

class Asura_Message;
class Asura_Chunk_Stream;

class Asura_ServerEntity_PhysicsObject;
// Client update: the physical object's update, filled from the physics object.
class Asura_MsgData_PhysicsObject_ClientUpdate : public Asura_Message_PhysicalObject_ClientUpdate {
public:
    inline void FillPhysics(const Asura_ServerEntity_PhysicsObject *pxPhysicsObject);
};
typedef char AsuraMsgDataPhysicsObjectSize[sizeof(Asura_MsgData_PhysicsObject_ClientUpdate) == 68 ? 1 : -1];

// Physics-driven physical object; sends client update messages. Static ones have physical-object flag bit 1 set.
// Kept in a list keyed by guid.
class Asura_ServerEntity_PhysicsObject : public virtual Asura_ServerEntity_PhysicalObject {
public:
    virtual bool HandleMessage(const Asura_Message *pxMessage) { return false; }
    virtual void InitialiseFromChunkBuffer(const char *&pcChunkBfr);
    bool IsStatic() const { return (m_uPhysicalObjectFlags & 2) != 0; }
    bool GetClientUpdated() const { return m_bClientUpdated; }
    void SetClientUpdated(bool bClientUpdated) { m_bClientUpdated = bClientUpdated; }
    void SetupPhysicsObject(ASURA_PHYSICS_OBJECT_TYPE ePhysicsObjectType, bool bUpdateWaypointBlocking);
    virtual void Update() {}
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual void FillInChunkBuffer(char *&pcChunkBfr);
    virtual int GetChunkBufferSize();
    Asura_ServerEntity_PhysicsObject(bool bAllocateDynamicsBlock);
protected:
    virtual ~Asura_ServerEntity_PhysicsObject();
    virtual void MakeClientUpdateMessage();
    virtual void ForceUpdateMessage() { m_bClientUpdated = false; }
private:
    static Asura_Hashed_List<Asura_ServerEntity_PhysicsObject> s_xList;

public:
    bool m_bClientUpdated;                      // 0x08 cleared to force a client update
};

#endif
