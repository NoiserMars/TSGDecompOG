#ifndef SIMP_CLIENTENTITY_ADVANCEDLIGHT_H
#define SIMP_CLIENTENTITY_ADVANCEDLIGHT_H

#include "Simp_ClientEntity_DestructibleLight.h"
#include "Asura_ClientEntity_AdvancedLight.h"

// Client-side destructible advanced light: the game's destructible light + the engine's advanced light. No
// members of its own.
class Simp_ClientEntity_AdvancedLight : public Simp_ClientEntity_DestructibleLight,
                                        public virtual Asura_ClientEntity_AdvancedLight {
public:
    Simp_ClientEntity_AdvancedLight();
    static void Create(const Asura_Message *pxMsg);
    virtual bool HandleMessage(const Asura_Message *pxMsg);
    virtual void Update();
};

#endif
