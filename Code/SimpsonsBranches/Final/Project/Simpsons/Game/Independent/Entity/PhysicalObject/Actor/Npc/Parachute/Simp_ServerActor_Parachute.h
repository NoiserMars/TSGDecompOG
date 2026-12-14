#ifndef SIMP_SERVERACTOR_PARACHUTE_H
#define SIMP_SERVERACTOR_PARACHUTE_H
#include "Axon_ActorViews.h"
#include "Asura_HashedList.h"

// Server-side parachuting NPC (Bart Wings only). Tracks its distance to the ground on the way down. Every one
// kept in a list.
class Simp_ServerActor_Parachute : public Simp_ServerActor_NPC {
public:
    Simp_ServerActor_Parachute(unsigned int uGuid);
    virtual ~Simp_ServerActor_Parachute();
    virtual void Update();
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual void InitialiseFromChunkBuffer(const char *&pcChunkBfr);
    static void CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr);
    float m_fParachuteGroundDistance;                                                 // 0x1DC
    static Asura_Hashed_List<Simp_ServerActor_Parachute> s_xList;
};
// Layout checks
typedef char SimpServerActorParachuteMemberOffset[
    (unsigned)&((Simp_ServerActor_Parachute *)0)->m_fParachuteGroundDistance == 476 ? 1 : -1];
typedef char SimpServerActorParachuteSize[sizeof(Simp_ServerActor_Parachute) == 588 ? 1 : -1];

#endif
