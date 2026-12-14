#ifndef SIMP_SERVERENTITY_MAGGIE_H
#define SIMP_SERVERENTITY_MAGGIE_H

// Server-side Maggie. A player with no storage of her own, never saved to a chunk.
#include "Simp_ServerEntity_Player.h"
#include "Asura_HashedList.h"

// Server half of Maggie. Every server Maggie is kept in s_xList.
class Simp_ServerEntity_Maggie : public Simp_ServerEntity_Player {
public:
    Simp_ServerEntity_Maggie(unsigned int uGuid);
    virtual ~Simp_ServerEntity_Maggie();
    virtual void Update();
    virtual void MakeClientUpdateMessage();
    virtual bool HandleMessage(const Asura_Message *pxMsg);
    virtual void TakeDamageByMessage(const Simp_Msg_Damage *pxMsg);
    virtual Asura_Vector_3 GetVTPosition() const;
    virtual bool CanBeSavedToChunk() const { return false; }
    virtual bool IsFilledFromChunkBuffer() const { return true; }
    static Asura_Hashed_List<Simp_ServerEntity_Maggie> s_xList;
};
typedef char SimpServerEntityMaggieSize[sizeof(Simp_ServerEntity_Maggie) == 340 ? 1 : -1];

#endif
