#ifndef SIMP_SERVERACTOR_SHAKESPEARE_H
#define SIMP_SERVERACTOR_SHAKESPEARE_H
#include "Axon_ActorViews.h"

// Server-side Shakespeare boss. Fires at its target.
class Simp_ServerActor_Shakespeare : public Simp_ServerActor_NPC {
public:
    Simp_ServerActor_Shakespeare(unsigned int uGUID);
    virtual ~Simp_ServerActor_Shakespeare();
    static void CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr);
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual void Update();
    // Fires at a destination from a marker. Called by the Shakespeare behaviour.
    void Fire(const Asura_Vector_3 xDestination, unsigned int uMarker);
    virtual void MakeDeadByMessage(const Simp_Msg_Damage *pxMsg);

    // Set by the Shakespeare behaviour before each Fire: true if the attack is the first variant.
    bool m_bFiringQuill;                       // 0x1DC
};
typedef char SimpServerActorShakespeare476[(unsigned)&((Simp_ServerActor_Shakespeare *)0)->m_bFiringQuill == 476 ? 1 : -1];

#endif
