#ifndef SIMP_CLIENTENTITY_DAMAGEROBJECT_H
#define SIMP_CLIENTENTITY_DAMAGEROBJECT_H

#include "Simp_ClientEntity_PhysicsObject.h"

// Client half of a damager object (a physics object that hurts what it hits). No members added.
class Simp_ClientEntity_DamagerObject : public Simp_ClientEntity_PhysicsObject {
public:
    Simp_ClientEntity_DamagerObject();
    virtual bool HandleMessage(const Asura_Message *pxMsg);
    virtual void Update();

    static void Create(const Asura_Message *pxMsg);
};

#endif
