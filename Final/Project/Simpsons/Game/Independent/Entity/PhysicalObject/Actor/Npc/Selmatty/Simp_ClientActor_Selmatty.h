#ifndef SIMP_CLIENTACTOR_SELMATTY_H
#define SIMP_CLIENTACTOR_SELMATTY_H

#include "Simp_ClientActor_NPC.h"

// Client half of the Selmatty Dragon boss. Nothing added on top of the client NPC.
class Simp_ClientActor_Selmatty : public Simp_ClientActor_NPC {
public:
    Simp_ClientActor_Selmatty();
    virtual ~Simp_ClientActor_Selmatty();
    virtual bool HandleMessage(const Asura_Message *pxMsg);

    static void Create(const Asura_Message *pxMsg);
};

#endif
