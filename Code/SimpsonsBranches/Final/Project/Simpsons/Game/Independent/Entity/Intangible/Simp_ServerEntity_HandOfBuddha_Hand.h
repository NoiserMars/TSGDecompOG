#ifndef SIMP_SERVERENTITY_HANDOFBUDDHA_HAND_H
#define SIMP_SERVERENTITY_HANDOFBUDDHA_HAND_H
#include "Simp_ServerEntity_PhysicsObject.h"
// The physics object the Hand of Buddha moves and carries objects with, one at a time.
class Simp_ServerEntity_HandOfBuddha_Hand : public Simp_ServerEntity_PhysicsObject {
public:
    Simp_ServerEntity_HandOfBuddha_Hand(unsigned int uGuid);
    virtual ~Simp_ServerEntity_HandOfBuddha_Hand();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual void Update();
    static void InitialiseHandPhysics();
    static Simp_ServerEntity_HandOfBuddha_Hand *s_pxTheHand;
};

#endif
