#ifndef SIMP_CUTSCENE_H
#define SIMP_CUTSCENE_H

// Cutscene classes. The cutscene itself, plus the client cutscene actor hierarchy the project allocators create.
#include "Asura_Cutscene.h"

// Game cutscene. The engine cutscene with its own initialise and finish steps; no members added.
class Simp_Cutscene : public Asura_Cutscene {
public:
    Simp_Cutscene(const Asura_String &xName);
    virtual ~Simp_Cutscene();
    virtual void Initialise();
    virtual void Finish();
};

// Engine's client-side cutscene actor hierarchy (an animated actor in a cutscene). DontRender switches rendering
// off for every such actor.
class Asura_ClientCutscene_Actor_Hierarchy : public Asura_Cutscene_Actor_Hierarchy {
public:
    Asura_ClientCutscene_Actor_Hierarchy(Asura_Cutscene *pxCutscene, Asura_Cutscene_Actor_Type eType);
    virtual void Initialise();
    virtual void InitialiseAttachments();
    virtual void Finish();
    virtual void Render();
    virtual void RenderShadow();
    virtual int GetAnimationFlagsForLastFrame() const;
    virtual void GetSoundPosition(Asura_Vector_3 &xPosition) const;
    virtual Asura_Animation *GetAnimation() { return Animation; }
    virtual Asura_Animation *GetAnimation() const { return Animation; }
    virtual void UpdateAnimTimers();
    virtual void ChangeAnimation(int iAnimID, float time, int flags, float tweenDuration);
    virtual void ChangeAnimation(unsigned int uAnimHash, float time, int flags, float fTweenDuration);
    virtual void PlayAnimationToPos(int iAnimID, float fTime, float fStartTimer, float fEndTimer, int iFlags,
                                    float fTweenDuration);
    virtual int PlaySecondaryAnimation(int iAnimID, float time, int flags, float weight, float fTweenDuration,
                                       bool bAutoRemove);
    virtual int PlaySecondaryAnimationToPos(int iAnimID, float fTime, float fStartTimer, float fEndTimer, int iFlags,
                                            float fWeight, float fTweenDuration, bool bAutoRemove);
    virtual void RemoveSecondaryAnimation(int iHandle);
    virtual void ChangeTextureAnimation(int iAnimID, float fSpeed, unsigned int uFlags);

    // The engine defines this; it is not defined here.
    static bool DontRender;

protected:
    Asura_Animation *Animation;                     // 0x98
    float LastAnimTimer;                            // 0x9C
};

// Game client cutscene actor. Sets up each skin's on-model animation and attachments once, then renders with
// the on-model animation running.
class Simp_ClientCutscene_Actor_Hierarchy : public Asura_ClientCutscene_Actor_Hierarchy {
public:
    Simp_ClientCutscene_Actor_Hierarchy(Asura_Cutscene *pxCutscene, Asura_Cutscene_Actor_Type eType);
    virtual void Finish();
    virtual void Render();
    virtual void InitialiseOnModelAndAttachments();
    unsigned int m_uOnModelAnimHash;    // 0xA0 the skin's on-model animation
    int m_iHairAttachID;              // 0xA4 on-model animation ID passed with it (Lisa's is 50015), -1 for none
    bool m_bHasOnModelAnim;             // 0xA8 set when the skin has an on-model animation
    bool m_bOnModelInitialised;             // 0xA9 set once the set-up has run; Render keeps retrying until then
};

// Layout checks
typedef char SimpCutsceneSize[sizeof(Simp_Cutscene) == 188 ? 1 : -1];
typedef char SimpClientCutsceneActorHierarchySize[sizeof(Simp_ClientCutscene_Actor_Hierarchy) == 172 ? 1 : -1];
typedef char AsuraClientCutsceneActorHierarchySize[sizeof(Asura_ClientCutscene_Actor_Hierarchy) == 160 ? 1 : -1];

#endif
