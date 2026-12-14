#ifndef SIMP_CLIENTACTOR_PARACHUTE_H
#define SIMP_CLIENTACTOR_PARACHUTE_H

#include "Simp_ClientActor_NPC.h"
#include "Simp_Entity_Classification.h"

// Client half of the parachute crate (Bart Wings only). Nothing added on top of the client NPC.
class Simp_ClientActor_Parachute : public Simp_ClientActor_NPC {
public:
    // Sets the parachute crate's entity classification (0x802a).
    Simp_ClientActor_Parachute() { Classification = SIMP_ENTITYCLASS_PARACHUTE; }
    virtual ~Simp_ClientActor_Parachute();

    static void Create(const Asura_Message *pxMsg);
};

#endif
