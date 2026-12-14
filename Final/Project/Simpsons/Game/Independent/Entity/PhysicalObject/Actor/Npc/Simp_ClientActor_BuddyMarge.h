#ifndef SIMP_CLIENTACTOR_BUDDYMARGE_H
#define SIMP_CLIENTACTOR_BUDDYMARGE_H

#include "Simp_ClientEntity_Actor.h"
#include "Asura_HashedList.h"

class Asura_Animation;

// Client-side buddy Marge. Animates Maggie with her; hair and necklace particle effects run as on-model
// animations. Keeps every buddy Marge in a list.
class Simp_ClientActor_BuddyMarge : public Simp_ClientEntity_Actor {
public:
    Simp_ClientActor_BuddyMarge();
    virtual ~Simp_ClientActor_BuddyMarge();
    void CreateHairAndNecklacePFX();
    virtual bool IsBuddy(bool bCheck) const;
    virtual void Update();
    virtual void InitOnModelAnim();
    virtual void UpdateOnModelAnim();
    virtual void OnVisibilityChanged();
    static Simp_ClientActor_BuddyMarge *FindEntity(unsigned int guid);
    static Asura_Hashed_List<Simp_ClientActor_BuddyMarge> s_xList;
    Asura_Animation *m_pxMaggieAnimation;       // 0xD8 Maggie's animation
    int m_iMargeHair1PFXID;                     // 0xDC three hair particle effects
    int m_iMargeHair2PFXID;                     // 0xE0
    int m_iMargeHair3PFXID;                     // 0xE4
    int m_iMargeNecklacePFXID;                  // 0xE8 necklace particle effect
};

// Layout checks
typedef char SimpClientActorBuddyMargeMaggie[
    (unsigned)&((Simp_ClientActor_BuddyMarge *)0)->m_pxMaggieAnimation == 216 ? 1 : -1];
typedef char SimpClientActorBuddyMargeNecklace[
    (unsigned)&((Simp_ClientActor_BuddyMarge *)0)->m_iMargeNecklacePFXID == 232 ? 1 : -1];

// Finds a buddy Marge by its entity GUID, skipping destroyed and deleted entries.
inline Simp_ClientActor_BuddyMarge *Simp_ClientActor_BuddyMarge::FindEntity(unsigned int guid)
{
    return FindAttractorParent(s_xList, guid);
}

#endif
