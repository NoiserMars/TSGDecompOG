#ifndef SIMP_CLIENTENTITY_USABLEOBJECT_H
#define SIMP_CLIENTENTITY_USABLEOBJECT_H

#include "Simp_ClientEntity_PhysicsObject.h"

class Simp_ClientEntity_Actor;
class Simp_MsgData_UsableObject_ClientUpdate;

// Client half of a usable object, base of interactives and pickups. Gives the anim an actor plays to use it,
// whether it can be eaten, and whether it's used automatically.
class Simp_ClientEntity_UsableObject : public Simp_ClientEntity_PhysicsObject {
public:
    Simp_ClientEntity_UsableObject();
    virtual ~Simp_ClientEntity_UsableObject();
    virtual bool HandleMessage(const Asura_Message *pxMsg);
    virtual unsigned int GetUseAnimID(const Simp_ClientEntity_Actor *) const { return 124; }
    virtual bool IsEdible() const { return false; }
    void ProcessUsableUpdate(const Simp_MsgData_UsableObject_ClientUpdate *pxMsgData, float fServerTime);

    static void Create(const Asura_Message *pxMsg);

    static Asura_Hashed_List<Simp_ClientEntity_UsableObject> s_xList;
    union {
        unsigned int m_uUsableFlags;                                     // 0x1C
        struct {
            unsigned int m_bAutoUse:1, m_uUsableObjectSpareFlags:31;
        };
    };
};
typedef char SimpClientUsableObjectFlags[(unsigned)&((Simp_ClientEntity_UsableObject *)0)->m_uUsableFlags == 28 ? 1 : -1];

#endif
