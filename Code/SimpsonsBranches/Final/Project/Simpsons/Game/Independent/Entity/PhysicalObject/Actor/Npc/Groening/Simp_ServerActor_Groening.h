#ifndef SIMP_SERVERACTOR_GROENING_H
#define SIMP_SERVERACTOR_GROENING_H
#include "Axon_ActorViews.h"

// Server half of the Matt Groening boss. Nothing added on top of the server NPC.
class Simp_ServerActor_Groening : public Simp_ServerActor_NPC {
public:
    Simp_ServerActor_Groening(unsigned int uGuid);
    virtual ~Simp_ServerActor_Groening();
    static void CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr);
    virtual bool HandleMessage(const Asura_Message *pxMsg);
    virtual void Update();
    virtual void MakeDeadByMessage(const Simp_Msg_Damage *pxMsg);
};

#endif
