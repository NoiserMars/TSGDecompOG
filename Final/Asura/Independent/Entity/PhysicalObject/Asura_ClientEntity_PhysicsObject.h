#ifndef ASURA_CLIENTENTITY_PHYSICSOBJECT_H
#define ASURA_CLIENTENTITY_PHYSICSOBJECT_H

// Client physics object: a physical object driven by the physics system.
#include "Asura_ClientEntity_PhysicalObject.h"

class Asura_Message;

// Client side of a physics-driven object; no members of its own.
class Asura_ClientEntity_PhysicsObject : public virtual Asura_ClientEntity_PhysicalObject {
public:
    Asura_ClientEntity_PhysicsObject();
    virtual bool HandleMessage(const Asura_Message *pxMsg);
    virtual void Update();
    virtual ~Asura_ClientEntity_PhysicsObject() {}
};

#endif
