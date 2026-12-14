#ifndef SIMP_CLIENTENTITY_PHYSICALOBJECT_H
#define SIMP_CLIENTENTITY_PHYSICALOBJECT_H

#include "Asura_ClientEntity_PhysicalObject.h"

class Asura_Animation;
class Asura_Physics_Object;

//-----------------------------------------------------------------------------
// Purpose: Game client physical object, base of every client actor and physics object. Adds the dynamic
//          physics object, collision box and resistance to the engine's physical object. Every client
//          physical object kept in a list.
//-----------------------------------------------------------------------------
class Simp_ClientEntity_PhysicalObject : public virtual Asura_ClientEntity_PhysicalObject {
public:
    Simp_ClientEntity_PhysicalObject();
    virtual bool HandleMessage(const Asura_Message *pxMsg);
    virtual bool GetIsTargetable() const { return true; }
    virtual ~Simp_ClientEntity_PhysicalObject();
    virtual bool LOSTest(const Asura_LOS_InputData *pxInput, Asura_LOS_OutputData *pxOutput);
    virtual void SetTargetable(bool bTargetable);
    virtual Asura_Animation *GetAnimationForPFXAttachments();

    Asura_Physics_Object *m_pxDynamicObject;                // 0x08
    int m_iCollisionBoxIndex;                               // 0x0C
    unsigned int m_uResistance;                             // 0x10

    static Asura_Hashed_List<Simp_ClientEntity_PhysicalObject> s_xList;
    // Objects that can be targeted right now.
    static Asura_Hashed_List<Simp_ClientEntity_PhysicalObject> s_xTargetList;
    static Simp_ClientEntity_PhysicalObject *FindEntity(unsigned int guid);
    Asura_Physics_Object *GetPhysicsObject() { return m_pxDynamicObject; }
    const Asura_Physics_Object *GetPhysicsObject() const { return m_pxDynamicObject; }
};

// Finds a client physical object by its entity GUID, skipping destroyed and deleted entries.
inline Simp_ClientEntity_PhysicalObject *Simp_ClientEntity_PhysicalObject::FindEntity(unsigned int guid)
{
    return FindAttractorParent(s_xList, guid);
}

// Layout checks
#define SIMP_CLIENT_OFFSET(type, field, offset) \
    typedef char Check_##type##_##field[(unsigned)&((type *)0)->field == offset ? 1 : -1]
SIMP_CLIENT_OFFSET(Simp_ClientEntity_PhysicalObject, m_pxDynamicObject, 8);
SIMP_CLIENT_OFFSET(Simp_ClientEntity_PhysicalObject, m_iCollisionBoxIndex, 12);
SIMP_CLIENT_OFFSET(Simp_ClientEntity_PhysicalObject, m_uResistance, 16);
#undef SIMP_CLIENT_OFFSET

#endif
