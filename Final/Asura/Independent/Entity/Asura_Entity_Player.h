#ifndef ASURA_ENTITY_PLAYER_H
#define ASURA_ENTITY_PLAYER_H
#include "Asura_Entity.h"
#include "Asura_HashedList.h"

// Engine player entity.
//-----------------------------------------------------------------------------
// Purpose: Player base.
//-----------------------------------------------------------------------------
// All players are kept in a hashed list; the game's player class implements rendering, the camera and the command
// message it sends to the server.
class Asura_Entity_Player : public virtual Asura_Entity {
public:
    Asura_Entity_Player(unsigned int uForcedGUID, bool bShouldSendPlayerConnectedMsg);
    virtual ~Asura_Entity_Player();
    virtual void Render() = 0;
    virtual void SetCamera() = 0;
protected:
    virtual void MakeCommandMessageForServer() = 0;
public:
    void SendPlayerConnectedMsg();
    static Asura_Hashed_List<Asura_Entity_Player> *GetList() { return &s_xList; }
    static Asura_Hashed_List<Asura_Entity_Player> s_xList;
};

#endif
