#ifndef SIMP_CLIENTACTOR_BUDDYHOMER_H
#define SIMP_CLIENTACTOR_BUDDYHOMER_H

#include "Simp_ClientEntity_Actor.h"
#include "Asura_HashedList.h"

// Client-side buddy Homer. Keeps every buddy Homer in a list.
class Simp_ClientActor_BuddyHomer : public Simp_ClientEntity_Actor {
public:
    Simp_ClientActor_BuddyHomer();
    virtual ~Simp_ClientActor_BuddyHomer();
    virtual bool IsBuddy(bool bCheck) const;
    static Simp_ClientActor_BuddyHomer *FindEntity(unsigned int guid);
    static Asura_Hashed_List<Simp_ClientActor_BuddyHomer> s_xList;
};

// Finds a buddy Homer by its entity GUID, skipping destroyed and deleted entries.
inline Simp_ClientActor_BuddyHomer *Simp_ClientActor_BuddyHomer::FindEntity(unsigned int guid)
{
    return FindAttractorParent(s_xList, guid);
}

#endif
