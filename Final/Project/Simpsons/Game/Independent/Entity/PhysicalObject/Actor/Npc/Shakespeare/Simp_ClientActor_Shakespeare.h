#ifndef SIMP_CLIENTACTOR_SHAKESPEARE_H
#define SIMP_CLIENTACTOR_SHAKESPEARE_H

#include "Simp_ClientActor_NPC.h"

// Client-side Shakespeare boss. No members beyond the client NPC.
class Simp_ClientActor_Shakespeare : public Simp_ClientActor_NPC {
public:
    Simp_ClientActor_Shakespeare();
    virtual ~Simp_ClientActor_Shakespeare();
    virtual bool HandleMessage(const Asura_Message *pxMsg);

    static void Create(const Asura_Message *pxMsg);
};

#endif
