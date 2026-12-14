#ifndef ASURA_CUTSCENE_SYSTEM_H
#define ASURA_CUTSCENE_SYSTEM_H

// Every loaded cutscene plus the ones playing, starting or finishing; widescreen bars, subtitles, skipping.
#include "Asura_TemplateHashTree.h"

class Asura_Cutscene;

class Asura_Cutscene_Actor;

// Loaded cutscenes live in four hash trees (all, current, initialising, finishing), traversed via static callbacks.
class Asura_Cutscene_Handler {
    friend class Asura_Cutscene_System;
public:
    Asura_Cutscene_Handler();
    ~Asura_Cutscene_Handler();
    inline void Shutdown();
    inline void Reset();
    inline void Update();
private:
    static void DestroyCutscene_Callback(unsigned int uHash, Asura_Cutscene **ppxCutscene);
    static void Update_Callback(unsigned int uHash, Asura_Cutscene **ppxCutscene);
public:
    Asura_Cutscene *GetCutsceneByHash(const unsigned int uHash);
    bool AddCutscene(Asura_Cutscene *pxCutscene);
    void CutsceneStarted(Asura_Cutscene *pxCutscene);
    void CutsceneFinished(Asura_Cutscene *pxCutscene);
    inline void StopAllCutscenes();
    inline bool ShouldRenderWidescreenBars();
private:
    static void AddToCurrentCutscenes_Callback(unsigned int uHash, Asura_Cutscene **ppxCutscene);
    static void RemoveFromCurrentCutscenes_Callback(unsigned int uHash, Asura_Cutscene **ppxCutscene);
    static void StopAllCutscenes_Callback(unsigned int uHash, Asura_Cutscene **ppxCutscene);
    static bool ShouldRenderWidescreenBars_Callback(unsigned int uHash, Asura_Cutscene **ppxCutscene, void *pUserData);
public:
    Asura_Cutscene_Actor *FindCutsceneActor(unsigned int uGuid);
    inline bool GetCanSkipCutscenes();
    inline void SkipCutscenes();
    inline void TraverseCurrentCutscenes();
private:
    static unsigned int s_uFindCutsceneActorGuid;
    static bool FindCutsceneActor_Callback(unsigned int uHash, Asura_Cutscene **ppxCutscene, void *pUserData);
    static bool GetCanSkipCutscenes_Callback(unsigned int uHash, Asura_Cutscene **ppxCutscene, void *pUserData);
    static void SkipCutscenes_Callback(unsigned int uHash, Asura_Cutscene **ppxCutscene);
    inline void AddToCurrentCutscenes(unsigned int uHash, Asura_Cutscene *pxCutscene);
    inline void RemoveFromCurrentCutscenes(unsigned int uHash);

    Asura_TemplateHashTree<Asura_Cutscene *> m_xCutsceneStorage;       // 0x00
    Asura_TemplateHashTree<Asura_Cutscene *> m_xCurrentCutscenes;      // 0x18
    Asura_TemplateHashTree<Asura_Cutscene *> m_xInitialisingCutscenes; // 0x30
    Asura_TemplateHashTree<Asura_Cutscene *> m_xFinishingCutscenes;    // 0x48
    static void (*s_pfnGenericCutsceneCallbackWithoutData)(unsigned int, Asura_Cutscene **);
    static bool (*s_pfnGenericCutsceneCallbackWithData)(unsigned int, Asura_Cutscene **, void *);
    static void *s_pGenericCutsceneCallbackUserData;
};
typedef char AsuraCutsceneHandlerSize[sizeof(Asura_Cutscene_Handler) == 96 ? 1 : -1];

//-----------------------------------------------------------------------------
// Purpose: Static cutscene service and its one handler.
//-----------------------------------------------------------------------------
// Updates the playing cutscenes, draws widescreen bars and subtitles, handles skip requests.
class Asura_Cutscene_System {
public:
    static void Initialise();
    static void Shutdown();
    static void Reset();
    static void Update();
    static float GetWidescreenBarHeight();
    static unsigned int s_uSubtitleFontIndex;
    static bool s_bPlayingSoundTrack;
    static bool ShouldRenderWidescreenBars();
    static void RenderWidescreenBars();
    static void RenderSubtitles_Callback(unsigned int uHash, Asura_Cutscene **ppxCutscene);
    static bool CheckAndRequestSkipCutscenes(float fMinPlayingTime);
    static bool GetCanSkipCutscenes(float fTime);
    static void RequestSkipCutscenes();
    static void TraverseCurrentCutscenes(void (*pfnCallback)(unsigned int, Asura_Cutscene **), bool bFlag);

    static Asura_Cutscene_Handler s_xHandler;
    static unsigned int s_uWidescreenBarColour;
    static float s_fWidescreenRatio;
    static void (*s_pfnRenderWidescreenBars)();
    static float s_fCutsceneSkipTime;
};

#endif
