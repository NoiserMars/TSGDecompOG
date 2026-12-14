#ifndef SIMP_CLIENTENTITY_LARDLADFLAP_H
#define SIMP_CLIENTENTITY_LARDLADFLAP_H

#include "Simp_ClientEntity_Lift.h"
#include "Asura_HashedList.h"

class Asura_Message;

// Client half of a Lard Lad hatch. Just a lift, no members of its own. The server Lard Lad looks the hatches up
// by GUID.
class Simp_ClientEntity_LardLadFlap : public Simp_ClientEntity_Lift {
public:
    Simp_ClientEntity_LardLadFlap();
    virtual ~Simp_ClientEntity_LardLadFlap();
    virtual bool HandleMessage(const Asura_Message *pxMsg);

    static void Create(const Asura_Message *pxMsg);
    static Simp_ClientEntity_LardLadFlap *FindEntity(unsigned int guid);

    static Asura_Hashed_List<Simp_ClientEntity_LardLadFlap> s_xList;
};

// Finds a hatch by its entity GUID, skipping destroyed and deleted entries.
inline Simp_ClientEntity_LardLadFlap *Simp_ClientEntity_LardLadFlap::FindEntity(unsigned int guid)
{
    return FindAttractorParent(s_xList, guid);
}

#endif
