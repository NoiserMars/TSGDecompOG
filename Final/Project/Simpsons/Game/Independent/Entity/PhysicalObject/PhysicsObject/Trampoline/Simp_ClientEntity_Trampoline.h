#ifndef SIMP_CLIENTENTITY_TRAMPOLINE_H
#define SIMP_CLIENTENTITY_TRAMPOLINE_H

#include "Simp_ClientEntity_PhysicsObject.h"

// Client-side trampoline. Just a physics object, no members of its own.
class Simp_ClientEntity_Trampoline : public Simp_ClientEntity_PhysicsObject {
public:
    Simp_ClientEntity_Trampoline();
    virtual bool HandleMessage(const Asura_Message *pxMsg);

    static void Create(const Asura_Message *pxMsg);
};

#endif
