#ifndef ASURA_ANIMATION_SYSTEM_H
#define ASURA_ANIMATION_SYSTEM_H

// The animation system: the loaded hierarchy animations and skins, looked up by name or hash.
#include "Asura_TemplateHashTree.h"

class Asura_Hierarchy_Anim;
class Asura_Hierarchy_Skin;

//-----------------------------------------------------------------------------
// Purpose: Loaded animations and skins (two hash trees); creates, finds and releases them.
//-----------------------------------------------------------------------------
class Asura_Animation_Handler {
    friend class Asura_Animation_System;
    void ReleaseAll();
    void ReleaseSkins();
public:
    Asura_Animation_Handler();
    ~Asura_Animation_Handler();
    bool NewAnimation(const char *pcName, Asura_Hierarchy_Anim *&pxAnim);
    bool NewSkin(const char *szSkinName, Asura_Hierarchy_Skin *&pxSkin);
    Asura_Hierarchy_Skin *GetSkin(const char *pcName);
    Asura_Hierarchy_Skin *GetSkinByHash(unsigned int uHash);
    // Defined inline in Axon_Gamescene_AnimTemplates.cpp, which has the complete Asura_Hierarchy_Anim.
    Asura_Hierarchy_Anim *GetAnimByHash(unsigned int uHash);

private:
    Asura_TemplateHashTree<Asura_Hierarchy_Anim> m_xAnimTree;       // 0x00
    Asura_TemplateHashTree<Asura_Hierarchy_Skin *> m_xSkinTree;     // 0x18
};
typedef char AsuraAnimationHandlerSize[sizeof(Asura_Animation_Handler) == 48 ? 1 : -1];

// Static animation service and its one handler. Initialised, reset and shut down by the core.
class Asura_Animation_System {
public:
    static void Initialise();
    static void Shutdown();
    static void Reset();
    static Asura_Animation_Handler s_xHandler;
};

#endif
