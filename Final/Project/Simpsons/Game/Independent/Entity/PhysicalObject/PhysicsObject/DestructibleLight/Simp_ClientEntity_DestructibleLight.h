#ifndef SIMP_CLIENTENTITY_DESTRUCTIBLELIGHT_H
#define SIMP_CLIENTENTITY_DESTRUCTIBLELIGHT_H

#include "Simp_ClientEntity_PhysicsObject.h"
#include "Asura_ClientEntity_DestructibleLight.h"

// Client-side destructible light. The game's physics object combined with the engine's destructible light.
// No members added.
class Simp_ClientEntity_DestructibleLight : public Simp_ClientEntity_PhysicsObject,
                                            public virtual Asura_ClientEntity_DestructibleLight {
public:
    Simp_ClientEntity_DestructibleLight();
    virtual bool HandleMessage(const Asura_Message *pxMsg);
    virtual void Update();
};

#endif
