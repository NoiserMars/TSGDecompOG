#ifndef SIMP_SERVERACTOR_BUNNY_H
#define SIMP_SERVERACTOR_BUNNY_H
#include "Axon_ActorViews.h"

// Server half of the bunny actor (Chocolate Bunny enemy / White Chocolate Rabbit). Creates its own head pickup,
// respawns. Every bunny kept in a list.
class Simp_ServerActor_Bunny : public Simp_ServerActor_NPC {
public:
    Simp_ServerActor_Bunny(unsigned int uGuid);
    virtual ~Simp_ServerActor_Bunny();
    static void CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr);
    virtual bool HandleMessage(const Asura_Message *pxMsg);
    virtual void Update();
    virtual void MakeDeadByMessage(const Simp_Msg_Damage *pxMsg);
    virtual void Respawn(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xOrientation);
    virtual unsigned int ChooseDamageFlinchMove(const Simp_Msg_Damage *) { return 0; }
    virtual bool IsUsingMeleeWeapon() { return true; }
    static Asura_Hashed_List<Simp_ServerActor_Bunny> s_xList;
    static Simp_ServerActor_Bunny *FindEntity(unsigned int guid) { return FindAttractorParent(s_xList, guid); }
    unsigned int m_uBunnyHeadPickupObjectGuid;                                        // 0x1DC head pickup, 999 for none
};

#endif
