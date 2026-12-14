#ifndef ASURA_CLIENTENTITY_CUTSCENECONTROLLER_H
#define ASURA_CLIENTENTITY_CUTSCENECONTROLLER_H
// Client cutscene controller, the entity that plays a cutscene.
#include "Asura_Entity_Renderable.h"

class Asura_Cutscene;
class Asura_Message;

// Renderable client entity playing one cutscene, named by hash.
class Asura_ClientEntity_CutsceneController : public Asura_Entity_Renderable {
public:
    Asura_ClientEntity_CutsceneController();
    virtual ~Asura_ClientEntity_CutsceneController();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual void Update();
    virtual void Render();
    Asura_Cutscene *GetCutscene() { return m_pxCutscene; }
    bool IsInitialised() const { return m_bInitialised; }
    unsigned int GetCutsceneHash() const { return m_uCutsceneHash; }

private:
    Asura_Cutscene *m_pxCutscene;                // 0x58
    bool m_bInitialised;                         // 0x5C
    bool m_bPlaying;                             // 0x5D
    unsigned int m_uCutsceneHash;                // 0x60
};

#endif
