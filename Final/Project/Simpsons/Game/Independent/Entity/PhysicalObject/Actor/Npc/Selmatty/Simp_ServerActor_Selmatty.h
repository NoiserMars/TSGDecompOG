#ifndef SIMP_SERVERACTOR_SELMATTY_H
#define SIMP_SERVERACTOR_SELMATTY_H
#include "Axon_ActorViews.h"

// Server half of the Selmatty Dragon boss. Fires at a destination. Destructible objects query it for whether
// it's targeting an actor and its fire damage rate. No members on top of the server NPC.
class Simp_ServerActor_Selmatty : public Simp_ServerActor_NPC {
public:
    Simp_ServerActor_Selmatty(unsigned int uGuid);
    virtual ~Simp_ServerActor_Selmatty();
    static void CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr);
    virtual bool HandleMessage(const Asura_Message *pxMsg);
    virtual void Update();
    // Fires at a destination from a marker. Called by the Selmatty behaviour.
    void Fire(const Asura_Vector_3 xDestination, unsigned int uMarker);
    virtual void MakeDeadByMessage(const Simp_Msg_Damage *pxMsg);
    virtual unsigned int ChooseDamageFlinchMove(const Simp_Msg_Damage *pxMsg);
    bool IsTargettingAnActor() const;
    float GetFireDamageRate() const;
};

#endif
