#ifndef SIMP_CLIENTACTOR_STUBBORNAPE_H
#define SIMP_CLIENTACTOR_STUBBORNAPE_H

#include "Simp_ClientActor_NPC.h"

// Stubborn Ape boss, client half. Adds nothing to the client NPC.
class Simp_ClientActor_StubbornApe : public Simp_ClientActor_NPC {
public:
    Simp_ClientActor_StubbornApe();
    virtual ~Simp_ClientActor_StubbornApe();
    virtual bool HandleMessage(const Asura_Message *pxMsg);

    static void Create(const Asura_Message *pxMsg);
};

#endif
