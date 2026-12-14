#ifndef SIMP_CLIENTENTITY_PHYSICSOBJECT_H
#define SIMP_CLIENTENTITY_PHYSICSOBJECT_H

// Client physics object, declared only as far as its users need.
#include "Simp_ClientEntity_ActorViews.h"   // Simp_ClientEntity_PhysicalObject, Asura_ClientEntity_PhysicalObject
#include "Asura_HashedList.h"

class Simp_MsgData_PhysicsObject_ClientUpdate;

#include "Asura_ClientEntity_PhysicsObject.h"

// Client-side game physics object: game physical object + engine physics object, plus the game's
// physics-object flags. Every client physics object kept in a list.
class Simp_ClientEntity_PhysicsObject : public Simp_ClientEntity_PhysicalObject,
                                        public virtual Asura_ClientEntity_PhysicsObject {
public:
    Simp_ClientEntity_PhysicsObject();
    virtual bool HandleMessage(const Asura_Message *pxMsg);
    virtual ~Simp_ClientEntity_PhysicsObject();
    virtual bool LOSTest(const Asura_LOS_InputData *pxInput, Asura_LOS_OutputData *pxOutput);
    virtual void MakeDead();
    void SetupDynamicObject(unsigned int);
    static void Create(const Asura_Message *pxMsg);
    void ProcessPhysicsUpdate(const Simp_MsgData_PhysicsObject_ClientUpdate *pxMsgData, float fServerTime);

    // Finds a client physics object by its entity GUID, skipping destroyed and deleted entries.
    static Simp_ClientEntity_PhysicsObject *FindEntity(unsigned int guid)
    {
        Simp_ClientEntity_PhysicsObject *object;
        Asura_Hashed_Node<Simp_ClientEntity_PhysicsObject> *node;
        if (guid == 999) return 0;
        for (node = s_xList.m_ppxHeadOfList[guid & (s_xList.m_uHashSize - 1)]; node; node = node->m_pxNext) {
            object = node->m_pxObject;
            if (guid == object->GetGuid() && !object->IsDestroyed() && !node->m_bDeleted)
                return object;
        }
        return 0;
    }
    static Asura_Hashed_List<Simp_ClientEntity_PhysicsObject> s_xList;
    // 0x18 flags from the server's update message. The line-of-sight test reads bit 1.
    union {
        struct {
            unsigned int m_bDisableLinesIfTranslucent:1, m_bLOSTreatsAsActor:1,
                m_uUnusedSimpPhysicsObjectFlags:30;
        };
        unsigned int m_uAllSimpPhysicsObjectFlags;
    };
};
typedef char SimpClientPhysicsObjectFlags[(unsigned)&((Simp_ClientEntity_PhysicsObject *)0)->m_uAllSimpPhysicsObjectFlags == 24 ? 1 : -1];

#endif
