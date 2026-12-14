#ifndef SIMP_SERVERENTITY_LARDLADFLAP_H
#define SIMP_SERVERENTITY_LARDLADFLAP_H
// Server side of one of the hatches on Lard Lad. A lift with its own target point and messages. Adds no storage.
#include "Simp_ServerEntity_Lift.h"
#include "Asura_HashedList.h"

class Asura_Message;
class Asura_Vector_3;

// A hatch on Lard Lad: a server lift that the Lard Lad creates and drives. Every hatch is kept in s_xList.
class Simp_ServerEntity_LardLadFlap : public Simp_ServerEntity_Lift {
public:
    Simp_ServerEntity_LardLadFlap(unsigned int uGUID);
    virtual ~Simp_ServerEntity_LardLadFlap();
    static Simp_ServerEntity_LardLadFlap *Create();
    static void CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr);
    virtual bool HandleMessage(const Asura_Message *pxMsg);
    virtual void GetTargetPoint(Asura_Vector_3 &xPoint) const;

    // Looks up a hatch by its guid.
    static Simp_ServerEntity_LardLadFlap *FindEntity(unsigned int guid) { return FindAttractorParent(s_xList, guid); }

    static Asura_Hashed_List<Simp_ServerEntity_LardLadFlap> s_xList;
};
typedef char SimpServerLardLadFlapSize[sizeof(Simp_ServerEntity_LardLadFlap) == 188 ? 1 : -1];

#endif
