#ifndef ASURA_SERVERENTITY_ACTOR_H
#define ASURA_SERVERENTITY_ACTOR_H
#include "Asura_Attractor_EntityViews.h"   // Asura_ServerEntity_PhysicalObject
#include "Asura_HashedList.h"

class Asura_Message;
class Asura_AI_SoundForAI;

// Server actor: physical object that can hear sounds. All actors are in one hashed list, which the look-at trigger
// walks.
class Asura_ServerEntity_Actor : public virtual Asura_ServerEntity_PhysicalObject {
protected:
    Asura_ServerEntity_Actor();
    virtual ~Asura_ServerEntity_Actor() {}

public:
    virtual void Update();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual void FillInChunkBuffer(char *&pcChunkBfr);
    virtual int GetChunkBufferSize();
    virtual void HearSound(const Asura_AI_SoundForAI *pxSound);

protected:
    virtual void InitialiseFromChunkBuffer(const char *&pcChunkBfr);

public:
    static Asura_ServerEntity_Actor *FindEntity(unsigned int uGuid);
    static const Asura_Hashed_List<Asura_ServerEntity_Actor> *GetList();
    static Asura_Hashed_List<Asura_ServerEntity_Actor> s_xList;
};

#endif
