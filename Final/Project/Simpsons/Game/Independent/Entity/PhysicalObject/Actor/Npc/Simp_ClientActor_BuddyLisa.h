#ifndef SIMP_CLIENTACTOR_BUDDYLISA_H
#define SIMP_CLIENTACTOR_BUDDYLISA_H

#include "Simp_ClientEntity_Actor.h"
#include "Asura_HashedList.h"

// Client-side buddy Lisa. Runs her necklace particle effect as an on-model animation, and keeps every buddy Lisa
// in a list.
class Simp_ClientActor_BuddyLisa : public Simp_ClientEntity_Actor {
public:
    Simp_ClientActor_BuddyLisa();
    virtual ~Simp_ClientActor_BuddyLisa();
    virtual bool IsBuddy(bool bCheck) const;
    virtual void InitOnModelAnim();
    virtual void UpdateOnModelAnim();
    virtual void Update();
    virtual void OnVisibilityChanged();
    static Simp_ClientActor_BuddyLisa *FindEntity(unsigned int guid);
    static Asura_Hashed_List<Simp_ClientActor_BuddyLisa> s_xList;
    int m_iLisaNecklacePFXID;                   // 0xD8 necklace particle effect
};

typedef char SimpClientActorBuddyLisaNecklace[(unsigned)&((Simp_ClientActor_BuddyLisa *)0)->m_iLisaNecklacePFXID == 216 ? 1 : -1];

// Finds a buddy Lisa by its entity GUID, skipping destroyed and deleted entries.
inline Simp_ClientActor_BuddyLisa *Simp_ClientActor_BuddyLisa::FindEntity(unsigned int guid)
{
    return FindAttractorParent(s_xList, guid);
}

#endif
