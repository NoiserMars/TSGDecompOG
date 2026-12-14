#ifndef SIMP_CLIENTACTOR_GROENING_H
#define SIMP_CLIENTACTOR_GROENING_H

#include "Simp_ClientActor_NPC.h"

// Client half of the Matt Groening boss. Nothing added on top of the client NPC.
class Simp_ClientActor_Groening : public Simp_ClientActor_NPC {
public:
    Simp_ClientActor_Groening();
    virtual ~Simp_ClientActor_Groening();
    virtual bool HandleMessage(const Asura_Message *pxMsg);

    static void Create(const Asura_Message *pxMsg);
};

#endif
