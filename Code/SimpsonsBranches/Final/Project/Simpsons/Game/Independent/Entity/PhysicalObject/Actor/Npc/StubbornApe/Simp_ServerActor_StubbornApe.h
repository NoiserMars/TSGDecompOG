#ifndef SIMP_SERVERACTOR_STUBBORNAPE_H
#define SIMP_SERVERACTOR_STUBBORNAPE_H
#include "Axon_ActorViews.h"

// Server half of the Stubborn Ape boss. Picks a target, grabs a barrel and launches it at a destination.
class Simp_ServerActor_StubbornApe : public Simp_ServerActor_NPC {
public:
    Simp_ServerActor_StubbornApe(unsigned int uGuid);
    virtual ~Simp_ServerActor_StubbornApe();
    static void CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr);
    virtual bool HandleMessage(const Asura_Message *pxMsg);
    virtual void Update();
    virtual void MakeDeadByMessage(const Simp_Msg_Damage *pxMsg);
    virtual void TakeDamageByMessage(const Simp_Msg_Damage *pxMsg);
    void GrabBarrel();
    void LaunchBarrel(const Asura_Vector_3 xDestination);
    virtual unsigned int ChooseDamageFlinchMove(const Simp_Msg_Damage *pxMsg);
    virtual bool CanKnockBack(const Simp_Msg_Damage *pxMsg) const;

    unsigned int m_uCurrentSelectedTargetGuid;                  // 0x1DC 999 for none
    float m_fCurrentSelectedTargetTime;                         // 0x1E0
    float m_fPausedTimer;                                       // 0x1E4
    unsigned int m_uCarryingBarrel;                             // 0x1E8 the carried barrel projectile, 999 for none
};
// Layout checks
typedef char SimpServerActorStubbornApeMemberOffset[
    (unsigned)&((Simp_ServerActor_StubbornApe *)0)->m_uCurrentSelectedTargetGuid == 476 ? 1 : -1];
typedef char SimpServerActorStubbornApeSize[sizeof(Simp_ServerActor_StubbornApe) == 600 ? 1 : -1];

#endif
