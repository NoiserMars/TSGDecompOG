#ifndef SIMP_CLIENTENTITY_LIFT_H
#define SIMP_CLIENTENTITY_LIFT_H

#include "Simp_ClientEntity_ActorViews.h"   // Simp_ClientEntity_PhysicalObject
#include "Asura_ClientEntity_Lift.h"
#include "Asura_HashedList.h"
#include "Simp_Player_Message.h"            // Simp_Message_PhysicalObject_ClientUpdate

class Asura_Message;

// Lift client update. The physical object's update plus the alpha the client gives the lift's shape.
class Simp_MsgData_Lift_ClientUpdate : public Simp_Message_PhysicalObject_ClientUpdate {
public:
    float m_fAlpha;                                     // 0x48
};
typedef char SimpMsgDataLiftSize[sizeof(Simp_MsgData_Lift_ClientUpdate) == 76 ? 1 : -1];

// Client-side lift: game physical object + engine lift, no members added. Every lift kept in a list.
class Simp_ClientEntity_Lift : public Simp_ClientEntity_PhysicalObject, public virtual Asura_ClientEntity_Lift {
public:
    Simp_ClientEntity_Lift();
    virtual ~Simp_ClientEntity_Lift();
    static void Create(const Asura_Message *pxMsg);
    virtual bool HandleMessage(const Asura_Message *pxMsg);
    virtual void OnVisibilityChanged();

    static Asura_Hashed_List<Simp_ClientEntity_Lift> s_xList;
};
typedef char SimpClientLiftSize[sizeof(Simp_ClientEntity_Lift) == 332 ? 1 : -1];

#endif
